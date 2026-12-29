/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "RowTravel.h"
#include "SpreadStroke.h"
#include "WheelSpin.h"

#include <input_event.h>

#include <QElapsedTimer>
#include <QPointF>
#include <QTimer>

#include <cmath>
#include <functional>
#include <optional>
#include <utility>

namespace Kadunce
{
// The hand on a Board display's Spread. A click or tap opens the card under
// it, or leaves Spread beside them; a wheel turns the Board a book at a time and a
// touchpad's scroll slides it, and with Ctrl, as a pinch does, either zooms it
// about the pointer. A card
// dragged by the pointer, or held by a finger, is lifted onto the place map;
// one the pointer throws up, quickly and let go still fast, goes up as from a finger;
// dragging the room between them slides. A finger's stroke up or down takes the
// card with it, and one let go while sliding lets the Board slide on. Fed by BoardInput, which holds the
// carry once a card is lifted.
class BoardSpreadInput
{
public:
    // Whether Spread takes what lands at `at`: not a panel, nor a surface over it.
    std::function<bool(QPointF)> takes;
    // Whether a finger down there may be pulling Table from the top edge.
    std::function<bool(QPointF)> pullsTable;
    std::function<void(QPointF)> tap;
    std::function<void(QPointF, double)> slide;
    // To the next book on that side.
    std::function<void(QPointF, int)> turn;
    // How many books the row there has.
    std::function<int(QPointF)> books;
    std::function<void(QPointF, double)> zoom;
    // Lifts the card under the hand; false over none.
    std::function<bool(QPointF)> lift;
    // A stroke up or down on a card: whether there is one, how far it has
    // gone, and the speed it is let go at, in pixels per millisecond.
    std::function<bool(QPointF)> rise;
    std::function<void(double)> risen;
    std::function<void(double)> letRise;
    // The pointer's stroke up was no throw: the card goes into the hand that
    // pressed it at the first point and is now at the second, or springs back.
    std::function<bool(QPointF, QPointF)> liftRisen;
    std::function<void()> dropRisen;
    // A slow stroke sideways on the Stack in the middle: whether it is one, and
    // how many of its cards to bring forward, back when negative.
    std::function<bool(QPointF)> stackAt;
    std::function<void(QPointF, int)> flip;
    // Whether a Stack, in the middle or not, is under the wheel, which steps it.
    std::function<bool(QPointF)> stackUnder;
    // The title bars of a Stack: whether one is under a point, and one held
    // there. Its pull so far, false once it is drawn aside, and the wheel's
    // notches, up and away passing it deeper; then let go, or put back. Drawn
    // away at once, its card comes out.
    std::function<bool(QPointF)> barAt;
    std::function<bool(QPointF)> barHold;
    std::function<bool(QPointF)> barPull;
    std::function<void(int, double)> barTurn;
    std::function<void(bool)> barLet;
    std::function<bool(QPointF, QPointF)> barTake;
    // The pointer moves with nothing pressed; none once a finger is down.
    std::function<void(std::optional<QPointF>)> point;
    // A press on a stuck note is the note's until it lifts: held it is
    // carried, and let go it tells whether it stood still.
    std::function<bool(QPointF)> notePress;
    std::function<void()> noteHold;
    std::function<void(QPointF)> noteMove;
    std::function<void(QPointF, bool)> noteLet;
    std::function<void()> noteCancel;
    // Let go sliding at a speed, it slides on and comes to rest; a touch stops
    // it, true when it was fast.
    std::function<void(QPointF, double)> coast;
    std::function<bool()> halt;
    // Where the pointer is, for a touchpad pinch, which names no place.
    std::function<QPointF()> pointer;

    BoardSpreadInput()
    {
        m_hold.setSingleShot(true);
        m_hold.setInterval(HoldMs);
        m_barHold.setSingleShot(true);
        m_barHold.setInterval(BarHoldMs);
        QObject::connect(&m_barHold, &QTimer::timeout, &m_barHold, [this] {
            if (m_press && !m_sliding) holdBar(*m_press);
        });
        m_throwing.setSingleShot(true);
        m_throwing.setInterval(ThrowStillMs);
        QObject::connect(&m_throwing, &QTimer::timeout, &m_throwing, [this] { if (m_press && m_thrown) takeRisen(m_last); });
        m_pad.setSingleShot(true);
        m_pad.setInterval(PadStillMs);
        QObject::connect(&m_pad, &QTimer::timeout, &m_pad, [this] { padRests(0.0); });
        QObject::connect(&m_hold, &QTimer::timeout, &m_hold, [this] {
            if (m_note) {
                if (!m_note->moved) noteHold();
                return;
            }
            if (!m_touch || m_second || m_travelled) return;
            if (m_onBar) holdBar(m_touch->start);
            else if (lift(m_touch->start)) m_touch.reset();
        });
    }

