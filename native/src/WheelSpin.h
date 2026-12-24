/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <QPointF>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>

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
// they are still its flick until one waits far longer than the one before.
struct WorkspaceFlick {
    static constexpr std::chrono::milliseconds Within{250};
    static constexpr std::chrono::milliseconds Coasts{1500};

    // One step of `by` notches, right or down positive, and whether it came
    // from fingers on a touchpad, whose lift is a step of nothing: +1 for the
    // next workspace, -1 for the one before, 0 for neither yet.
    int moves(double by, bool sideways, bool fingers, std::chrono::microseconds at)
    {
        const auto since = at - m_at;
        const bool begins = fingers != m_fingers || since.count() < 0 || since > std::chrono::seconds(1)
            || (fingers && m_still && since > std::chrono::milliseconds(40));
        // Slowing evenly, a wheel's last wait is at most 2.4 times the one before.
        const auto rest = std::clamp<std::chrono::microseconds>(m_wait * 5 / 2, Within, Coasts);
        const bool rested = fingers != m_fingers || since.count() < 0 || (fingers ? begins : since > rest);
        if (begins) m_turned = {};
        if (rested) m_gone = 0;
        // Only notches quick on each other make a spin that can coast.
        m_wait = rested || fingers ? std::chrono::microseconds{0} : since;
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
    QPointF m_turned;
    int m_gone = 0;
    bool m_fingers = false;
    bool m_still = false;
    std::chrono::microseconds m_at{0};
    std::chrono::microseconds m_wait{0};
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
