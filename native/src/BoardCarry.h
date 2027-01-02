/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "BoardHandTravel.h"
#include "CarryRow.h"
#include "DesktopStageController.h"
#include "WheelWidth.h"

#include <QElapsedTimer>
#include <QPointF>
#include <QPointer>
#include <QString>
#include <QTimer>

#include <algorithm>
#include <cmath>

namespace Kadunce
{
// What a card in the hand waits for, chosen in Settings (CardTuning.h). Rested
// over a place, it is lit and the cards make way for it. Held on it goes
// further: over a card's middle it joins that one's Stack, and to a side the
// view turns, or Spread's row slides.
inline int placeRestMs() { return cardTuning().placeMs(); }
inline int stackRestMs() { return cardTuning().stackMs(); }
inline int edgeRestMs() { return cardTuning().edgeMs(); }
inline bool stillAt(QPointF hand, QPointF from) { return std::hypot(hand.x() - from.x(), hand.y() - from.y()) <= 24.0; }
// A hand over one place is never quite still. It rests there as long as it
// does not hurry on across it, now, however long it was still before.
struct HandPace {
    QPointF at;
    QElapsedTimer since;
    void start(QPointF hand)
    {
        at = hand;
        since.start();
    }
    [[nodiscard]] bool hurries(QPointF hand)
    {
        constexpr double Strays = 40.0, Hurries = 0.6; // px, and px a ms
        constexpr qint64 Lately = 100;
        const double way = std::hypot(hand.x() - at.x(), hand.y() - at.y());
        const bool quick = !since.isValid() || (way > Strays && way > Hurries * double(std::min(since.elapsed(), Lately)));
        if (quick || since.elapsed() >= Lately) start(hand);
        return quick;
    }
};
// How long the hand has rested on the place named, and how long the light
// takes to come up. A window let go sooner lands there all the same.
struct NamedLight {
    static constexpr int RisesMs = 120;
    QElapsedTimer since;
    HandPace pace;
    // Asked for by the wheel, a place waits for no rest.
    bool asked = false;
    void named(const DesktopStageController::BoardAim &was, const DesktopStageController::BoardAim &now, QPointF hand)
    {
        using Kind = DesktopStageController::BoardAim::Kind;
        // Rested on till it would join the Stack, it is the same card's middle.
        const auto middle = [](Kind kind) { return kind == Kind::Swap || kind == Kind::Stack; };
        // Once a Stack's title bars have parted, their gap goes with the hand.
        const bool among = since.isValid() && was.rung && now.rung;
        const bool same = was.target == now.target && was.side == now.side && was.stand == now.stand
            && (was.rung == now.rung || (among && since.elapsed() >= placeRestMs()))
            && (was.kind == now.kind || (middle(was.kind) && middle(now.kind)));
        if (same && since.isValid() && (asked || since.elapsed() >= placeRestMs() || !pace.hurries(hand))) return;
        since.start();
        pace.start(hand);
        asked = false;
    }
    // How far that wait has come, which is what the place's mark fills with.
    [[nodiscard]] double waited() const { return asked ? 1.0 : since.isValid() ? std::clamp(double(since.elapsed()) / placeRestMs(), 0.0, 1.0) : 0.0; }
    [[nodiscard]] float shows() const
    {
        return asked ? 1.0F : since.isValid() ? float(std::clamp(double(since.elapsed() - placeRestMs()) / RisesMs, 0.0, 1.0)) : 0.0F;
    }
    [[nodiscard]] bool stirs() const { return since.isValid() && since.elapsed() <= placeRestMs() + RisesMs + 50; }
};
// The cards make way for a place once the hand has rested on it, so nothing
// stirs under a window carried past. One let go sooner lands there all the same.
struct MakesWay {
    QTimer rest;
    QString output;
    DesktopStageController::BoardAim aim;
    QPointF at;
    HandPace pace;
    // A row in Spread parts for it, rather than cards on the Board.
    bool row = false;
    bool made = false;
    // Whether they make way for `next` now. Another place, or a hand still on
    // its way over this one, waits afresh.
    bool rests(const QString &on, const DesktopStageController::BoardAim &next, QPointF hand, bool parts)
    {
        const bool same = (made || rest.isActive()) && row == parts && output == on && aim.kind == next.kind
            && aim.target == next.target && aim.side == next.side && aim.stand == next.stand
            && (aim.rung == next.rung || (made && aim.rung && next.rung));
        made = made && same;
        const bool waits = !made && (!same || pace.hurries(hand));
        output = on;
        aim = next;
        row = parts;
        if (made) rest.stop();
        at = hand;
        if (!waits) return made;
        pace.start(hand);
        rest.start(placeRestMs());
        return made;
    }
    void stop()
    {
        rest.stop();
        made = false;
        aim = {};
    }
};
// A Board window carried by its title bar onto the Board's place map
// (BoardCarry.cpp): KWin's own move is ended at once, the window follows the
// hand, and the card under it shows its five places. Letting go does it.
struct BoardCarry {
    QPointer<KWin::EffectWindow> window;
    QString output;
    // Where the view stood when it was taken up.
    double offset = 0.0;
    QPointF contact;
    QPointF now;
    // Where it was drawn when taken up; it follows the hand from there.
    QRectF lifted;
    DesktopStageController::BoardAim aim;
    NamedLight light;
    // The wheel turned while it is held sizes it, like a volume knob
    // (WheelWidth.h). None until it is.
    std::optional<WheelWidthKnob> knob;
    double notches = 0.0;
    QElapsedTimer cranked;
    void forgetWidth() { knob.reset(); notches = 0.0; }
    // It filled the screen when taken up. KWin's own move can end that before
    // it is itself ended, so Escape gives it back.
    bool filled = false;
    // Held near the display's left or right edge, the view pages that way.
    QTimer edge;
    int edgeDirection = 0;
    QPointF edgeAt; // since when it is still there
    int turns = 0; // since it came there
    // It has turned since the hand came to that edge.
    bool pages = false;
    // In Spread, the side in whose strip the hand is, how long the row has
    // slid that way, and when it last moved (BoardHandTravel.h).
    int side = 0;
    double strip = 0.0;
    QElapsedTimer slides, slid;
    // Pulled down, the row stands out; it glides there and back.
    bool out = false;
    double outFrom = 0.0;
    QElapsedTimer outSince;
    [[nodiscard]] double outNow() const;
    // Rested over the middle of a card, it goes in front of that one's Stack
    // instead of trading places with it, and leans in to say so.
    QTimer rest;
    QElapsedTimer rested;
    HandPace restPace;
    Board::WindowId restsOn = Board::NoWindow;
    [[nodiscard]] double held(int dwell) const
    {
        return restsOn == Board::NoWindow || !rested.isValid() ? 0.0
            : std::clamp(double(rested.elapsed()) / std::max(1, dwell), 0.0, 1.0);
    }
    // The front of a Stack, held still by its title bar: its Stack's title
    // bars show, until it is drawn aside and carried after all.
    enum class Ladder { None, Armed, Still, Moves };
    Ladder ladder = Ladder::None;
    QTimer hold;
    QPointF ladderFrom;
    bool byFinger = false;
    QPointF travel;
    double turned = 0.0;
    // Lifted in Spread, by any part of its card.
    bool fromSpread = false;
    // Carried on from there, over the row.
    bool up = false;
    // The place it left, on screen, and on its way there.
    QRectF homeFrom, homeTo;
    QElapsedTimer homeMoves;
    // Taken out of a Stack by its title bar, which it goes back to unless it
    // is let go over a place.
    bool taken = false;
    // On the desktop it stands nowhere meanwhile: the rest of its Stack has
    // the place.
    [[nodiscard]] bool apart() const { return taken && !fromSpread; }
    // Near a side it is drawn smaller and kept on screen, 0 to 1.
    double tuck = 0.0;
    QElapsedTimer tucks;
    // Over a card it can be let go on, likewise.
    double over = 0.0;
    // How much smaller the row is drawn than as it was lifted.
    double drawn = 1.0;
    // An application another program carries, as the dock does (BoardPlacement.cpp):
    // its window, where it has one, stays where it is until it is let go.
    bool asked = false;
    bool running = false;
    QString name;
    QSizeF need;
    // Ends a carry whose requester has gone quiet.
    QTimer quiet;
};
}
