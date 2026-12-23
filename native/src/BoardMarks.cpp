/* SPDX-License-Identifier: GPL-2.0-or-later */
// The marks on the card under the hand while another is carried over it, on
// the Board and in its Spread: a bar at each side it can be set beside, and a
// block in the middle, where it trades places or joins the Stack. They show
// at once. The one the hand is on is lit and fills while it rests
// there, and once full the cards make way, or the Stack takes it.

#include "BoardCarry.h"
#include "BoardStage.h"
#include "EffectInternal.h"
#include "PanePlaces.h"
#include "PaneStackAim.h"

#include <core/output.h>
#include <core/renderviewport.h>
#include <effect/effecthandler.h>

#include <QGuiApplication>
#include <QPalette>

namespace Kadunce
{
namespace
{
using Kind = DesktopStageController::BoardAim::Kind;

constexpr int ComesUpMs = 120;

// The place of its target's card an aim is at; none where it is at no card's.
std::optional<PanePlace> markOf(const DesktopStageController::BoardAim &aim)
{
    // Off the top edge on the desktop it is the display that is named.
    if (aim.kind == Kind::Alone && !aim.after) return std::nullopt;
    if (aim.kind == Kind::Swap || aim.kind == Kind::Stack) return PanePlace::Middle;
    if (aim.kind != Kind::Beside && aim.kind != Kind::Edge && aim.kind != Kind::Alone) return std::nullopt;
    switch (aim.side) {
    case Board::Side::Left: return PanePlace::Left;
    case Board::Side::Right: return PanePlace::Right;
    case Board::Side::Above: return PanePlace::Top;
    case Board::Side::Below: return PanePlace::Bottom;
    }
    return std::nullopt;
}
}

DesktopStageController::BoardOffers DesktopStageController::boardOffers(const QString &key, KWin::EffectWindow *carried,
                                                                        Board::WindowId target, QSizeF need) const
{
    BoardOffers offers;
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend()) return offers;
    const BoardOnDisplay shown = board->hand && board->spread ? boardAsShown(*board) : *board;
    const Board::NodeId place = shown.layout.placeOf(target);
    if (place == Board::NoNode) return offers;
    offers.card = shown.onScreen(shown.layout.rectOf(place));
    const QRectF &card = offers.card;
    // Asked as a hand there would ask, so a mark never promises what a drop
    // would not do.
    const auto at = [&](double x, double y) {
        return boardAim(key, carried, QPointF(card.left() + card.width() * x, card.top() + card.height() * y), {}, need);
    };
    constexpr double Near = 0.12;
    const auto sideways = [](const BoardAim &aim) { return aim.kind != BoardAim::Kind::None; };
    const auto over = [](const BoardAim &aim, Board::Side side) { return aim.kind == BoardAim::Kind::Beside && aim.side == side; };
    offers.left = sideways(at(Near, 0.5));
    offers.right = sideways(at(1.0 - Near, 0.5));
    offers.top = over(at(0.5, Near), Board::Side::Above);
    offers.bottom = over(at(0.5, 1.0 - Near), Board::Side::Below);
    offers.stacks = boardStacksOn(key, carried, target, need);
    offers.middle = offers.stacks || boardHolding(carried) == key;
    return offers;
}

void BoardStage::markCard(const QString &output, KWin::EffectWindow *carried, const DesktopStageController::BoardAim &aim, QSizeF need)
{
    const Board::WindowId on = markOf(aim) ? aim.target : Board::NoWindow;
    const bool same = on == m_marks.on && output == m_marks.output;
    // A row in Spread that parts under the hand can change what a card takes.
    if (same && (on == Board::NoWindow || aim.kind == m_marks.kind)) return;
    if (!same) {
        m_marks = {};
        m_marks.output = output;
        m_marks.on = on;
        m_marks.since.start();
    }
    m_marks.kind = aim.kind;
    if (on != Board::NoWindow) m_marks.offers = m_effect->m_desktopStage->boardOffers(output, carried, on, need);
}

