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
#include "LogPlace.h"
#include "PanePlaces.h"
#include "PaneStackAim.h"
#include "StackScrub.h"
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
// How near the display's left or right edge the hand pages the view.
constexpr double EdgeReach = 24.0;
// A window let go over another display lands once its application answers the
// move between them.
constexpr qint64 LandsWithinMs = 3000;
// How long an application may take to draw the size that takes its window to
// the display it was sent to.
constexpr int AnswersWithinMs = 3000;

const char *kindName(DesktopStageController::BoardAim::Kind kind)
{
    switch (kind) {
    case DesktopStageController::BoardAim::Kind::None: return "nothing";
    case DesktopStageController::BoardAim::Kind::Beside: return "a side";
    case DesktopStageController::BoardAim::Kind::Swap: return "the middle";
    case DesktopStageController::BoardAim::Kind::Edge: return "the Board's edge";
    case DesktopStageController::BoardAim::Kind::Stack: return "the Stack";
    case DesktopStageController::BoardAim::Kind::Alone: return "a view of its own";
    case DesktopStageController::BoardAim::Kind::Whole: return "the whole screen";
    case DesktopStageController::BoardAim::Kind::Home: return "the place it left";
    case DesktopStageController::BoardAim::Kind::Desktop: return "the desktop";
    case DesktopStageController::BoardAim::Kind::Stand: return "a part of its view";
    case DesktopStageController::BoardAim::Kind::First: return "an empty display";
    }
    return "nothing";
}
}

bool BoardStage::beginCarry(KWin::EffectWindow *window)
{
    if (!window || !window->window() || !window->isUserMove() || window->isUserResize() || !m_effect->m_desktopStage)
        return false;
    looseTaken(window);
    // The title bar asks again while the carry still holds it: KWin's move
    // is ended again, and the carry goes on.
    if (m_carry && m_carry->asked) endAsked(false);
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
    // The pointer stays where the mouse left it while a finger carries.
    startCarry(window, touched ? touch->position() : KWin::effects->cursorPos());
    if (m_carry) m_carry->byFinger = touched;
    armLadder();
    qInfo() << "Kadunce" << Revision << "Board on" << found->output << "carries" << applicationIdentity(window)
            << "by its title bar onto its place map" << (touched ? "by touch" : "by the pointer");
    repaint(Repaint::Tick);
    return true;
}

void BoardStage::startCarry(KWin::EffectWindow *window, QPointF at)
{
    placedByHand(window);
    const auto found = m_drawn.constFind(window);
    m_carry = std::make_unique<BoardCarry>();
    m_marks = {};
    m_carry->window = window;
    m_carry->output = found->output;
    m_carry->filled = m_effect->m_desktopStage->boardFills(window);
    m_carry->offset = m_effect->m_desktopStage->boardOffset(found->output);
    m_carry->lifted = drawnNow(*found);
    m_carry->contact = m_carry->now = at;
    m_carry->edge.setSingleShot(true);
    connect(&m_carry->edge, &QTimer::timeout, this, [this] { carryPage(); });
    m_carry->rest.setSingleShot(true);
    connect(&m_carry->rest, &QTimer::timeout, this, [this] { carryAim(); });
    m_input->carrying = true;
}

void BoardStage::placedByHand(KWin::EffectWindow *window) const
{
    m_effect->keepWherePut(window);
}

bool BoardStage::carries(const KWin::EffectWindow *window) const
{
    return m_carry && !m_carry->asked && window && m_carry->window == window;
}

void BoardStage::carryMove(QPointF at)
{
    if (!m_carry || (!m_carry->window && (!m_carry->asked || m_carry->running))) {
        if (m_carry && m_carry->asked) endAsked(false);
        else carryEnd(false);
        return;
    }
    m_carry->now = at;
    if (ladderFollows(at)) return;
    drawOut();
    if (m_carry->fromSpread) {
        carryUp();
        carrySides();
        carryAim();
    } else {
        carryAim();
    }
    if (carryTucks() && !m_frames.isActive()) m_frames.start();
    if (m_carry->up) {
        repaint(Repaint::Tick);
        return;
    }
    // Rested near the display's left or right edge, the view pages that way.
    const int direction = carryEdge();
    if (direction != m_carry->edgeDirection) m_carry->turns = 0;
    // Along that edge, on its way to a corner, it is not at rest.
    if (direction != m_carry->edgeDirection || (direction && !stillAt(at, m_carry->edgeAt))) {
        m_carry->edgeDirection = direction;
        m_carry->edgeAt = at;
        if (direction) m_carry->edge.start(edgeRestMs());
        else m_carry->edge.stop();
    }
    if (!direction) m_carry->pages = false;
    repaint(Repaint::Tick);
}

void BoardStage::drawOut()
{
    // A title bar is its own card's: drawn away from its Stack it leaves alone,
    // and the next one shows in the place.
    if (m_carry->fromSpread || m_carry->asked || m_carry->taken || m_carry->ladder != BoardCarry::Ladder::None
        || QLineF(m_carry->contact, m_carry->now).length() < StackScrubSlop) return;
    if (m_effect->m_desktopStage->boardDrawOut(m_carry->output, m_carry->window)) m_carry->taken = true;
}

int BoardStage::carryEdge() const
{
    const KWin::LogicalOutput *output = KWin::effects->screenAt(m_carry->now.toPoint());
    if (!output || output->name() != m_carry->output) return 0;
    const QRectF area(output->geometry());
    return m_carry->now.x() < area.left() + EdgeReach ? -1 : m_carry->now.x() > area.right() - EdgeReach ? 1 : 0;
}

double BoardCarry::outNow() const
{
    const double to = out ? 1.0 : 0.0;
    const int duration = motion(CarryZoomDuration);
    if (duration <= 1 || !outSince.isValid() || outSince.elapsed() >= duration) return to;
    return outFrom + (to - outFrom) * QEasingCurve(QEasingCurve::InOutCubic).valueForProgress(double(outSince.elapsed()) / duration);
}

double BoardStage::carryLean() const
{
    if (!m_carry || !m_carry->up || m_carry->asked) return 0.0;
    const KWin::LogicalOutput *output = KWin::effects->screenAt(m_carry->now.toPoint());
    if (!output || output->name() != m_carry->output) return 0.0;
    const QRectF area(output->geometry());
    return handLean(m_carry->now.x(), m_carry->strip, area.left(), area.width());
}

