/* SPDX-License-Identifier: GPL-2.0-or-later */
// The Board's title-bar carry: a Board window dragged by its title bar on a
// Board display is carried onto the Board's place map instead of moved by
// KWin. The card under the hand shows its five places, as Connected's does:
// a side sets the window beside it there, the middle trades their places,
// and the Board's own outer band gives it a column or row of its own at that
// edge. Letting go does it; let go where it started, nothing changes.

#include "BoardCarry.h"
#include "BoardInput.h"
#include "BoardStage.h"
#include "EffectInternal.h"
#include "PanePlaces.h"
#include "PaneStackAim.h"
#include "StaleTouchRelease.h"

#include <core/output.h>
#include <effect/effecthandler.h>
#include <input.h>
#include <window.h>

#include <QEasingCurve>
#include <QGuiApplication>
#include <QPalette>

namespace Kadunce
{
namespace
{
// How near the display's left or right edge the hand pages the view, and how
// long it rests there first.
constexpr double EdgeReach = 24.0;
constexpr int EdgeRestMs = 400;

const char *kindName(DesktopStageController::BoardAim::Kind kind)
{
    switch (kind) {
    case DesktopStageController::BoardAim::Kind::None: return "nothing";
    case DesktopStageController::BoardAim::Kind::Beside: return "a side";
    case DesktopStageController::BoardAim::Kind::Swap: return "the middle";
    case DesktopStageController::BoardAim::Kind::Edge: return "the Board's edge";
    case DesktopStageController::BoardAim::Kind::Stack: return "the Stack";
    }
    return "nothing";
}
}

bool BoardStage::beginCarry(KWin::EffectWindow *window)
{
    if (!window || !window->window() || !window->isUserMove() || window->isUserResize() || !m_effect->m_desktopStage)
        return false;
    // The title bar asks again while the carry still holds it: KWin's move
    // is ended again, and the carry goes on.
    const bool again = m_carry && m_carry->window == window;
    const auto found = m_drawn.constFind(window);
    if (!again && (m_carry || found == m_drawn.cend() || !m_onNow.contains(found->output))) return false;
    const auto *touch = KWin::input() ? KWin::input()->touch() : nullptr;
    const bool touched = touch && touch->touchPointCount() > 0;
    QPointer<KWin::EffectWindow> guarded = window;
    QTimer::singleShot(0, this, [guarded, touched] {
        if (guarded && guarded->window()) StaleTouchRelease::cancel(guarded->window(), touched);
    });
    if (again) return true;
    startCarry(window, KWin::effects->cursorPos());
    qInfo() << "Kadunce" << Revision << "Board on" << found->output << "carries" << applicationIdentity(window)
            << "by its title bar onto its place map" << (touched ? "by touch" : "by the pointer");
    repaint(Repaint::Tick);
    return true;
}

void BoardStage::startCarry(KWin::EffectWindow *window, QPointF at)
{
    const auto found = m_drawn.constFind(window);
    m_carry = std::make_unique<BoardCarry>();
    m_carry->window = window;
    m_carry->output = found->output;
    m_carry->offset = m_effect->m_desktopStage->boardOffset(found->output);
    m_carry->lifted = drawnNow(*found);
    m_carry->contact = m_carry->now = at;
    m_carry->edge.setSingleShot(true);
    m_carry->edge.setInterval(EdgeRestMs);
    connect(&m_carry->edge, &QTimer::timeout, this, [this] { carryPage(); });
    m_carry->rest.setSingleShot(true);
    connect(&m_carry->rest, &QTimer::timeout, this, [this] { carryAim(); });
    m_input->carrying = true;
}

bool BoardStage::carries(const KWin::EffectWindow *window) const
{
    return m_carry && window && m_carry->window == window;
}

void BoardStage::carryMove(QPointF at)
{
    if (!m_carry || !m_carry->window) {
        carryEnd(false);
        return;
    }
    // The first contact of a touch carry is where the hand is.
    if (!m_carry->fromSpread && m_carry->contact == m_carry->now && m_carry->now != at && !KWin::effects->cursorPos().isNull()
        && QLineF(m_carry->now, at).length() > 200.0)
        m_carry->contact = at;
    m_carry->now = at;
    carryAim();
    // Rested near the display's left or right edge, the view pages that way.
    int direction = 0;
    if (KWin::LogicalOutput *output = KWin::effects->screenAt(at.toPoint()); output && output->name() == m_carry->output) {
        const QRectF area(output->geometry());
        if (at.x() < area.left() + EdgeReach) direction = -1;
        else if (at.x() > area.right() - EdgeReach) direction = 1;
    }
    if (direction != m_carry->edgeDirection) {
        m_carry->edgeDirection = direction;
        if (direction) m_carry->edge.start();
        else m_carry->edge.stop();
    }
    repaint(Repaint::Tick);
}

void BoardStage::carryAim()
{
    using Kind = DesktopStageController::BoardAim::Kind;
    if (!m_carry || !m_effect->m_desktopStage) return;
    auto aim = m_effect->m_desktopStage->boardAim(m_carry->output, m_carry->window, m_carry->now, m_carry->aim);
    // Let go soon over a card's middle, the two trade places; held there as
    // long as a card is held over another in Spread, it joins its Stack.
    const Board::WindowId over = aim.kind == Kind::Swap ? aim.target : Board::NoWindow;
    if (over != m_carry->restsOn) {
        m_carry->restsOn = over;
        if (over == Board::NoWindow) {
            m_carry->rest.stop();
        } else {
            m_carry->rested.start();
            m_carry->rest.start(int(paneStackDwell()));
            m_frames.start();
        }
    }
    if (over != Board::NoWindow && m_carry->rested.elapsed() >= paneStackDwell()
        && m_effect->m_desktopStage->boardStacksOn(m_carry->output, m_carry->window, over)) aim.kind = Kind::Stack;
    if (aim.kind != m_carry->aim.kind || aim.target != m_carry->aim.target || aim.side != m_carry->aim.side)
        qInfo() << "Kadunce" << Revision << "Board carry of" << applicationIdentity(m_carry->window) << "names"
                << kindName(aim.kind) << int(aim.side);
    m_carry->aim = aim;
    repaint(Repaint::Tick);
}

QRectF BoardStage::carriedBox() const
{
    // Leaning into the Stack it would join, it shrinks about the hand.
    const QRectF box = m_carry->lifted.translated(m_carry->now - m_carry->contact);
    if (m_carry->aim.kind != DesktopStageController::BoardAim::Kind::Stack) return box;
    constexpr double Shrunk = 0.8;
    constexpr double LeansWithinMs = 150.0;
    const double t = std::clamp(double(m_carry->rested.elapsed() - paneStackDwell()) / LeansWithinMs, 0.0, 1.0);
    const double scale = 1.0 - (1.0 - Shrunk) * QEasingCurve(QEasingCurve::OutQuad).valueForProgress(t);
    return QRectF(m_carry->now + (box.topLeft() - m_carry->now) * scale, box.size() * scale);
}

bool BoardStage::carryStirs() const
{
    return m_carry && m_carry->restsOn != Board::NoWindow && m_carry->rested.elapsed() < paneStackDwell() + 200;
}

void BoardStage::carryPage()
{
    if (!m_carry || !m_carry->edgeDirection || !m_effect->m_desktopStage) return;
    qInfo() << "Kadunce" << Revision << "Board carry rests at the" << (m_carry->edgeDirection > 0 ? "right" : "left")
            << "edge, so the view pages";
    (void)m_effect->m_desktopStage->boardPage(m_carry->now, m_carry->edgeDirection);
    carryAim();
    // Held there, it pages on once the slide has settled.
    m_carry->edge.start(EdgeRestMs + travelDuration());
}

bool BoardStage::visit(KWin::EffectWindow *window, KWin::LogicalOutput *output, QPointF at)
{
    if (!window || !isOn(output) || !m_effect->m_desktopStage || holds(window)) {
        m_visitor.reset();
        return false;
    }
    Visitor next{window, output->name(), {}, {}};
    next.aim = m_effect->m_desktopStage->boardAim(next.output, window, at,
        m_visitor && m_visitor->window == window ? m_visitor->aim : DesktopStageController::BoardAim{});
    // From another display there is nothing to trade places with: over a
    // card's middle it joins that card's Stack.
    if (next.aim.kind == DesktopStageController::BoardAim::Kind::Swap
        && m_effect->m_desktopStage->boardStacksOn(next.output, window, next.aim.target))
        next.aim.kind = DesktopStageController::BoardAim::Kind::Stack;
    next.since.start();
    m_visitor = next;
    return true;
}

std::optional<DesktopStageController::BoardAim> BoardStage::takeLanding(const KWin::EffectWindow *window)
{
    // It lands once its application answers the move between displays.
    constexpr qint64 LandsWithinMs = 3000;
    if (!m_visitor || m_visitor->window != window || m_visitor->since.elapsed() > LandsWithinMs) return std::nullopt;
    const auto aim = m_visitor->aim;
    m_visitor.reset();
    return aim;
}

void BoardStage::sendAway(KWin::EffectWindow *window, KWin::LogicalOutput *there)
{
    if (!window || !window->window() || !there) return;
    // Its place may be off screen by now; the move is still a person's.
    if (auto held = m_drawn.find(window); held != m_drawn.end()) held->tier = Board::Tier::Live;
    // KWin keeps a window's position relative to the display it leaves, so a
    // parked one would land off the other too: it starts from its own display.
    if (const auto *own = window->screen(); own && !own->geometry().intersects(window->frameGeometry().toRect()))
        window->window()->move(QPointF(own->geometry().topLeft()));
    window->window()->sendToOutput(there);
}

void BoardStage::carryEnd(bool commit)
{
    if (!m_carry) return;
    const auto held = carriedBox();
    if (commit) carryAim();
    std::unique_ptr<BoardCarry> carry = std::move(m_carry);
    m_input->carryOver();
    carry->edge.stop();
    carry->rest.stop();
    if (carry->window && !carry->window->isDeleted() && m_effect->m_desktopStage) {
        // It glides from the hand to where it goes.
        if (auto drawn = m_drawn.find(carry->window.data()); drawn != m_drawn.end()) {
            drawn->to = held;
            drawn->clock.invalidate();
        }
        // Let go over another display, it goes there as a window sent there does.
        KWin::LogicalOutput *there = KWin::effects->screenAt(carry->now.toPoint());
        if (commit && there && there->name() != carry->output) {
            qInfo() << "Kadunce" << Revision << "Board carry takes" << applicationIdentity(carry->window) << "to" << there->name();
            // The person goes with it, so Spread closes where it was opened
            // from: always, whichever window was in use. Queued ahead of the
            // window's own activation there, which reads as one called.
            QTimer::singleShot(0, this, [this, name = carry->output] {
                if (m_effect->m_desktopStage) (void)m_effect->m_desktopStage->boardCloseSpread(name);
            });
            sendAway(carry->window, there);
            repaint(Repaint::Tick);
            return;
        }
        const auto &aim = carry->aim;
        if (commit && aim.kind != DesktopStageController::BoardAim::Kind::None) {
            if (!m_effect->m_desktopStage->boardDrop(carry->output, carry->window, aim)) {
                m_effect->m_desktopStage->boardPutBack(carry->output, carry->window, carry->offset, !commit);
                qInfo() << "Kadunce" << Revision << "Board carry of" << applicationIdentity(carry->window)
                        << "changed nothing";
            }
        } else {
            m_effect->m_desktopStage->boardPutBack(carry->output, carry->window, carry->offset, !commit);
            qInfo() << "Kadunce" << Revision << "Board puts" << applicationIdentity(carry->window) << "back where it was:"
                    << (commit ? "let go over its own place" : "Escape");
        }
    }
    repaint(Repaint::Tick);
}

void BoardStage::drawCarry(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
                           const KWin::Region &deviceRegion, KWin::LogicalOutput *screen)
{
    drawSpread(renderTarget, viewport, deviceRegion, screen);
    if (!screen || !m_effect->m_desktopStage) return;
    const bool own = m_carry && m_carry->window && screen->name() == m_carry->output;
    const bool visiting = !m_carry && m_visitor && m_visitor->window && m_visitor->window == m_effect->m_carriedWindow
        && screen->name() == m_visitor->output;
    if (!own && !visiting) return;
    const auto partsOf = [&](const QRectF &box) {
        QList<QRectF> parts;
        for (const auto &dirty : deviceRegion.rects()) {
            const QRectF part = QRectF(viewport.mapFromDeviceCoordinates(KWin::RectF(dirty))).intersected(box);
            if (!part.isEmpty()) parts.append(part);
        }
        return parts;
    };
    const QColor accent = QGuiApplication::palette().color(QPalette::Highlight);
    const QVector3D ink(float(accent.redF()), float(accent.greenF()), float(accent.blueF()));
    const auto fill = [&](const QRectF &box, float surface, float ring) {
        if (box.width() > 0 && box.height() > 0)
            m_effect->fillDestinationParts(renderTarget, viewport, partsOf(box), box, surface, ring, ink);
    };
    // Each card faintly; the one under the hand with its four side bars, the
    // named place strong.
    for (const QRectF &card : m_effect->m_desktopStage->boardCards(screen->name(), own ? m_carry->window : m_visitor->window))
        fill(card, 0.03f, 0.35f);
    const auto &aim = own ? m_carry->aim : m_visitor->aim;
    using Kind = DesktopStageController::BoardAim::Kind;
    if (aim.kind == Kind::Swap || aim.kind == Kind::Stack) {
        // Held on, the card fills from its foot until it would take the
        // window into its Stack.
        const double held = aim.kind == Kind::Stack ? 1.0 : own ? m_carry->held(int(paneStackDwell())) : 0.0;
        fill(aim.card, 0.08f, 0.9f);
        const double risen = aim.card.height() * held;
        fill(QRectF(aim.card.left(), aim.card.bottom() - risen, aim.card.width(), risen), 0.17f, 0.f);
        return;
    }
    if (aim.kind == Kind::Edge) {
        fill(aim.named, 0.85f, 0.f);
        return;
    }
    if (aim.kind != Kind::Beside) return;
    const QRectF f = aim.card;
    const double share = PanePlaceMiddleShare;
    const QRectF middle(f.center().x() - f.width() * share / 2, f.center().y() - f.height() * share / 2,
                        f.width() * share, f.height() * share);
    const double inset = 14.0, thick = 8.0;
    const QRectF bars[4] = {QRectF(f.left() + inset, middle.top(), thick, middle.height()),
                            QRectF(f.right() - inset - thick, middle.top(), thick, middle.height()),
                            QRectF(middle.left(), f.top() + inset, middle.width(), thick),
                            QRectF(middle.left(), f.bottom() - inset - thick, middle.width(), thick)};
    for (const QRectF &bar : bars) fill(bar, bar == aim.named ? 0.85f : 0.25f, 0.f);
}
}
