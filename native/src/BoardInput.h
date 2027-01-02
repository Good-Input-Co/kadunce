/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "BoardSpreadInput.h"
#include "WheelSpin.h"

#include <input.h>
#include <input_event.h>
#include <pointer_input.h>

#include <QPointF>

#include <cmath>
#include <functional>

namespace Kadunce
{
// The Board's own pointer input, ahead of windows: Meta with the wheel over a
// Board display, or the wheel alone in the gap beside its cards, pages it. A
// plain or Ctrl wheel over a window stays the app's. Passive while no display
// has its Board on, but for Meta and Ctrl with the wheel, which goes between
// workspaces everywhere.
class BoardInput final : public KWin::InputEventFilter
{
public:
    // Whether `at` is on a display whose Board is on.
    std::function<bool(QPointF)> onBoard;
    // One screenful: +1 next, -1 previous. Returns whether it was taken.
    std::function<bool(QPointF, int)> page;
    // The same for a notch of a mouse wheel, also while the Board still goes.
    std::function<void(QPointF, int)> notch;
    // How many books the row there has.
    std::function<int(QPointF)> books;
    // Meta and Ctrl with the wheel, on any display with its Board on or off:
    // the workspace beside, 1 after and -1 before.
    std::function<void(int)> workspace;
    // Whether a view still slides: a turn made meanwhile counts for nothing.
    std::function<bool()> sliding;
    // The outer gutter beside the first or last window on screen: -1 left,
    // 1 right, 0 elsewhere. A click or tap there pages that way, and the
    // press is the Board's, so no window's border behind it takes it.
    std::function<int(QPointF)> gutterSide;
    // A finger drawn in from there: how far it has gone, and then the side it
    // began at, how far it went and its speed, in pixels per millisecond.
    std::function<bool()> follows;
    std::function<void(QPointF, double)> follow;
    std::function<void(int, double, double)> letTurn;
    // A window carried by its title bar onto the Board's map: the hand
    // moves, then lets go (true) or Escape puts it back (false).
    bool carrying = false;
    std::function<void(QPointF)> carryMove;
    std::function<void(bool)> carryEnd;
    // The hand's own travel, which goes on where the pointer stops, and a
    // wheel turned meanwhile, in notches toward the person; true takes it.
    std::function<void(QPointF)> carryTravel;
    std::function<bool(double)> carryWheel;
    // Whether a press there only closes the room a card keeps open.
    std::function<bool(QPointF)> closesRoom;
    // Whether a press there takes an edge of a window alone in its view.
    std::function<bool(QPointF)> edge;
    // Leaves a line held between places where it was; whether one was held.
    std::function<bool()> dropLine;
    // The press was Spread's, so its lift is too.
    bool ownPress = false;
    // A Board display's Spread answers first.
    BoardSpreadInput spread;

    BoardInput()
        : InputEventFilter(KWin::InputFilterOrder::ScreenEdge)
        , m_metaTurns(this)
    {
        KWin::input()->installInputEventFilter(this);
        KWin::input()->installInputEventFilter(&m_metaTurns);
    }
    ~BoardInput() override
    {
        if (!KWin::input()) return;
        KWin::input()->uninstallInputEventFilter(&m_metaTurns);
        KWin::input()->uninstallInputEventFilter(this);
    }