int BoardStage::carryTurns() const
{
    const double lean = m_effect->m_desktopStage ? carryLean() : 0.0;
    const int side = lean > 0.0 ? 1 : lean < 0.0 ? -1 : 0;
    return side && m_effect->m_desktopStage->boardCanSlideHand(m_carry->output, side) ? side : 0;
}

void BoardStage::carrySides()
{
    const int side = carryTurns();
    if (side == m_carry->side) return;
    // In the middle a Stack's title bars may want the same wait (rungsRest).
    m_carry->edge.stop();
    m_carry->edgeDirection = 0;
    m_carry->side = side;
    m_carry->slides.invalidate();
    if (side) m_carry->edge.start(edgeRestMs() / 2);
}

bool BoardStage::carrySlides()
{
    if (!m_carry || !m_carry->slides.isValid() || !m_effect->m_desktopStage) return false;
    const double seconds = std::clamp(double(m_carry->slid.restart()) / 1000.0, 0.0, 0.05);
    if (carryTurns() == m_carry->side)
        (void)m_effect->m_desktopStage->boardSlideHand(m_carry->output, handSlideSpeed(carryLean(), double(m_carry->slides.elapsed())) * seconds);
    // At the row's end what is there can open.
    carrySides();
    carryAim();
    return m_carry->slides.isValid();
}

bool BoardStage::carryZooms()
{
    if (!m_carry || !m_carry->outSince.isValid() || !m_carry->up || !m_effect->m_desktopStage) return false;
    m_carry->drawn = m_effect->m_desktopStage->boardPull(m_carry->output, m_carry->outNow(), m_carry->now);
    const bool more = m_carry->outSince.elapsed() < motion(CarryZoomDuration);
    if (!more) m_carry->outSince.invalidate();
    // What is under the hand has changed.
    carrySides();
    carryAim();
    return more;
}

bool BoardStage::carryPasses() const
{
    if (m_carry->up) return carryTurns() != 0;
    const int edge = m_carry->pages ? carryEdge() : 0;
    return edge && !m_effect->m_desktopStage->boardSpread(m_carry->output) && m_effect->m_desktopStage->boardCanPage(m_carry->now, edge);
}

void BoardStage::carryAim()
{
    using Kind = DesktopStageController::BoardAim::Kind;
    if (!m_carry || !m_effect->m_desktopStage) return;
    KWin::EffectWindow *as = carriedAs();
    // Over another display's Board, that one's places are what it can take.
    if (KWin::LogicalOutput *there = m_carry->asked || !everywhere() ? nullptr : KWin::effects->screenAt(m_carry->now.toPoint());
        there && there->name() != m_carry->output && isOn(there)) {
        m_carry->aim = {};
        m_carry->restsOn = Board::NoWindow;
        m_carry->rest.stop();
        if (m_carry->up) {
            carrySides();
            carryParts();
        }
        (void)visit(m_carry->window, there, m_carry->now);
        repaint(Repaint::Tick);
        return;
    }
    if (!m_carry->asked && everywhere()) {
        if (m_visitor) m_carry->forgetWidth();
        m_visitor.reset();
        seeOffGuest();
    }
    if (aimsAtDesktop()) return;
    const bool guest = m_carry->asked && m_effect->m_desktopStage->boardHolding(as) != m_carry->output
        && m_effect->m_desktopStage->boardHost(m_carry->output);
    auto aim = m_effect->m_desktopStage->boardAim(m_carry->output, as, m_carry->now, m_carry->aim, m_carry->need);
    // Let go near where it left its Stack, it goes back to it.
    constexpr double BackWithin = 56.0;
    if (m_carry->apart() && QLineF(m_carry->contact, m_carry->now).length() < BackWithin
        && m_effect->m_desktopStage->boardOffset(m_carry->output) == m_carry->offset) aim = {};
    // One that has no place here has none to trade: over a card's middle it
    // joins that card's Stack, where both fit.
    if (aim.kind == Kind::Swap
        && (m_carry->apart() || (m_carry->asked && m_effect->m_desktopStage->boardHolding(as) != m_carry->output))) {
        if (m_effect->m_desktopStage->boardStacksOn(m_carry->output, as, aim.target, m_carry->need)) aim.kind = Kind::Stack;
        else aim = {};
    }
    // Let go soon over a card's middle, the two trade places; held still
    // there for twice the hold, it joins its Stack.
    const Board::WindowId over = aim.kind == Kind::Swap ? aim.target : Board::NoWindow;
    if (over != m_carry->restsOn || (over != Board::NoWindow && m_carry->rested.elapsed() < stackRestMs() && m_carry->restPace.hurries(m_carry->now))) {
        m_carry->restsOn = over;
        m_carry->restPace.start(m_carry->now);
        if (over == Board::NoWindow) {
            m_carry->rest.stop();
        } else {
            m_carry->rested.start();
            m_carry->rest.start(stackRestMs());
            m_frames.start();
        }
    }
    // Asked a little early, or for a hold made longer since, it asks again.
    if (over != Board::NoWindow && !m_carry->rest.isActive() && m_carry->rested.elapsed() < stackRestMs())
        m_carry->rest.start(int(stackRestMs() - m_carry->rested.elapsed()) + 1);
    if (over != Board::NoWindow && m_carry->rested.elapsed() >= stackRestMs()
        && m_effect->m_desktopStage->boardStacksOn(m_carry->output, as, over)) aim.kind = Kind::Stack;
    if (aim.kind != m_carry->aim.kind || aim.target != m_carry->aim.target || aim.side != m_carry->aim.side
        || aim.stand != m_carry->aim.stand || aim.rung != m_carry->aim.rung)
        qInfo() << "Kadunce" << Revision << "Board carry of" << (m_carry->asked ? m_carry->name : applicationIdentity(m_carry->window))
                << "names" << kindName(aim.kind) << (aim.rung ? *aim.rung + 1 : int(aim.side)) << "at" << logPlace(m_carry->now);
    // Held at the edge while view after view goes by, nothing lights up or
    // makes way in one that is about to go; it does in the last.
    const bool passes = carryPasses();
    if (passes) m_carry->light = {};
    else m_carry->light.named(m_carry->aim, aim, m_carry->now);
    m_carry->aim = aim;
    if (m_carry->light.stirs() && !m_frames.isActive()) m_frames.start();
    const bool parts = !m_carry->up && !guest && !passes && (aim.kind != Kind::Home || !aim.steps.isEmpty());
    aimRooms(m_carry->output, parts ? aim : DesktopStageController::BoardAim{}, m_carry->now);
    if (guest) (void)guestParts(m_carry->output, aim, m_carry->now);
    if (m_carry->up) carryParts();
    rungsRest();
    markCard(m_carry->output, as, passes ? DesktopStageController::BoardAim{} : aim, m_carry->need);
    noteHeld();
    repaint(Repaint::Tick);
}

