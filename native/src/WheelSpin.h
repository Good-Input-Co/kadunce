/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <QPointF>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <limits>

namespace Kadunce
{
// A mouse wheel moves a Board one book a notch. Notches one way, each quick
// on the last, are one spin: a second notch meant as one adds nothing, and
// each after it goes a further quarter of the way across the whole Board, so
// six reach its end however long it is.
struct WheelSpin {
    static constexpr std::array Least{1, 1, 2, 3, 4, 5};
    static constexpr std::array Quarters{0, 0, 1, 2, 3, 4};
    static constexpr std::chrono::milliseconds Within{200};

    // One notch, +1 or -1, over a Board of `books`: how many it moves on,
    // told at once, without waiting for the spin to end.
    int moves(int direction, std::chrono::microseconds at, int books)
    {
        const bool spinning = direction == m_direction && at >= m_at && at - m_at <= Within;
        const int before = spinning ? m_books : 0;
        m_count = spinning ? std::min(m_count + 1, Least.size()) : 1;
        m_books = std::max({before, Least[m_count - 1], (std::max(0, books - 1) * Quarters[m_count - 1] + 2) / 4});
        m_direction = direction;
        m_at = at;
        return m_books - before;
    }

private:
    int m_direction = 0;
    std::size_t m_count = 0;
    int m_books = 0;
    std::chrono::microseconds m_at{0};
};

// A wheel or a touchpad goes one workspace a flick, however fast or far it
// turns: a workspace is a whole screen, and a spin would run past the one
// wanted. Notches apart from each other are flicks of their own, and turning
// back is one too. Two fingers on a touchpad are one flick until they lift. A
// wheel left to spin freely slows to a stop, its notches ever further apart:
// they are still its flick.
struct WorkspaceFlick {
    static constexpr std::chrono::milliseconds Within{250};

    // One step of `by` notches, right or down positive, and whether it came
    // from fingers on a touchpad, whose lift is a step of nothing: +1 for the
    // next workspace, -1 for the one before, 0 for neither yet.
    int moves(double by, bool sideways, bool fingers, std::chrono::microseconds at)
    {
        const auto since = at - m_at;
        const bool other = fingers != m_fingers || since.count() < 0;
        const bool begins = other || since > std::chrono::seconds(1)
            || (fingers && m_still && since > std::chrono::milliseconds(40));
        const bool coasts = !other && !fingers && m_coast.goesOn(by, std::chrono::duration<double>(since).count());
        if (begins) m_turned = {};
        if (other || (fingers ? begins : since > Within && !coasts)) m_gone = 0;
        if (other) m_coast = {};
        m_fingers = fingers;
        m_at = at;
        m_still = by == 0.0;
        if (m_still || (m_gone != 0 && (fingers || by * m_gone > 0.0))) return 0;
        // A swipe is never quite straight, so each way adds up by itself and
        // the first to reach a notch starts both again.
        double &turned = sideways ? m_turned.rx() : m_turned.ry();
        if (turned * by < 0.0) turned = 0.0;
        turned += by;
        if (std::abs(turned) < 1.0) return 0;
        m_gone = turned > 0.0 ? 1 : -1;
        m_turned = {};
        return m_gone;
    }

private:
    // Tells a wheel slowing by itself from a hand turning it. Its waits only
    // grow, by a share that grows too, and how fast it slows says whether it
    // can reach another step at all. A hand keeps a beat or stops at once.
    struct Coast {
        // The next step, `wait` seconds after the last: whether the wheel came
        // to it by itself.
        bool goesOn(double by, double wait)
        {
            const double speed = std::abs(by) / std::max(wait, 1e-4);
            const double growth = m_wait > 0.0 ? wait / m_wait - 1.0 : 0.0;
            // At its last step alone it waits up to 2.4 times as long as before.
            const bool slows = growth >= std::max(0.02, m_growth / 5.0) && growth <= std::min(1.5, m_growth * 5.0 + 0.15);
            const bool coasts = m_spins && slows && m_reach >= std::abs(by);
            // Quick steps begin a spin, and one sooner than the last ends it: a
            // mouse tells its steps some milliseconds early or late.
            const bool sooner = wait < m_wait * 0.8 - 0.012;
            m_spins = !sooner && (m_spins || std::chrono::duration<double>(wait) <= Within);
            // Slowing evenly it goes speed squared over twice the drag; dragged
            // less as it slows, as far as twice that.
            const double drag = m_wait > 0.0 ? (m_speed - speed) * 2.0 / (m_wait + wait) : 0.0;
            const double left = std::max(0.0, speed - drag * wait / 4.0);
            m_reach = drag > 0.0 ? left * left / drag : std::numeric_limits<double>::infinity();
            m_growth = std::clamp(growth, 0.0, 1.0);
            m_wait = wait;
            m_speed = speed;
            return coasts;
        }

    private:
        double m_wait = 0.0;
        double m_speed = 0.0;
        double m_growth = 0.0;
        double m_reach = 0.0;
        bool m_spins = false;
    };

    QPointF m_turned;
    int m_gone = 0;
    bool m_fingers = false;
    bool m_still = false;
    std::chrono::microseconds m_at{0};
    Coast m_coast;
};

// What a wheel in Spread turns: the Stack under the pointer, or the row. Once
// begun on one it stays with it while the pointer rests and notches follow, so
// a Stack that slides under a wheel moving the row does not stop the row there.
struct WheelHold {
    static constexpr std::chrono::milliseconds Within{1000};
    static constexpr double Slop = 24.0;

    // One notch at `where`, with a Stack there or not: whether it is the Stack's.
    bool onStack(bool stack, QPointF where, std::chrono::microseconds at)
    {
        const QPointF gone = where - m_where;
        if (!m_begun || at < m_at || at - m_at > Within || std::hypot(gone.x(), gone.y()) > Slop) {
            m_begun = true;
            m_stack = stack;
            m_where = where;
        }
        m_at = at;
        return m_stack && stack;
    }

private:
    bool m_begun = false;
    bool m_stack = false;
    QPointF m_where;
    std::chrono::microseconds m_at{0};
};
}