    bool axis(const KWin::PointerAxisEvent *event)
    {
        if (m_bar) {
            m_barNotch += event->deltaV120 != 0 ? event->deltaV120 : event->delta * 8.0;
            if (const int notches = int(m_barNotch / 120.0)) {
                m_barNotch -= notches * 120.0;
                m_bar->moved = true;
                barTurn(-notches, m_bar->pulled);
            }
            return true;
        }
        if (!takes || !takes(event->position)) return false;
        // A notch turns one book; a touchpad slides with the fingers.
        const bool wheel = event->deltaV120 != 0;
        if (event->modifiers & Qt::ControlModifier) {
            zoom(event->position, std::exp(wheel ? -event->deltaV120 / 120.0 * 0.225 : -event->delta * 0.006));
            m_padAt = event->position;
            m_padSpeed.clear();
            m_padClock.start();
            m_padGone = 0.0;
            m_pad.start();
            return true;
        }
        if (!wheel) {
            padSlides(event->position, -event->delta * 1.5);
            return true;
        }
        m_pad.stop();
        // A fine wheel sends a notch in parts.
        if (m_notch * event->deltaV120 < 0) m_notch = 0;
        m_notch += event->deltaV120;
        // Turned sideways, or with Meta, it is the row's.
        if (std::abs(m_notch) >= 120 && event->orientation == Qt::Vertical && !(event->modifiers & Qt::MetaModifier)
            && m_wheel.onStack(stackUnder && stackUnder(event->position), event->position, event->timestamp)) {
            const int notches = m_notch / 120;
            m_notch -= notches * 120;
            flip(event->position, -notches);
            return true;
        }
        for (; std::abs(m_notch) >= 120; m_notch -= m_notch > 0 ? 120 : -120) {
            const int direction = m_notch > 0 ? 1 : -1;
            for (int on = m_spin.moves(direction, event->timestamp, books ? books(event->position) : 0); on > 0; --on) turn(event->position, direction);
        }
        return true;
    }
    bool button(const KWin::PointerButtonEvent *event)
    {
        if (event->state == KWin::PointerButtonState::Released) {
            if (!m_held.testFlag(event->button)) return false;
            m_held.setFlag(event->button, false);
            if (event->button == Qt::LeftButton && m_note && m_note->id < 0) {
                letNote(event->position);
                return true;
            }
            if (event->button != Qt::LeftButton || !m_press) return true;
            const QPointF at = *m_press;
            m_press.reset();
            m_barHold.stop();
            if (letBar(true, at)) return true;
            if (std::exchange(m_thrown, false)) {
                m_throwing.stop();
                const double speed = throwSpeed(event->position);
                if (speed <= -CloseFlickSpeed) letRise(speed);
                else dropRisen();
            } else if (!m_sliding) tap(at);
            else coast(event->position, 0.0);
            return true;
        }
        if (!takes || !takes(event->position)) return false;
        m_held.setFlag(event->button, true);
        m_thrown = false;
        m_throwing.stop();
        if (event->button == Qt::LeftButton && takeNote(-1, event->position)) return true;
        m_pad.stop();
        if (event->button == Qt::LeftButton) {
            m_press = m_last = event->position;
            m_sliding = false;
            m_speed.clear();
            m_clock.start();
            m_speed.add(0.0, event->position.x(), event->position.y());
            m_onBar = barAt && barAt(event->position);
            if (m_onBar) m_barHold.start();
        }
        return true;
    }
    // A press on a title bar still on its way to being held: where, and how much
    // of the hold it has had.
    struct Waits { QPointF at; double waited; int of; };
    [[nodiscard]] std::optional<Waits> barWaits() const
    {
        const auto waits = [](const QTimer &hold, QPointF at) { return Waits{at, 1.0 - double(hold.remainingTime()) / hold.interval(), hold.interval()}; };
        if (m_onBar && m_press && m_barHold.isActive()) return waits(m_barHold, *m_press);
        if (m_onBar && m_touch && !m_note && !m_second && m_hold.isActive()) return waits(m_hold, m_touch->start);
        return std::nullopt;
    }
    // `by` is the hand's own travel, which goes on where the pointer stops.
    bool motion(QPointF at, QPointF by = {})
    {
        if (m_note && m_note->id < 0) return moveNote(at);
        if (!m_press) {
            if (point) point(at);
            return false;
        }
        if (m_bar) {
            m_bar->travel += by.y();
            if (!pullBar(at)) return true;
            m_press.reset();
            m_held.setFlag(Qt::LeftButton, false);
            return true;
        }
        if (!m_sliding) {
            if (m_thrown) {
                m_last = at;
                const double speed = throwSpeed(at);
                // Slowed or turned aside, it is a card being moved.
                if ((m_clock.elapsed() - m_thrownAt > ThrowMs && speed > -CloseFlickSpeed) || !upward(at - *m_press)) return takeRisen(at);
                m_throwing.start();
                risen(at.y() - m_press->y());
                return true;
            }
            (void)throwSpeed(at);
            if (length(at - *m_press) < DragStart) return true;
            const QPointF from = *m_press;
            m_barHold.stop();
            if (!m_onBar && upward(at - from) && rise(from)) {
                m_thrown = true;
                m_thrownAt = m_clock.elapsed();
                m_last = at;
                m_throwing.start();
                risen(at.y() - from.y());
                return true;
            }
            if (m_onBar ? barTake(from, at) : lift(from)) {
                m_press.reset();
                m_held.setFlag(Qt::LeftButton, false);
                return true;
            }
            m_sliding = true;
        }
        slide(at, at.x() - m_last.x());
        m_last = at;
        return true;
    }
    // A press whose carry ended before its lift: the lift is nobody's.
    void swallow() { m_held.setFlag(Qt::LeftButton, true); }
    // Puts a title bar held back where it was; the press that held it is
    // spent, and its lift nobody's.
    bool dropBar()
    {
        if (!letBar(false)) return false;
        m_press.reset();
        m_spent = m_touch.has_value();
        return true;
    }

