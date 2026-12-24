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