void BoardStage::carryUp()
{
    // Carried on, not only picked up, a card lifted in Spread leaves the row.
    // Anywhere over the row that stands as it is. Pulled down past the row's
    // foot it takes the row out, which stays so while the hand picks a place
    // in it; pushed up past the top of the small row it brings it back.
    auto *stage = m_effect->m_desktopStage;
    const KWin::LogicalOutput *output = KWin::effects->findScreen(m_carry->output);
    if (!stage || !output) return;
    const QRectF area(output->geometry());
    if (m_carry->up && !stage->boardInHand(m_carry->output)) {
        // Spread closed under it: from here it is carried over the Board.
        m_carry->up = false;
        m_carry->drawn = 1.0;
        m_makesWay->stop();
    }
    if (!m_carry->up) {
        if (QLineF(m_carry->contact, m_carry->now).length() < CarryMoveDistance
            || !stage->boardTakeUp(m_carry->output, m_carry->window, m_carry->contact)) return;
        carryRises();
    }
    if (m_carry->strip <= 0.0) m_carry->strip = handStripFrom(0.0, m_carry->contact.x(), area.left(), area.width());
    if (!area.contains(m_carry->now)) return;
    m_carry->strip = handStripFrom(m_carry->strip, m_carry->now.x(), area.left(), area.width());
    const bool out = handTakesOut(m_carry->out, m_carry->now.y(), stage->boardFoot(m_carry->output), stage->boardSmallTop(m_carry->output), area.bottom());
    if (out != m_carry->out) {
        m_carry->outFrom = m_carry->outNow();
        m_carry->out = out;
        m_carry->outSince.start();
        qInfo() << "Kadunce" << Revision << "Board carry takes the row in Spread" << (out ? "out" : "back in");
    }
    // Standing still, the row is told where the hand is all the same: carried
    // well aside, a card names sides, also of the one it shared a book with.
    if (!m_carry->outSince.isValid()) m_carry->drawn = stage->boardPull(m_carry->output, m_carry->outNow(), m_carry->now);
    if (!m_frames.isActive()) m_frames.start();
}

void BoardStage::carryRises()
{
    m_carry->up = true;
    m_carry->edge.stop();
    m_carry->edgeDirection = 0;
    homeStands(false);
}

void BoardStage::carryParts()
{
    // Nothing opens in a view that is about to go.
    (void)partsAt(m_carry->output, carryPasses() ? DesktopStageController::BoardAim{} : m_carry->aim, m_carry->now);
}

bool BoardStage::partsAt(const QString &output, const DesktopStageController::BoardAim &aim, QPointF at)
{
    if (!aim.after && m_makesWay->row) m_makesWay->stop();
    const bool made = aim.after && m_makesWay->rests(output, aim, at, true);
    return m_effect->m_desktopStage->boardPartFor(output, made ? aim : DesktopStageController::BoardAim{}, at);
}

void BoardStage::homeStands(bool travel)
{
    if (!m_carry || !m_carry->up || !m_effect->m_desktopStage) return;
    const QRectF to = m_effect->m_desktopStage->boardHomePlace(m_carry->output);
    if (to == m_carry->homeTo) return;
    m_carry->homeFrom = travel && !to.isEmpty() && !m_carry->homeTo.isEmpty() ? homeNow() : to;
    m_carry->homeTo = to;
    m_carry->homeMoves.start();
}

QRectF BoardStage::homeNow() const
{
    const QRectF &from = m_carry->homeFrom, &to = m_carry->homeTo;
    const int duration = travelDuration();
    if (duration <= 0 || !m_carry->homeMoves.isValid() || m_carry->homeMoves.elapsed() >= duration) return to;
    const double t = QEasingCurve(QEasingCurve::OutCubic).valueForProgress(double(m_carry->homeMoves.elapsed()) / duration);
    return QRectF(from.topLeft() + (to.topLeft() - from.topLeft()) * t, from.size() + (to.size() - from.size()) * t);
}

double BoardStage::carryNear() const
{
    // How near the hand is to a side of the display it is over, 0 to 1.
    constexpr double Begins = 0.1;
    if (!m_carry || m_carry->asked || !m_carry->window || QLineF(m_carry->contact, m_carry->now).length() < CarryMoveDistance) return 0.0;
    const KWin::LogicalOutput *output = KWin::effects->screenAt(m_carry->now.toPoint());
    const QRectF area = output ? QRectF(output->geometry()) : QRectF();
    if (area.isEmpty()) return 0.0;
    const double off = std::min(m_carry->now.x() - area.left(), area.right() - m_carry->now.x());
    return std::clamp(1.0 - (off - EdgeReach) / (Begins * area.width()), 0.0, 1.0);
}

double BoardStage::carryOver() const
{
    return m_carry && !m_carry->asked && m_carry->window && m_marks.on != Board::NoWindow && m_marks.output == m_carry->output ? 1.0 : 0.0;
}

bool BoardStage::carryTucks() const
{
    return m_carry && (std::abs(carryNear() - m_carry->tuck) > 0.002 || std::abs(carryOver() - m_carry->over) > 0.002);
}

bool BoardStage::carryTuck()
{
    if (!carryTucks()) {
        if (m_carry) m_carry->tucks.invalidate();
        return false;
    }
    constexpr double Within = 60.0; // ms
    const double passed = m_carry->tucks.isValid() ? double(m_carry->tucks.elapsed()) : 0.0;
    m_carry->tucks.start();
    const double way = 1.0 - std::exp(-passed / Within);
    m_carry->tuck += (carryNear() - m_carry->tuck) * way;
    m_carry->over += (carryOver() - m_carry->over) * way;
    return true;
}

QRectF BoardStage::tucked(const QRectF &box) const
{
    // At a side it is held small enough to see what it is carried past, and
    // stays on the display, but for a side another display goes on from.
    constexpr double Lifted = 0.5, Whole = 0.34, Side = 14.0, Top = 34.0, Foot = 10.0;
    const double t = m_carry->tuck;
    if (t <= 0.0) return box;
    const double scale = 1.0 - (1.0 - (m_carry->up ? Lifted : Whole)) * t;
    QRectF small(m_carry->now + (box.topLeft() - m_carry->now) * scale, box.size() * scale);
    const KWin::LogicalOutput *output = KWin::effects->screenAt(m_carry->now.toPoint());
    if (!output) return small;
    const QRectF area(output->geometry());
    const auto open = [&](double x) {
        const auto screens = KWin::effects->screens();
        return std::none_of(screens.cbegin(), screens.cend(), [&](const KWin::LogicalOutput *other) {
            return other != output && QRectF(other->geometry()).contains(QPointF(x, m_carry->now.y()));
        });
    };
    double x = small.x(), y = small.y();
    if (open(area.right() + 2.0)) x = std::min(x, area.right() - Side - small.width());
    if (open(area.left() - 2.0)) x = std::max(x, area.left() + Side);
    y = std::max(area.top() + Top, std::min(y, area.bottom() - Foot - small.height()));
    return small.translated((QPointF(x, y) - small.topLeft()) * t);
}