    // Puts a card on its way up from the pointer back; the press is spent.
    bool dropThrow()
    {
        if (!std::exchange(m_thrown, false)) return false;
        m_throwing.stop();
        m_press.reset();
        dropRisen();
        return true;
    }

    bool down(qint32 id, QPointF at)
    {
        if (point) point(std::nullopt);
        if (m_touch && !m_second) {
            if (m_rising || m_bar || m_spent) return true;
            m_second = Finger{id, at, at};
            m_travelled = true;
            m_hold.stop();
            return true;
        }
        m_pad.stop();
        if (m_note) return true;
        if (m_touch || !takes || !takes(at)) return m_touch.has_value();
        if (pullsTable && pullsTable(at)) return false;
        if (takeNote(id, at)) return true;
        m_touch = Finger{id, at, at};
        m_travelled = halt();
        m_spent = false;
        m_onBar = barAt && barAt(at);
        m_rising = false;
        m_flips.reset();
        m_speed.clear();
        m_clock.start();
        m_speed.add(0.0, at.x(), at.y());
        if (!m_travelled) m_hold.start();
        return true;
    }
    bool moved(qint32 id, QPointF at)
    {
        if (m_note && m_note->id == id) return moveNote(at);
        Finger *finger = m_touch && m_touch->id == id ? &*m_touch : m_second && m_second->id == id ? &*m_second : nullptr;
        if (!finger) return false;
        if (m_spent) return true;
        if (m_bar) {
            m_bar->travel = at.y() - m_bar->from.y();
            if (pullBar(at)) m_touch.reset();
            return true;
        }
        if (m_second) {
            const double was = length(m_touch->now - m_second->now);
            const QPointF middle = (m_touch->now + m_second->now) / 2.0;
            finger->now = at;
            const double is = length(m_touch->now - m_second->now);
            const QPointF now = (m_touch->now + m_second->now) / 2.0;
            slide(now, now.x() - middle.x());
            if (was > 20.0 && is > 20.0) zoom(now, is / was);
            return true;
        }
        m_speed.add(double(m_clock.elapsed()), at.x(), at.y());
        if (m_rising) {
            finger->now = at;
            risen(at.y() - finger->start.y());
            return true;
        }
        if (!m_travelled && length(at - finger->start) < TouchStart) return true;
        m_hold.stop();
        const QPointF gone = at - finger->start;
        if (m_flips) {
            finger->now = at;
            const int steps = scrubSteps(gone.x());
            if (const int more = steps - std::exchange(*m_flips, steps)) flip(finger->start, more);
            return true;
        }
        const StrokeAxis stroke = m_travelled ? StrokeAxis::Row
            : lockStroke(gone.x(), gone.y(), !m_onBar && stackAt(finger->start), m_speed.speed().x);
        if (stroke == StrokeAxis::Scrub) {
            m_travelled = true;
            finger->now = at;
            m_flips = 0;
            return true;
        }
        if (stroke == StrokeAxis::Lift && !m_onBar && rise(finger->start)) {
            m_travelled = m_rising = true;
            finger->now = at;
            risen(gone.y());
            return true;
        }
        slide(at, m_travelled ? at.x() - finger->now.x() : at.x() - finger->start.x());
        m_travelled = true;
        finger->now = at;
        return true;
    }
    bool up(qint32 id)
    {
        if (m_note && m_note->id == id) {
            letNote(m_note->now);
            return true;
        }
        if (m_second && m_second->id == id) {
            m_second.reset();
            return true;
        }
        if (!m_touch || m_touch->id != id) return false;
        m_hold.stop();
        if (letBar(true, m_touch->start) || std::exchange(m_spent, false)) {
            m_touch.reset();
            return true;
        }
        const QPointF at = m_touch->start;
        m_touch = m_second;
        m_second.reset();
        if (std::exchange(m_rising, false)) letRise(m_speed.speed().y);
        else if (!m_travelled) tap(at);
        else if (!m_touch && !std::exchange(m_flips, std::nullopt)) coast(at, m_speed.speed().x);
        return true;
    }
    void cancel()
    {
        m_hold.stop();
        if (letBar(false) || std::exchange(m_spent, false)) m_touch.reset();
        if (std::exchange(m_rising, false)) letRise(0.0);
        if (std::exchange(m_note, std::nullopt)) noteCancel();
        m_flips.reset();
        if (m_touch && m_travelled) coast(m_touch->start, 0.0);
        m_touch.reset();
        m_second.reset();
    }

