/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>

namespace Kadunce
{
// A mouse wheel moves a Board one book a notch. Notches one way, each quick
// on the last, are one spin, and a spin moves the books its count says: a
// second notch meant as one adds nothing, and however long, it never goes
// further than the last count here.
struct WheelSpin {
    static constexpr std::array Books{1, 1, 2, 3};
    static constexpr std::chrono::milliseconds Within{200};

    // One notch, +1 or -1: whether it moves on a book, told at once, without
    // waiting for the spin to end.
    bool moves(int direction, std::chrono::microseconds at)
    {
        const bool spinning = direction == m_direction && at >= m_at && at - m_at <= Within;
        const int before = spinning ? m_books : 0;
        m_count = spinning ? std::min(m_count + 1, Books.size()) : 1;
        m_books = Books[m_count - 1];
        m_direction = direction;
        m_at = at;
        return m_books > before;
    }

private:
    int m_direction = 0;
    std::size_t m_count = 0;
    int m_books = 0;
    std::chrono::microseconds m_at{0};
};
}
