/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "CarryRow.h"
#include "DesktopStageController.h"

#include <QElapsedTimer>
#include <QPointF>
#include <QPointer>
#include <QString>
#include <QTimer>

namespace Kadunce
{
// How long the hand rests at a display's edge before the view pages.
constexpr int EdgeRestMs = 400;
// How long a place stays the one named before it is lit, and how long the
// light takes to come up. A window let go sooner lands there all the same.
struct NamedLight {
    static constexpr int WaitsMs = 250;
    static constexpr int RisesMs = 120;
    QElapsedTimer since;
    void named(const DesktopStageController::BoardAim &was, const DesktopStageController::BoardAim &now)
    {
        using Kind = DesktopStageController::BoardAim::Kind;
        // Rested on till it would join the Stack, it is the same card's middle.
        const auto middle = [](Kind kind) { return kind == Kind::Swap || kind == Kind::Stack; };
        const bool same = was.target == now.target && was.side == now.side
            && (was.kind == now.kind || (middle(was.kind) && middle(now.kind)));
        if (!same || !since.isValid()) since.start();
    }
    [[nodiscard]] float shows() const
    {
        return since.isValid() ? float(std::clamp(double(since.elapsed() - WaitsMs) / RisesMs, 0.0, 1.0)) : 0.0F;
    }
    [[nodiscard]] bool stirs() const { return since.isValid() && since.elapsed() <= WaitsMs + RisesMs + 50; }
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
    // It filled the screen when taken up. KWin's own move can end that before
    // it is itself ended, so Escape gives it back.
    bool filled = false;
    // Held near the display's left or right edge, the view pages that way.
    QTimer edge;
    int edgeDirection = 0;
    // Rested over the middle of a card, it goes in front of that one's Stack
    // instead of trading places with it, and leans in to say so.
    QTimer rest;
    QElapsedTimer rested;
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
    QPointF travel;
    double turned = 0.0;
    // Lifted in Spread, by any part of its card.
    bool fromSpread = false;
    // Carried on from there, over the rest closed up: where it leans the row
    // from, since when, and what it names, which the row parts for once it
    // has named it a moment.
    bool up = false;
    CarryLean lean;
    QElapsedTimer leant;
    bool sliding = false;
    QTimer part;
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
