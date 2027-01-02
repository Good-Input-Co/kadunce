/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <algorithm>
#include <cmath>

namespace Kadunce
{
// A card carried in a Board's Spread moves the row under it: held in the strip
// along a side the row slides, faster the further out the hand is, and pulled
// down below the row the row goes out to show all it can, and stays out until
// the card is pushed up past the top of the small row.

// The strip along each side, a share of the display's width, wide enough for a
// finger, whose tip never reaches the very edge.
inline constexpr double HandStrip = 0.12;
inline constexpr double HandStripLeast = 96.0;
inline constexpr double HandStripMost = 240.0;
// This near the edge the hand is as far out as it gets.
inline constexpr double HandStripFull = 40.0;
// On screen, in logical pixels per second: as it enters the strip, all the way
// out, and there for as long as `HandSlideSooner`, which a long row needs.
inline constexpr double HandSlideSlow = 260.0;
inline constexpr double HandSlideFast = 1500.0;
inline constexpr double HandSlideFastest = 2600.0;
inline constexpr double HandSlideSooner = 1200.0; // ms
inline constexpr double HandSlideStarts = 160.0; // ms

inline double handStrip(double width) { return std::clamp(width * HandStrip, HandStripLeast, HandStripMost); }

// The strip for this carry. A card picked up within it slides nothing until it
// is carried further out than that; carried back in, the strip is whole again.
inline double handStripFrom(double strip, double x, double left, double width)
{
    return std::max(strip, std::clamp(std::min(x - left, left + width - x), 1.0, handStrip(width)));
}

// How far out in a side's strip the hand is: 0 outside both, else more than 0
// up to 1, negative at the left.
inline double handLean(double x, double strip, double left, double width)
{
    const double off = std::min(x - left, left + width - x);
    if (off >= strip) return 0.0;
    const double depth = std::clamp((strip - off) / std::max(1.0, strip - std::min(HandStripFull, strip / 2.0)), 0.01, 1.0);
    return x - left < width / 2.0 ? -depth : depth;
}

// How fast the row slides for that lean, `held` milliseconds after it began.
inline double handSlideSpeed(double lean, double held)
{
    const double depth = std::abs(lean);
    const double top = HandSlideFast + (HandSlideFastest - HandSlideFast)
        * std::clamp((held - HandSlideSooner) / HandSlideSooner, 0.0, 1.0);
    const double speed = HandSlideSlow + (top - HandSlideSlow) * std::pow(depth, 1.5);
    return std::copysign(speed * std::clamp(held / HandSlideStarts, 0.0, 1.0), lean);
}

// Whether the row stands out, given whether it did: the hand passes the row's
// foot to take it out, and the top of the small row to bring it back.
inline bool handTakesOut(bool out, double y, double foot, double smallTop, double bottom)
{
    const double past = std::min(16.0, std::max(1.0, (bottom - foot) * 0.3));
    return out ? y >= std::min(smallTop, foot) : y > foot + past;
}
}