    bool pinchBegin()
    {
        if (!takes || !takes(pointer())) return false;
        m_pad.stop();
        m_pinched = 1.0;
        return true;
    }
    bool pinch(double scale)
    {
        if (m_pinched <= 0.0) return false;
        if (scale > 0.0) zoom(pointer(), scale / m_pinched);
        m_pinched = scale > 0.0 ? scale : m_pinched;
        return true;
    }
    bool pinchEnd()
    {
        const bool mine = m_pinched > 0.0;
        if (mine) coast(pointer(), 0.0);
        m_pinched = 0.0;
        return mine;
    }

private:
    static constexpr double DragStart = 8.0;
    static constexpr double TouchStart = 14.0;
    static constexpr int HoldMs = 350;
    static constexpr int PadStillMs = 250;
    static constexpr int BarHoldMs = 200;
    // How long a stroke up may take to get fast, and stand still, as a throw.
    static constexpr int ThrowMs = 160;
    static constexpr int ThrowStillMs = 80;
    // Let go this soon where it was pressed, one held was only tapped, slowly.
    static constexpr int SlowTapMs = 700;
    struct Finger {
        qint32 id;
        QPointF start;
        QPointF now;
    };
    struct Note {
        qint32 id; // the finger, or -1 for the pointer
        QPointF start;
        QPointF now;
        bool moved = false;
    };
    // A Stack's title bar held, since where, and how far it is pulled.
    struct Bar {
        QPointF from;
        double travel = 0.0;
        double pulled = 0.0;
        bool moved = false;
    };
    static bool upward(QPointF gone) { return gone.y() < 0.0 && std::abs(gone.x()) < -gone.y() * 0.7; }
    double throwSpeed(QPointF at)
    {
        m_speed.add(double(m_clock.elapsed()), at.x(), at.y());
        return m_speed.speed().y;
    }
    // Into the hand after all. One that can't be carried goes back.
    bool takeRisen(QPointF at)
    {
        m_throwing.stop();
        m_thrown = false;
        const QPointF from = *std::exchange(m_press, std::nullopt);
        if (liftRisen(from, at)) m_held.setFlag(Qt::LeftButton, false);
        else dropRisen();
        return true;
    }
    void holdBar(QPointF at)
    {
        if (!barHold(at)) return;
        m_bar = Bar{at};
        m_barNotch = 0.0;
        m_barSince.start();
    }
    // Whether its card came out into the hand.
    bool pullBar(QPointF at)
    {
        const double down = at.y() - m_bar->from.y();
        if (length(at - m_bar->from) >= (m_touch ? TouchStart : DragStart)) m_bar->moved = true;
        m_bar->pulled = down > 0.0 ? down : std::min(down, m_bar->travel);
        if (barPull(QPointF(at.x() - m_bar->from.x(), m_bar->pulled))) return false;
        const QPointF from = m_bar->from;
        m_bar.reset();
        if (barTake(from, at)) return true;
        barLet(false);
        m_spent = m_touch.has_value();
        return !m_touch;
    }
    bool letBar(bool commit, std::optional<QPointF> at = {})
    {
        if (!m_bar) return false;
        const bool tapped = at && !m_bar->moved && m_barSince.elapsed() + (m_touch ? HoldMs : BarHoldMs) < SlowTapMs;
        m_bar.reset();
        barLet(commit && !tapped);
        if (tapped) tap(*at);
        return true;
    }
    // A touchpad's scroll says it is over by going nowhere, or says nothing.
    void padSlides(QPointF at, double by)
    {
        if (by == 0.0) {
            if (!m_pad.isActive()) return;
            // Held still before it ended, it has no speed left.
            m_padSpeed.add(double(m_padClock.elapsed()), m_padGone, 0.0);
            padRests(m_padSpeed.speed().x);
            return;
        }
        if (!m_pad.isActive()) {
            (void)halt();
            m_padSpeed.clear();
            m_padClock.start();
            m_padGone = 0.0;
        }
        m_padAt = at;
        m_padGone += by;
        m_padSpeed.add(double(m_padClock.elapsed()), m_padGone, 0.0);
        m_pad.start();
        slide(at, by);
    }
    void padRests(double speed)
    {
        m_pad.stop();
        coast(m_padAt, speed);
    }
    bool takeNote(qint32 id, QPointF at)
    {
        if (!notePress || !notePress(at)) return false;
        m_note = Note{id, at, at};
        m_hold.start();
        return true;
    }
    bool moveNote(QPointF at)
    {
        m_note->now = at;
        // Moved further than a tap before the hold came, the press is spent.
        if (length(at - m_note->start) > TouchStart) m_note->moved = true;
        noteMove(at);
        return true;
    }
    void letNote(QPointF at)
    {
        const Note note = *std::exchange(m_note, std::nullopt);
        m_hold.stop();
        noteLet(at, !note.moved && length(at - note.start) <= TouchStart);
    }
    static double length(QPointF p) { return std::hypot(p.x(), p.y()); }