int BoardStage::carryAgainMs() const
{
    // The view rests at each stop on the way, so it can be let go there, and
    // less long once it is clear that it goes far.
    constexpr int Soon = 3;
    return travelDuration() + int(edgeRestMs() * (m_carry->turns > Soon ? 0.4 : 0.88));
}

bool BoardStage::turnsRow() const
{
    return m_carry && m_carry->up && !m_carry->asked && carryTurns() != 0;
}

double BoardStage::carryWide() const
{
    return m_carry && m_carry->knob ? m_carry->knob->width : 0.0;
}

bool BoardStage::carrySizes(double turned)
{
    if (!m_carry || m_carry->asked || m_carry->fromSpread || m_carry->up || !m_carry->window || !m_effect->m_desktopStage) return false;
    // Over another display it is sized for the place that one offers.
    const bool visits = m_visitor && m_visitor->window == m_carry->window && !m_visitor->since.isValid();
    const auto *under = KWin::effects->screenAt(m_carry->now.toPoint());
    if (!visits && under && under->name() != m_carry->output) return false;
    const auto has = visits ? m_effect->m_desktopStage->boardGuestWidth(m_visitor->output, m_carry->window, m_visitor->aim)
                            : m_effect->m_desktopStage->boardWidthOf(m_carry->output, m_carry->window);
    if (!has) return false;
    // A fine wheel sends a notch in parts. Away from the person widens.
    m_carry->notches -= turned;
    const int notches = int(m_carry->notches);
    if (notches == 0) return true;
    m_carry->notches -= notches;
    if (!m_carry->knob) m_carry->knob = WheelWidthKnob{has->share};
    constexpr double Stops[] = {3.0 / 4.0, 2.0 / 3.0, 1.0 / 2.0, 1.0 / 3.0, 1.0 / 4.0};
    const bool crank = m_carry->cranked.isValid() && m_carry->cranked.elapsed() < WheelWidthCrankMs;
    m_carry->cranked.start();
    m_carry->knob->turn(notches, crank, std::max(WheelWidthLeast, has->least), has->most, Stops);
    // The card keeps its size in the hand. What it would have is lit under it,
    // at once: turning the wheel asks for it, as resting there does.
    carryAim();
    if (!visits) m_carry->light.asked = true;
    else if (m_visitorLight) m_visitorLight->asked = true;
    KWin::effects->addRepaintFull();
    return true;
}

double BoardStage::Room::given() const
{
    const double to = wanted ? 1.0 : 0.0;
    const int duration = travelDuration() / 2;
    if (duration <= 0 || !since.isValid() || since.elapsed() >= duration) return to;
    return from + (to - from) * QEasingCurve(QEasingCurve::OutCubic).valueForProgress(double(since.elapsed()) / duration);
}

bool BoardStage::Room::resizes() const
{
    return resteps.isValid() && resteps.elapsed() <= travelDuration() / 2 + 50;
}

QRectF BoardStage::Room::step(const KWin::EffectWindow *window) const
{
    const QRectF to = steps.value(window);
    const int duration = travelDuration() / 2;
    if (duration <= 0 || !resteps.isValid() || resteps.elapsed() >= duration) return to;
    const QRectF from = were.value(window, to);
    const double t = QEasingCurve(QEasingCurve::OutCubic).valueForProgress(double(resteps.elapsed()) / duration);
    return QRectF(from.topLeft() + t * (to.topLeft() - from.topLeft()), from.size() + t * (to.size() - from.size()));
}

bool BoardStage::guestParts(const QString &output, const DesktopStageController::BoardAim &aim, QPointF at)
{
    if (!m_guestGone.isSingleShot()) {
        // As long as one let go may take to come.
        m_guestGone.setSingleShot(true);
        m_guestGone.setInterval(LandsWithinMs);
        connect(&m_guestGone, &QTimer::timeout, this, [this] {
            const bool held = m_carry || (m_visitor && !m_visitor->since.isValid() && m_visitor->window
                                          && m_visitor->window == m_effect->m_carriedWindow);
            if (held) m_guestGone.start();
            else seeOffGuest();
        });
    }
    if (m_guestAt != output) seeOffGuest();
    m_guestAt = output;
    m_guestAim = aim;
    m_guestGone.start();
    return partsAt(output, aim, at);
}

void BoardStage::seeOffGuest()
{
    m_guestGone.stop();
    m_guestAim = {};
    const QString was = std::exchange(m_guestAt, QString());
    if (!was.isEmpty() && m_makesWay->output == was) m_makesWay->stop();
    if (!was.isEmpty() && m_effect->m_desktopStage) m_effect->m_desktopStage->boardSeeOff(was);
}

void BoardStage::aimRooms(const QString &output, const DesktopStageController::BoardAim &aim, QPointF at)
{
    const bool none = aim.kind == DesktopStageController::BoardAim::Kind::None;
    if (none && !m_makesWay->row) m_makesWay->stop();
    makeRooms(output, !none && m_makesWay->rests(output, aim, at, false) ? aim : DesktopStageController::BoardAim{});
}

void BoardStage::makeRooms(const QString &output, const DesktopStageController::BoardAim &aim)
{
    const bool edge = aim.kind == DesktopStageController::BoardAim::Kind::Edge && !aim.lands.isEmpty();
    KWin::EffectWindow *card = (edge || aim.kind == DesktopStageController::BoardAim::Kind::Beside
                                || aim.kind == DesktopStageController::BoardAim::Kind::Home) && m_effect->m_desktopStage
        ? m_effect->m_desktopStage->boardWindow(output, aim.target) : nullptr;
    const auto turn = [](Room &room, bool wanted) {
        if (room.wanted == wanted) return;
        room.from = room.given();
        room.wanted = wanted;
        room.since.start();
    };
    QHash<const KWin::EffectWindow *, QRectF> steps;
    for (const auto &step : aim.steps)
        if (step.window) steps.insert(step.window, QRectF(step.to.topLeft() - step.card.topLeft(), step.to.size() - step.card.size()));
    bool known = !card;
    for (Room &room : m_rooms) {
        const bool here = card && room.card == card && room.side == aim.side && room.steps.isEmpty() == steps.isEmpty();
        if (here && room.steps != steps) {
            QHash<const KWin::EffectWindow *, QRectF> were;
            for (auto step = steps.cbegin(); step != steps.cend(); ++step) were.insert(step.key(), room.step(step.key()));
            room.were = were;
            room.steps = steps;
            room.resteps.start();
        }
        turn(room, here);
        known = known || here;
    }
    if (!known) {
        Room room{card, aim.side, true, 0.0, {}, steps, {}, {}};
        room.since.start();
        m_rooms.append(room);
    }
    if (!m_rooms.isEmpty()) m_frames.start();
}