    // A turn with Meta held is taken behind KWin's shortcuts: they have to see
    // it, or letting go of Meta after it counts as Meta tapped by itself.
    bool pointerAxis(KWin::PointerAxisEvent *event) override
    {
        return !(event->modifiers & Qt::MetaModifier) && turn(event);
    }
    // KWin's shortcuts come first, so a wheel the person gave these two keys
    // in KDE's Zoom still zooms and never arrives here.
    bool flick(KWin::PointerAxisEvent *event)
    {
        const Qt::KeyboardModifiers held = event->modifiers & (Qt::MetaModifier | Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier);
        if (carrying || !workspace || held != (Qt::MetaModifier | Qt::ControlModifier)) return false;
        const int direction = m_flick.moves(event->deltaV120 != 0 ? event->deltaV120 / 120.0 : event->delta / 15.0,
            event->orientation == Qt::Horizontal, event->source == KWin::PointerAxisSource::Finger, event->timestamp);
        if (direction != 0) workspace(direction);
        return true;
    }
    bool turn(KWin::PointerAxisEvent *event)
    {
        if (carrying && carryWheel && event->orientation == Qt::Vertical
            && carryWheel(event->deltaV120 != 0 ? event->deltaV120 / 120.0 : event->delta / 15.0)) return true;
        if (!carrying && spread.axis(event)) return true;
        const Qt::KeyboardModifiers held = event->modifiers & (Qt::MetaModifier | Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier);
        // Beside the cards nothing else can want it, so no key is needed.
        const bool beside = !held && !carrying && gutterSide && onBoard && onBoard(event->position) && gutterSide(event->position) != 0;
        if (held != Qt::MetaModifier && !beside) {
            m_turned = {};
            m_swiped = false;
            return false;
        }
        if (!onBoard || !onBoard(event->position)) return false;
        // A notch is 120; a touchpad's fine steps add up to one. A swipe is
        // never quite straight, so each way adds up by itself and the first
        // to reach a step starts both again: one step never pages twice.
        // Two fingers on a touchpad turn one page, however far they go, until
        // they lift: a step of nothing and then a pause, since one way can
        // stand still for a moment while the other moves on.
        if (event->source == KWin::PointerAxisSource::Finger) {
            const auto since = event->timestamp - m_swipedAt;
            if ((m_swipeStill && since > std::chrono::milliseconds(40)) || since > std::chrono::seconds(1) || since.count() < 0) {
                m_swiped = false;
                m_turned = {};
            }
            m_swipedAt = event->timestamp;
            m_swipeStill = event->delta == 0.0;
            if (m_swiped || m_swipeStill || (sliding && sliding())) return true;
        }
        double &turned = event->orientation == Qt::Horizontal ? m_turned.rx() : m_turned.ry();
        turned += event->deltaV120 != 0 ? event->deltaV120 / 120.0 : event->delta / 15.0;
        if (std::abs(turned) < 1.0) return true;
        const int direction = turned > 0.0 ? 1 : -1;
        const int notches = std::min(8, int(std::abs(turned)));
        m_turned = {};
        m_swiped = event->source == KWin::PointerAxisSource::Finger;
        if (event->deltaV120 != 0 && !m_swiped) {
            for (int i = 0; i < notches; ++i)
                for (int on = m_spin.moves(direction, event->timestamp, books ? books(event->position) : 0); notch && on > 0; --on) notch(event->position, direction);
        } else if (page) (void)page(event->position, direction);
        return true;
    }