void BoardStage::drawMarks(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
                           const KWin::Region &deviceRegion, KWin::LogicalOutput *screen)
{
    if (!screen || m_marks.on == Board::NoWindow || m_marks.output != screen->name() || !m_effect->m_desktopStage || ladderShown()) return;
    const bool own = m_carry && (m_carry->window || m_carry->asked) && m_carry->output == m_marks.output;
    const bool visiting = !own && m_visitor && m_visitor->window && !m_visitor->since.isValid() && m_visitor->output == m_marks.output
        && m_visitor->window == (m_carry ? m_carry->window : m_effect->m_carriedWindow)
        && m_effect->m_desktopStage->boardCanHold(m_visitor->output, m_visitor->window);
    if (!own && !visiting) return;
    const auto &aim = own ? m_carry->aim : m_visitor->aim;
    const auto named = markOf(aim);
    if (!named || aim.target != m_marks.on) return;
    const NamedLight *light = own ? &m_carry->light : m_visitorLight.get();
    // Where the card is drawn now, as it may still be on its way there.
    KWin::EffectWindow *window = m_effect->m_desktopStage->boardWindow(m_marks.output, m_marks.on);
    const auto drawn = m_drawn.constFind(window);
    const QRectF card = drawn != m_drawn.cend() ? drawnNow(*drawn) : m_marks.offers.card;
    const QRectF area(screen->geometry());
    if (card.isEmpty() || !card.intersects(area)) return;

    const bool middle = *named == PanePlace::Middle;
    const bool stacked = aim.kind == Kind::Stack;
    // Full, a side gives way to the place itself.
    const float gone = middle || !light ? 0.0F : light->shows();
    const float up = float(std::clamp(double(m_marks.since.elapsed()) / ComesUpMs, 0.0, 1.0)) * (1.0F - gone);
    if (up <= 0.0F) return;
    const double waited = light ? light->waited() : 1.0;
    // One that has nothing to trade joins the Stack at once.
    const double held = !m_marks.offers.stacks ? 0.0 : own && !m_carry->asked ? (stacked ? 1.0 : m_carry->held(int(paneStackDwell()))) : waited;

    const QColor accent = QGuiApplication::palette().color(QPalette::Highlight);
    const QVector3D ink(float(accent.redF()), float(accent.greenF()), float(accent.blueF()));
    const auto fill = [&](const QRectF &box, float surface, float ring, std::optional<float> radius, std::optional<QVector3D> in = std::nullopt) {
        if (box.width() <= 0.0 || box.height() <= 0.0) return;
        QList<QRectF> parts;
        for (const auto &dirty : deviceRegion.rects()) {
            const QRectF part = QRectF(viewport.mapFromDeviceCoordinates(KWin::RectF(dirty))).intersected(box).intersected(area);
            if (!part.isEmpty()) parts.append(part);
        }
        m_effect->fillDestinationParts(renderTarget, viewport, parts, box, surface * up, ring * up, in.value_or(ink), radius);
    };
    // Smaller on a card pulled back in Spread, never too thin to see.
    const double thick = std::clamp(std::min(card.width(), card.height()) * 0.014, 6.0, 10.0);
    const double inset = thick * 1.75;
    const double share = PanePlaceMiddleShare;
    const double wide = card.width() * share, high = card.height() * share;
    const QPointF centre = card.center();
    struct Mark { PanePlace place; bool offered; QRectF box; };
    const Mark sides[] = {
        {PanePlace::Left, m_marks.offers.left, QRectF(card.left() + inset, centre.y() - high / 2.0, thick, high)},
        {PanePlace::Right, m_marks.offers.right, QRectF(card.right() - inset - thick, centre.y() - high / 2.0, thick, high)},
        {PanePlace::Top, m_marks.offers.top, QRectF(centre.x() - wide / 2.0, card.top() + inset, wide, thick)},
        {PanePlace::Bottom, m_marks.offers.bottom, QRectF(centre.x() - wide / 2.0, card.bottom() - inset - thick, wide, thick)}};
    for (const Mark &mark : sides) {
        const bool lit = mark.place == *named;
        if (!lit && (!mark.offered || stacked)) continue;
        // Edged dark and then in the color, a bar shows on a window of any.
        // The one aimed at stands out thicker, and fills bright from its
        // middle to both its ends.
        const bool tall = mark.box.height() > mark.box.width();
        const double more = lit ? thick * 0.3 : 0.0;
        const QRectF bar = tall ? mark.box.adjusted(-more, 0.0, more, 0.0) : mark.box.adjusted(0.0, -more, 0.0, more);
        const float round = float(std::min(bar.width(), bar.height()) / 2.0);
        constexpr double Edge = 2.0;
        fill(bar.adjusted(-Edge, -Edge, Edge, Edge), 0.55F, 0.0F, round + float(Edge), QVector3D());
        fill(bar, 0.85F, 0.0F, round);
        if (!lit) continue;
        const QSizeF full = bar.size();
        QRectF done(QPointF(), QSizeF(tall ? full.width() : full.width() * waited, tall ? full.height() * waited : full.height()));
        done.moveCenter(bar.center());
        fill(done, 1.0F, 0.0F, round, ink * 0.35F + QVector3D(0.65F, 0.65F, 0.65F));
    }
    if (!m_marks.offers.middle && !middle) return;
    const QRectF block(centre.x() - wide / 2.0, centre.y() - high / 2.0, wide, high);
    fill(block, middle ? 0.16F : 0.1F, middle ? 0.95F : 0.4F, std::nullopt);
    // From its foot, until the Stack takes it.
    if (middle && held > 0.0) {
        const double risen = block.height() * held;
        fill(QRectF(block.left(), block.bottom() - risen, block.width(), risen), 0.3F, 0.0F, std::nullopt);
    }
}
}