std::optional<BoardStage::InRoom> BoardStage::inRoom(const KWin::EffectWindow *window, const QRectF &box) const
{
    InRoom left{{}, box};
    bool gives = false;
    for (const Room &room : m_rooms) {
        const bool steps = room.steps.contains(window);
        const double given = steps || (room.steps.isEmpty() && room.card == window) ? room.given() : 0.0;
        if (given <= 0.0) continue;
        gives = true;
        if (steps) {
            // One that would be narrower or lower shows that part of itself.
            const QRectF by = room.step(window);
            left.shift += given * by.topLeft();
            left.seen.translate(given * by.topLeft());
            left.seen.setSize(left.seen.size() + given * QSizeF(std::min(0.0, by.width()), std::min(0.0, by.height())));
            continue;
        }
        const double wide = given * (box.width() / 2.0 + RoomSeam);
        const double high = given * (box.height() / 2.0 + RoomSeam);
        switch (room.side) {
        case Board::Side::Left: left.shift.rx() += wide; left.seen.setLeft(left.seen.left() + wide); break;
        case Board::Side::Right: left.seen.setRight(left.seen.right() - wide); break;
        case Board::Side::Above: left.shift.ry() += high; left.seen.setTop(left.seen.top() + high); break;
        case Board::Side::Below: left.seen.setBottom(left.seen.bottom() - high); break;
        }
    }
    if (!gives || left.seen.width() < 1.0 || left.seen.height() < 1.0) return std::nullopt;
    return left;
}

QRectF BoardStage::carriedBox() const
{
    // Leaning into the Stack it would join, it shrinks about the hand; so it
    // does with a row it pulls further out.
    QRectF box = m_carry->lifted.translated(m_carry->now - m_carry->contact);
    if (m_carry->up) box = QRectF(m_carry->now + (box.topLeft() - m_carry->now) * m_carry->drawn, box.size() * m_carry->drawn);
    // Over another it is smaller, as it hides what is under it.
    constexpr double Over = 0.6;
    const double over = 1.0 - (1.0 - Over) * m_carry->over * (1.0 - m_carry->tuck);
    box = QRectF(m_carry->now + (box.topLeft() - m_carry->now) * over, box.size() * over);
    box = tucked(box);
    // Among a Stack's title bars the place that opens says so.
    if (m_carry->aim.kind != DesktopStageController::BoardAim::Kind::Stack || m_carry->aim.rung) return box;
    constexpr double Shrunk = 0.8;
    constexpr double LeansWithinMs = 150.0;
    // With no place to trade it joins as soon as that place is lit.
    const double leans = m_carry->apart() ? double(m_carry->light.since.elapsed() - placeRestMs()) : double(m_carry->rested.elapsed() - stackRestMs());
    const double t = std::clamp(leans / LeansWithinMs, 0.0, 1.0);
    const double scale = 1.0 - (1.0 - Shrunk) * QEasingCurve(QEasingCurve::OutQuad).valueForProgress(t);
    return QRectF(m_carry->now + (box.topLeft() - m_carry->now) * scale, box.size() * scale);
}

bool BoardStage::carryStirs() const
{
    if (m_carry && m_carry->light.stirs()) return true;
    if (m_visitor && m_visitorLight && !m_visitor->since.isValid() && m_visitorLight->stirs()) return true;
    return m_carry && m_carry->restsOn != Board::NoWindow && m_carry->rested.elapsed() < stackRestMs() + 200;
}

void BoardStage::carryPage()
{
    if (!m_carry || !m_effect->m_desktopStage) return;
    if (m_carry->up && m_carry->side) {
        m_carry->slides.start();
        m_carry->slid.start();
        m_frames.start();
        qInfo() << "Kadunce" << Revision << "Board carry is held at the" << (m_carry->side > 0 ? "right" : "left")
                << "side, so the row in Spread slides";
        return;
    }
    if (!m_carry->edgeDirection) return;
    if (m_carry->up) {
        // Rested on the last title bar in sight, those behind it come up.
        if (m_effect->m_desktopStage->boardRungsOn(m_carry->output, m_carry->edgeDirection)) carryAim();
        return;
    }
    qInfo() << "Kadunce" << Revision << "Board carry rests at the" << (m_carry->edgeDirection > 0 ? "right" : "left")
            << "edge, so the view pages";
    // Those that had made way go with the view, from where they are seen.
    m_carry->pages = true;
    if (carryPasses()) settleRooms(true, m_carry->output);
    (void)m_effect->m_desktopStage->boardPage(m_carry->now, m_carry->edgeDirection, false);
    carryAim();
    ++m_carry->turns;
    m_carry->edge.start(carryAgainMs());
}