    int m_notch = 0;
    WheelSpin m_spin;
    WheelHold m_wheel;
    std::optional<QPointF> m_press;
    QPointF m_last;
    bool m_sliding = false;
    // The pointer has a card on its way up, since when.
    bool m_thrown = false;
    qint64 m_thrownAt = 0;
    QTimer m_throwing;
    // Buttons whose press Spread took: their lifts are its too.
    Qt::MouseButtons m_held;
    std::optional<Finger> m_touch;
    std::optional<Finger> m_second;
    bool m_travelled = false;
    // It has a card with it, up or down.
    bool m_rising = false;
    // Bringing a Stack's cards forward, and how many it has.
    std::optional<int> m_flips;
    std::optional<Note> m_note;
    // The press or finger began on a Stack's title bar; the one held; and a
    // finger whose title bar went back, which does nothing more.
    bool m_onBar = false;
    std::optional<Bar> m_bar;
    double m_barNotch = 0.0;
    bool m_spent = false;
    QTimer m_barHold;
    QElapsedTimer m_barSince;
    StrokeVelocity m_speed;
    QElapsedTimer m_clock;
    QTimer m_hold;
    // A touchpad's scroll while it goes on: where, how far, and how fast.
    QTimer m_pad;
    QPointF m_padAt;
    double m_padGone = 0.0;
    StrokeVelocity m_padSpeed;
    QElapsedTimer m_padClock;
    // A touchpad pinch's scale so far; none under way at 0.
    double m_pinched = 0.0;
};
}