    // While carrying, the hand's motion is the Board's, so the title bar does
    // not start a move again; its lift still reaches the window that took the
    // press, so nothing is left held.
    bool pointerMotion(KWin::PointerMotionEvent *event) override
    {
        if (!carrying) return spread.motion(event->position, event->delta);
        if (carryTravel) carryTravel(event->delta);
        if (carryMove) carryMove(event->position);
        return true;
    }
    bool pointerButton(KWin::PointerButtonEvent *event) override
    {
        if (!carrying && spread.button(event)) return true;
        if (!carrying && event->button == Qt::LeftButton) {
            if (event->state == KWin::PointerButtonState::Released && m_gutterButton) {
                m_gutterButton = false;
                return true;
            }
            if (event->state == KWin::PointerButtonState::Pressed && closesRoom && closesRoom(event->position)) {
                m_gutterButton = true;
                return true;
            }
            // With Meta held it is KWin's, whose shortcuts have to see it.
            const int side = event->state == KWin::PointerButtonState::Pressed && gutterSide && !(edge && edge(event->position)) && !(event->modifiers & Qt::MetaModifier)
                && onBoard && onBoard(event->position) ? gutterSide(event->position) : 0;
            if (side != 0) {
                m_gutterButton = true;
                if (page) (void)page(event->position, side);
                return true;
            }
        }
        if (!carrying || m_touch) return false;
        if (event->button == Qt::LeftButton && event->state == KWin::PointerButtonState::Released) return finish(true);
        return ownPress;
    }
    bool touchDown(KWin::TouchDownEvent *event) override
    {
        // A finger whose lift was never heard is held no longer.
        if (event->id == m_backTouch) m_backTouch = -1;
        // Another finger puts what is carried back, and is nothing else. A
        // button still held is let go to nobody.
        if (carrying) {
            m_backTouch = event->id;
            if (finish(false) && KWin::input()->pointer()->areButtonsPressed()) spread.swallow();
            return true;
        }
        if (spread.down(event->id, event->pos)) return true;
        if (m_gutterTouch >= 0 || !gutterSide || !onBoard || !onBoard(event->pos)) return false;
        const bool closes = closesRoom && closesRoom(event->pos);
        const int side = closes ? 0 : gutterSide(event->pos);
        if (side == 0 && !closes) return false;
        m_gutterTouch = event->id;
        m_gutterSide = side;
        m_gutterStart = m_gutterAt = event->pos;
        m_gutterDrawn = false;
        m_gutterClock.start();
        m_gutterSpeed.clear();
        m_gutterSpeed.add(0.0, event->pos.x(), event->pos.y());
        return true;
    }
    bool touchMotion(KWin::TouchMotionEvent *event) override
    {
        if (event->id >= 0 && event->id == m_backTouch) return true;
        if (gutterHolds(event->id)) {
            // A tap pages on its lift. A finger drawn in takes the Board with
            // it; one that travels another way pages nothing.
            m_gutterAt = event->pos;
            m_gutterSpeed.add(double(m_gutterClock.elapsed()), event->pos.x(), event->pos.y());
            const QPointF gone = event->pos - m_gutterStart;
            if (m_gutterSide != 0 && !m_gutterDrawn && std::hypot(gone.x(), gone.y()) > 12.0) {
                if (follows && follows() && -m_gutterSide * gone.x() > std::abs(gone.y())) m_gutterDrawn = true;
                else m_gutterSide = 0;
            }
            if (m_gutterDrawn) follow(m_gutterStart, gone.x());
            return true;
        }
        if (!carrying && spread.moved(event->id, event->pos)) return true;
        if (!carrying || event->id < 0) return false;
        m_touch = true;
        if (carryMove) carryMove(event->pos);
        return true;
    }
    bool touchUp(KWin::TouchUpEvent *event) override
    {
        if (event->id >= 0 && event->id == m_backTouch) {
            m_backTouch = -1;
            return true;
        }
        if (gutterHolds(event->id)) {
            m_gutterTouch = -1;
            if (std::exchange(m_gutterDrawn, false)) letTurn(m_gutterSide, m_gutterAt.x() - m_gutterStart.x(), m_gutterSpeed.speed().x);
            else if (m_gutterSide != 0 && page) (void)page(m_gutterStart, m_gutterSide);
            return true;
        }
        if (!carrying) return spread.up(event->id);
        if (event->id >= 0) return finish(true);
        return false;
    }
    bool touchCancel() override
    {
        m_gutterTouch = m_backTouch = -1;
        if (std::exchange(m_gutterDrawn, false)) letTurn(m_gutterSide, 0.0, 0.0);
        spread.cancel();
        if (carrying && ownPress) return finish(false);
        return false;
    }
    // The carry ended other than by its own lift: nothing of it stays for the
    // next, and a button still held is let go to nobody.
    void carryOver()
    {
        if (ownPress && KWin::input()->pointer()->areButtonsPressed()) spread.swallow();
        carrying = ownPress = m_touch = false;
    }
    bool pinchGestureBegin(KWin::PointerPinchGestureBeginEvent *) override { return spread.pinchBegin(); }
    bool pinchGestureUpdate(KWin::PointerPinchGestureUpdateEvent *event) override { return spread.pinch(event->scale); }
    bool pinchGestureEnd(KWin::PointerPinchGestureEndEvent *) override { return spread.pinchEnd(); }
    bool pinchGestureCancelled(KWin::PointerPinchGestureCancelEvent *) override { return spread.pinchEnd(); }
    bool keyboardKey(KWin::KeyboardKeyEvent *event) override
    {
        if (event->key != Qt::Key_Escape) return false;
        // The key's own lift is taken with the press that left a line.
        if (event->state != KWin::KeyboardKeyState::Pressed && m_escapeTaken) {
            m_escapeTaken = event->state != KWin::KeyboardKeyState::Released;
            return true;
        }
        if (!carrying) return event->state == KWin::KeyboardKeyState::Pressed && dropLine && (m_escapeTaken = dropLine());
        if (event->state == KWin::KeyboardKeyState::Pressed) {
            // The button still held is let go to nobody.
            const bool own = finish(false);
            if (own && KWin::input()->pointer()->areButtonsPressed()) spread.swallow();
        }
        return true;
    }

private:
    struct MetaTurns final : KWin::InputEventFilter {
        explicit MetaTurns(BoardInput *input) : InputEventFilter(KWin::InputFilterOrder::Effects), owner(input) {}
        bool pointerAxis(KWin::PointerAxisEvent *event) override
        {
            return (event->modifiers & Qt::MetaModifier) && (owner->flick(event) || owner->turn(event));
        }
        BoardInput *owner;
    };
    // No finger is held at -1, which is also the id of the lift Kadunce sends
    // KWin after a carry by touch (StaleTouchRelease): that one goes through.
    bool gutterHolds(qint32 id) const { return m_gutterTouch >= 0 && id == m_gutterTouch; }
    // Returns whether the lift that ended it is the Board's own.
    bool finish(bool commit)
    {
        const bool own = ownPress;
        ownPress = false;
        carrying = false;
        m_touch = false;
        if (carryEnd) carryEnd(commit);
        return own;
    }
    MetaTurns m_metaTurns;
    bool m_touch = false;
    bool m_escapeTaken = false;
    WheelSpin m_spin;
    WorkspaceFlick m_flick;
    QPointF m_turned;
    bool m_swiped = false;
    bool m_swipeStill = false;
    std::chrono::microseconds m_swipedAt{0};
    bool m_gutterButton = false;
    qint32 m_gutterTouch = -1;
    // The finger that put a carried window back, until it lifts.
    qint32 m_backTouch = -1;
    int m_gutterSide = 0;
    QPointF m_gutterStart, m_gutterAt;
    bool m_gutterDrawn = false;
    QElapsedTimer m_gutterClock;
    StrokeVelocity m_gutterSpeed;
};
}