bool BoardStage::visit(KWin::EffectWindow *window, KWin::LogicalOutput *output, QPointF at)
{
    if (!window || !isOn(output) || !m_effect->m_desktopStage
        || (everywhere() ? m_effect->m_desktopStage->boardHolding(window) == output->name() : holds(window))) {
        m_visitor.reset();
        aimRooms(QString(), {});
        seeOffGuest();
        return false;
    }
    const bool here = m_visitor && m_visitor->window == window && m_visitor->output == output->name()
        && !m_visitor->since.isValid();
    Visitor next{window, output->name(), {}, {}, here ? m_visitor->came : at};
    // A width is for the display it was asked on.
    if (!here && m_carry && m_carry->window == window) m_carry->forgetWidth();
    const bool guest = m_effect->m_desktopStage->boardCanHold(next.output, window)
        && m_effect->m_desktopStage->boardHost(next.output);
    // Let go on a display it is too big for, it goes back where it was.
    if (m_effect->m_carryRuntime && !m_effect->m_desktopStage->boardCanHold(next.output, window))
        m_effect->m_carryRuntime->handoff.withdrawDrop();
    next.aim = m_effect->m_desktopStage->boardAim(next.output, window, at,
        m_visitor && m_visitor->window == window ? m_visitor->aim : DesktopStageController::BoardAim{});
    // From another display there is nothing to trade places with: over a
    // card's middle it joins that card's Stack.
    if (next.aim.kind == DesktopStageController::BoardAim::Kind::Swap) {
        if (m_effect->m_desktopStage->boardStacksOn(next.output, window, next.aim.target))
            next.aim.kind = DesktopStageController::BoardAim::Kind::Stack;
        else if (DesktopStageController::boardWholeViews()) next.aim = {};
    }
    // Come home, the place it left is offered first, until it is carried on.
    constexpr double ComesHomeWithin = 0.25;
    if (QLineF(next.came, at).length() < ComesHomeWithin * output->geometry().width())
        if (auto home = m_effect->m_desktopStage->boardAimHome(next.output, window); home.kind != DesktopStageController::BoardAim::Kind::None)
            next.aim = home;
    if (!m_visitor || next.aim.kind != m_visitor->aim.kind || next.aim.target != m_visitor->aim.target || next.aim.side != m_visitor->aim.side)
        qInfo() << "Kadunce" << Revision << "Board on" << next.output << "names" << kindName(next.aim.kind) << int(next.aim.side)
                << "for" << applicationIdentity(window) << "carried there, at" << logPlace(at);
    if (!here) m_marks = {};
    if (!m_visitorLight || !here) m_visitorLight = std::make_unique<NamedLight>();
    m_visitorLight->named(m_visitor ? m_visitor->aim : DesktopStageController::BoardAim{}, next.aim, at);
    if (m_visitorLight->stirs() && !m_frames.isActive()) m_frames.start();
    m_visitor = next;
    aimRooms(next.output, guest ? DesktopStageController::BoardAim{} : next.aim, at);
    if (guest) (void)guestParts(next.output, next.aim, at);
    markCard(next.output, window, next.aim, {});
    return true;
}

void BoardStage::visitorLetGo(const KWin::EffectWindow *window)
{
    if (!m_visitor || m_visitor->window != window) return;
    m_visitor->since.start();
    // Let go before the cards had made way, it lands without them.
    m_makesWay->stop();
}

std::optional<DesktopStageController::BoardAim> BoardStage::takeLanding(const KWin::EffectWindow *window)
{
    // An application just started for a place lands in it as it opens there.
    if (m_placed && !m_placed->landed && !m_placed->what.running && window && window->screen()
        && window->screen()->name() == m_placed->output && m_placed->what.application
        && (m_roomHeld || m_placed->since.elapsed() <= Effect::PlacementLaunchTimeoutMs)
        && m_placed->what.application->matches(applicationIdentity(window))) {
        m_placed->landed = true;
        closeHeldRoom(true);
        qInfo() << "Kadunce" << Revision << "Board on" << m_placed->output << "opens" << applicationIdentity(window)
                << "where it was let go:" << kindName(m_placed->aim.kind) << int(m_placed->aim.side);
        return m_placed->aim;
    }
    // Another arriving there first needs the view as it is.
    if (m_roomHeld && m_placed && window && window->screen() && window->screen()->name() == m_placed->output) closeHeldRoom(false);
    // Opened from a card it is to stand in front of.
    if (const auto from = takeOpenedFrom(window, true)) {
        DesktopStageController::BoardAim aim;
        aim.kind = DesktopStageController::BoardAim::Kind::Stack;
        aim.target = m_effect->m_desktopStage->boardPlaceOf(from->card);
        return aim;
    }
    if (!m_visitor || m_visitor->window != window) return std::nullopt;
    if (m_visitor->since.isValid() && m_visitor->since.elapsed() > LandsWithinMs) {
        qInfo() << "Kadunce" << Revision << "Board on" << m_visitor->output << "takes" << applicationIdentity(window)
                << "too late for the place it was let go on:" << m_visitor->since.elapsed() << "ms";
        m_visitor.reset();
        return std::nullopt;
    }
    const auto aim = m_visitor->aim;
    m_visitor.reset();
    // With no place named, or the one it left, it goes where it stood, and the
    // first on a display as any arrival there does.
    using Kind = DesktopStageController::BoardAim::Kind;
    if (aim.kind == Kind::None || ((aim.kind == Kind::Home || aim.kind == Kind::First) && aim.wide <= 0.0)) return std::nullopt;
    m_landed = window;
    return aim;
}

bool BoardStage::settlePulledOut(KWin::EffectWindow *window, KWin::EffectWindow *source)
{
    if (!m_effect->m_desktopStage || !holds(window) || !holds(source)) {
        qInfo() << "Kadunce" << Revision << "Board does not hold both" << applicationIdentity(window) << "and the window it was pulled out of";
        return false;
    }
    if (std::exchange(m_landed, nullptr) == window) return true;
    const bool set = m_effect->m_desktopStage->boardSetBeside(window, source, Board::Side::Right);
    qInfo() << "Kadunce" << Revision << "Board" << (set ? "sets" : "could not set") << applicationIdentity(window)
            << "beside the window it was pulled out of";
    return set;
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
    if (window->screen() != there) noteSent(window, there);
    window->window()->sendToOutput(there);
}

void BoardStage::noteSent(KWin::EffectWindow *window, KWin::LogicalOutput *there)
{
    const auto held = m_drawn.find(window);
    if (held == m_drawn.end()) return;
    QElapsedTimer since;
    since.start();
    held->sent = since;
    held->sentTo = there;
    held->stayed = false;
    // One that never answers is the Board's to place again.
    QTimer::singleShot(AnswersWithinMs + 1, this, [this, sent = QPointer<KWin::EffectWindow>(window)] {
        const auto still = sent ? m_drawn.find(sent.data()) : m_drawn.end();
        if (still == m_drawn.end() || !still->sent || still->sent->elapsed() <= AnswersWithinMs) return;
        still->sent.reset();
        still->stayed = true;
        if (m_effect->m_desktopStage) m_effect->m_desktopStage->boardSettle(QString(still->output));
    });
}

bool BoardStage::displaysJustChanged() const
{
    const auto &changed = m_effect->m_displaysChanged;
    return changed.isValid() && changed.elapsed() <= AnswersWithinMs;
}

