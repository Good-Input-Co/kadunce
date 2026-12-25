/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <algorithm>

namespace Kadunce
{
// How full a mark is, and its outline: one offered, the one aimed at, and what
// the hand's rest has filled of that. On a card one is carried over
// (BoardMarks.cpp), and on the tops of a Stack in Spread (BoardBars.cpp).
constexpr int MarkComesUpMs = 120;
constexpr float MarkOffered = 0.16F, MarkOfferedRing = 0.6F;
constexpr float MarkNamed = 0.22F, MarkNamedRing = 0.95F;
constexpr float MarkHeld = 0.4F;
// A hand only passing over, however slowly, leaves no sliver of that behind:
// it starts this long into the rest, or halfway through a shorter one.
inline double markFilled(double rested, int restMs)
{
    constexpr double AfterMs = 100.0;
    const double from = std::min(AfterMs / std::max(1, restMs), 0.5);
    return std::clamp((rested - from) / (1.0 - from), 0.0, 1.0);
}
}