bool BoardStage::leaving(KWin::EffectWindow *window)
{
    const auto found = m_drawn.find(window);
    if (found == m_drawn.end() || !window->window()) return false;
    // KWin's own key and menu tell nobody: it stands here still, and is asked
    // for a place on another display.
    const auto *here = window->screen();
    auto *there = window->window()->moveResizeOutput();
    const auto within = [](const KWin::LogicalOutput *output, const KWin::RectF &frame) {
        return QRectF(output->geometry()).contains(QRectF(frame).center());
    };
    const bool away = here && there && there != here && here->name() == found->output
        && within(here, window->window()->frameGeometry()) && within(there, window->window()->moveResizeGeometry());
    // Asked there as a display came or went, it is the Board's to place again,
    // however long it takes to answer.
    if (!away) found->stayed = false;
    else if (!found->sent && displaysJustChanged()) found->stayed = true;
    else if (!found->sent && !found->stayed) noteSent(window, there);
    // There already, it is still on its way until the display it left lets go.
    return found->sent && found->sentTo && found->output != found->sentTo->name()
        && found->sent->elapsed() <= AnswersWithinMs;
}

void BoardStage::settleRooms(bool commit, const QString &going)
{
    // Each card that made room travels from where it stood, or from what was
    // left of it. On a display whose view goes, none closes up on its own.
    if (commit) {
        const auto settles = [&](const Room &room) {
            const auto card = m_drawn.constFind(room.card.data());
            return room.wanted || (!going.isEmpty() && card != m_drawn.cend() && card->output == going);
        };
        for (Drawn &drawn : m_drawn) {
            const bool gave = std::any_of(m_rooms.cbegin(), m_rooms.cend(), [&](const Room &room) {
                return settles(room) && (room.card == drawn.window || room.steps.contains(drawn.window));
            });
            const auto left = gave ? inRoom(drawn.window, drawnNow(drawn)) : std::nullopt;
            if (!left) continue;
            drawn.to = left->seen;
            drawn.clock.invalidate();
            drawn.cropped = drawn.tier == Board::Tier::Live && !drawn.spread;
        }
        m_rooms.removeIf(settles);
    }
    aimRooms(QString(), {});
}

void BoardStage::carryEnd(bool commit)
{
    if (!m_carry) return;
    if (m_carry->asked) return endAsked(false);
    if (ladderLetGo(commit)) return;
    const auto held = carriedBox();
    if (commit) carryAim();
    else {
        m_visitor.reset();
        seeOffGuest();
    }
    settleRooms(commit);
    std::unique_ptr<BoardCarry> carry = std::move(m_carry);
    noteHeld();
    m_input->carryOver();
    carry->edge.stop();
    carry->rest.stop();
    m_makesWay->stop();
    using Kind = DesktopStageController::BoardAim::Kind;
    const KWin::LogicalOutput *over = KWin::effects->screenAt(carry->now.toPoint());
    const bool away = commit && over && over->name() != carry->output && carry->window && m_effect->m_desktopStage;
    const bool goes = away && m_effect->m_desktopStage->boardCanHold(over->name(), carry->window);
    // One taken out of its Stack goes back there, unless it lands elsewhere.
    const bool back = carry->taken && m_effect->m_desktopStage
        && (away ? !goes : !commit || carry->aim.kind == Kind::None || carry->aim.kind == Kind::Home);
    if (back) m_effect->m_desktopStage->boardReturnCard(carry->output);
    const auto settled = qScopeGuard([this, taken = carry->taken, name = carry->output] {
        if (taken && m_effect->m_desktopStage) m_effect->m_desktopStage->boardKeepCard(name);
    });
    const bool wasUp = carry->up && m_effect->m_desktopStage && m_effect->m_desktopStage->boardInHand(carry->output);
    if (wasUp) {
        // Let go before the row had parted, or while it slid, it lands there
        // all the same.
        const bool lands = !back && commit && carry->aim.kind != Kind::None && carry->aim.kind != Kind::Home;
        using LetGo = DesktopStageController::LetGo;
        const bool home = !back && !away && commit && carry->aim.kind == Kind::Home;
        if (lands || home) (void)m_effect->m_desktopStage->boardPartFor(carry->output, carry->aim);
        m_effect->m_desktopStage->boardLetGo(carry->output, goes ? LetGo::Leaves : lands ? LetGo::Lands : home ? LetGo::Home : LetGo::Returns, carry->now);
    }
    // Where it goes from here is the person's word, for a pulled-out tab too.
    m_landed = carry->window;
    if (carry->window && !carry->window->isDeleted() && m_effect->m_desktopStage) {
        // It glides from the hand to where it goes.
        if (auto drawn = m_drawn.find(carry->window.data()); drawn != m_drawn.end()) {
            drawn->to = held;
            drawn->clock.invalidate();
            const QSizeF differs = held.size() - QRectF(carry->window->frameGeometry()).size();
            drawn->ownScale = !drawn->spread && std::abs(differs.width()) < 1.5 && std::abs(differs.height()) < 1.5;
        }
        // Let go over another display, it goes there as a window sent there does.
        KWin::LogicalOutput *there = KWin::effects->screenAt(carry->now.toPoint());
        const bool leaves = commit && there && there->name() != carry->output;
        if (leaves && !m_effect->m_desktopStage->boardCanHold(there->name(), carry->window)) {
            m_visitor.reset();
            seeOffGuest();
            m_effect->m_desktopStage->boardPutBack(carry->output, carry->window, carry->offset, false);
            qInfo() << "Kadunce" << Revision << "Board puts" << applicationIdentity(carry->window) << "back where it was:"
                    << there->name() << "is too small for it";
            m_effect->showGestureNote(there, carry->now, GestureRefusal::NoRoom);
            repaint(Repaint::Tick);
            return;
        }
        if (leaves) {
            m_effect->m_desktopStage->boardKeepCard(carry->output);
            if (carry->apart()) m_effect->m_desktopStage->boardLeaves({carry->window.data()});
            qInfo() << "Kadunce" << Revision << "Board carry takes" << applicationIdentity(carry->window) << "to" << there->name();
            // The person goes with it, so Spread closes where it was opened
            // from: always, whichever window was in use. Queued ahead of the
            // window's own activation there, which reads as one called.
            QTimer::singleShot(0, this, [this, name = carry->output] {
                if (m_effect->m_desktopStage) (void)m_effect->m_desktopStage->boardCloseSpread(name);
            });
            visitorLetGo(carry->window);
            sendAway(carry->window, there);
            repaint(Repaint::Tick);
            return;
        }
        const auto &aim = carry->aim;
        if (commit && aim.kind == DesktopStageController::BoardAim::Kind::Desktop) {
            (void)giveToDesktop(carry->window, carry->now);
            repaint(Repaint::Tick);
            return;
        }
        const bool sized = carry->knob && aim.kind == DesktopStageController::BoardAim::Kind::Home;
        if (commit && !sized && aim.kind != DesktopStageController::BoardAim::Kind::None) {
            if (!m_effect->m_desktopStage->boardDrop(carry->output, carry->window, aim)) {
                if (carry->taken) m_effect->m_desktopStage->boardReturnCard(carry->output);
                m_effect->m_desktopStage->boardPutBack(carry->output, carry->window, carry->offset, !commit);
                qInfo() << "Kadunce" << Revision << "Board carry of" << applicationIdentity(carry->window)
                        << "changed nothing";
                if (aim.kind != Kind::Home) m_effect->showGestureNote(there, carry->now, GestureRefusal::Unplaced);
            }
            // With the Stack it joined.
            placedByHand(carry->window);
        } else {
            if (commit) m_effect->m_desktopStage->boardUnfill(carry->output, carry->window);
            if (commit && carry->knob && !carry->taken) (void)m_effect->m_desktopStage->boardWiden(carry->output, carry->window, carry->knob->width);
            m_effect->m_desktopStage->boardPutBack(carry->output, carry->window, carry->offset, !commit);
            if (!commit && carry->filled && !m_effect->m_desktopStage->boardFills(carry->window))
                m_effect->m_desktopStage->boardFill(carry->window);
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
    // The place it left stays open, with its app's icon there.
    if (m_carry && m_carry->up && m_carry->window && screen->name() == m_carry->output) {
        const QRectF home = homeNow();
        const QRectF seen = home.intersected(QRectF(screen->geometry()));
        QList<QRectF> parts;
        for (const auto &dirty : deviceRegion.rects()) {
            const QRectF part = QRectF(viewport.mapFromDeviceCoordinates(KWin::RectF(dirty))).intersected(home);
            if (!part.isEmpty()) parts.append(part);
        }
        if (!seen.isEmpty()) {
            m_effect->fillDestinationParts(renderTarget, viewport, parts, home, 0.05f, 0.5f, QVector3D(1.f, 1.f, 1.f));
            constexpr double Icon = 96.0;
            drawIcon(renderTarget, viewport, m_carry->window, QRectF(home.center() - QPointF(Icon, Icon) / 2.0, QSizeF(Icon, Icon)));
        }
    }
    // Over a row that parts, the gap itself says where it goes.
    const bool hosts = m_effect->m_desktopStage->boardHosts(screen->name());
    const bool parts = hosts || (m_carry && m_carry->up && screen->name() == m_carry->output);
    const auto &named = hosts ? m_guestAim : m_carry ? m_carry->aim : DesktopStageController::BoardAim{};
    if (parts && named.after && !named.lands.isEmpty() && !m_effect->m_desktopStage->boardParted(screen->name())) return;
    // A window from another display gone from the hand asks for no room.
    if (!m_carry && !m_roomHeld && (!m_visitor || !m_visitor->window || m_visitor->window != m_effect->m_carriedWindow)
        && std::any_of(m_rooms.cbegin(), m_rooms.cend(), [](const Room &room) { return room.wanted; })) aimRooms(QString(), {});
    // Put back with Escape, it asks for none in Spread either.
    if (!m_carry && hosts && m_visitor && !m_visitor->since.isValid() && m_visitor->window != m_effect->m_carriedWindow)
        QTimer::singleShot(0, this, &BoardStage::seeOffGuest);
    if (ladderShown()) return;
    const bool own = m_carry && (m_carry->window || m_carry->asked) && screen->name() == m_carry->output;
    const bool visiting = m_visitor && m_visitor->window && m_visitor->window == (m_carry ? m_carry->window : m_effect->m_carriedWindow)
        && screen->name() == m_visitor->output && m_effect->m_desktopStage->boardCanHold(m_visitor->output, m_visitor->window);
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
    // Not yet for a place the hand only passes.
    const float lit = own ? m_carry->light.shows() : m_visitorLight ? m_visitorLight->shows() : 1.0F;
    if (lit <= 0.0F) return;
    const auto fill = [&](const QRectF &box, float surface, float ring) {
        if (box.width() > 0 && box.height() > 0)
            m_effect->fillDestinationParts(renderTarget, viewport, partsOf(box), box, surface * lit, ring * lit, ink);
    };
    // Each card faintly; the place the window would take strong, in the room
    // its neighbour makes for it.
    const auto &aim = own ? m_carry->aim : m_visitor->aim;
    using Kind = DesktopStageController::BoardAim::Kind;
    if (aim.rung) {
        // The place open among a Stack's title bars, once they have parted.
        if (m_effect->m_desktopStage->boardParted(screen->name())) fill(m_effect->m_desktopStage->boardOpenRung(screen->name()), 0.17f, 0.9f);
        return;
    }
    for (const QRectF &card : parts ? QList<QRectF>() : m_effect->m_desktopStage->boardCards(screen->name(), own ? carriedAs() : m_visitor->window.data()))
        if (aim.lands.isEmpty() && (aim.kind != Kind::Beside || card != aim.card)) fill(card, 0.03f, 0.35f);
    if (aim.kind == Kind::Swap || aim.kind == Kind::Stack) {
        // The mark in its middle fills as the hand is held there (BoardMarks.cpp),
        // and once it would take the window into its Stack all of it is lit.
        if (aim.kind == Kind::Stack) fill(aim.card, 0.17f, 0.9f);
        else fill(aim.card, 0.05f, 0.5f);
        return;
    }
    if (aim.kind == Kind::Alone && !parts) {
        fill(aim.named, 0.17f, 0.9f);
        return;
    }
    if (aim.kind == Kind::Edge && aim.lands.isEmpty()) {
        fill(aim.named, 0.85f, 0.f);
        return;
    }
    if (aim.kind == Kind::Whole || aim.kind == Kind::Desktop || aim.kind == Kind::Stand || aim.kind == Kind::First) {
        fill(aim.named, 0.17f, 0.9f);
        return;
    }
    if (aim.kind != Kind::Beside && aim.kind != Kind::Edge && aim.kind != Kind::Home && aim.kind != Kind::Alone) return;
    QRectF place = sideOf(aim);
    if (!aim.lands.isEmpty()) {
        place = aim.lands.intersected(QRectF(screen->geometry()));
        for (const auto &step : aim.steps)
            if (const auto room = step.window ? inRoom(step.window, step.card) : std::nullopt) fill(room->seen, 0.03f, 0.35f);
    }
    fill(place, 0.17f, 0.9f);
}
}
