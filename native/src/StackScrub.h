/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <algorithm>
#include <cmath>

namespace Kadunce
{
// CARD-LIFECYCLE.md §11, Connected: a pane's face held up and scrubbed passes
// the cards behind it one at a time, and goes in at the place it is let go.
// Four title bars show at a time, as Spread shows four cards of a Stack.
inline constexpr int StackLadderShown = 4;
// Upward travel, in logical pixels, that passes one card.
inline constexpr double StackScrubStep = 56.0;
// A finger ends at the screen's edge, where a mouse's travel counts on: with
// `room` above it, the cards behind share that room, each at least this much.
inline constexpr double StackScrubLeastStep = 14.0;
inline constexpr double StackScrubEdge = 6.0;
inline double stackScrubStepWithin(double room, int size)
{
    return std::clamp((room - StackScrubEdge) / std::max(1, size - 1), StackScrubLeastStep, StackScrubStep);
}
// How much of each card's top the ladder shows above the card in front of it:
// the height of a Good Input app's own top bar, icon and buttons whole.
inline constexpr double StackLadderRung = 44.0;

// How long the title bar is held before the hand moves for the drag to scrub
// rather than carry the pane, and how far the hand moves before that is told.
inline constexpr long long StackScrubHoldMs = 350;
inline constexpr double StackScrubSlop = 8.0;

enum class StackScrubStart { Undecided, Scrub, Carry };
// A hold, then travel mostly upward, scrubs; a drag begun at once, or one
// leaving sideways or down, carries the pane as before.
inline StackScrubStart stackScrubStart(double dx, double dy, long long heldMs)
{
    if (std::hypot(dx, dy) < StackScrubSlop) return StackScrubStart::Undecided;
    return heldMs >= StackScrubHoldMs && dy < 0.0 && -dy >= std::abs(dx)
        ? StackScrubStart::Scrub : StackScrubStart::Carry;
}

// Where the ladder draws the card `rung` places from its front (0 is the one
// in front, drawn whole) of `count` shown, over a pane at x, y, width, height.
// Each card behind stands one rung higher and a little narrower, so its
// title bar shows above the card in front of it.
struct StackRungBox { double x = 0, y = 0, width = 0, height = 0; };
// One step of the ladder; in a short pane less, so the card in front keeps half of it.
inline double stackLadderStep(double height, int count)
{
    return count > 1 ? std::clamp(height / (2.0 * (count - 1)), 0.0, StackLadderRung) : 0.0;
}
inline StackRungBox stackLadderRung(double x, double y, double width, double height,
                                    int rung, int count)
{
    const int n = std::max(count, 1);
    const int r = std::clamp(rung, 0, n - 1);
    const double inset = width * 0.01 * r;
    const double step = stackLadderStep(height, n);
    return {x + inset, y + (n - 1 - r) * step, width - 2 * inset, height - (n - 1) * step};
}

struct StackScrub {
    int size = 0;
    int from = 0;
    int place = 0;
    double startY = 0.0;
    int stepped = 0;
    double step = StackScrubStep;
    // A card taken up from deeper in the Stack comes forward as it is drawn down.
    bool bothWays = false;

    void begin(int stackSize, int depth, double y)
    {
        size = stackSize;
        from = place = std::clamp(depth, 0, std::max(stackSize - 1, 0));
        startY = y;
        stepped = 0;
        step = StackScrubStep;
    }
    [[nodiscard]] bool active() const { return size > 1; }
    // The hand at `y`: every step of upward travel is one card passed, plus
    // the wheel's steps. Travel back down returns it toward where it began.
    int follow(double y)
    {
        const double up = startY - y;
        const int travelled = int((bothWays ? up : std::max(0.0, up)) / step);
        place = std::clamp(from + travelled + stepped, 0, size - 1);
        return place;
    }
    // One wheel notch away from the person passes one card; toward, back one.
    int wheel(int notches, double y)
    {
        stepped = std::clamp(stepped + notches, -from, size - 1);
        return follow(y);
    }
    // A key passes one card a press; past the back it comes round to the
    // front, as a Stack is a ring. Back toward the front it stops there.
    int stepKey(int delta)
    {
        if (size <= 1) return place;
        place = delta > 0 ? (place + delta) % size : std::max(place + delta, 0);
        stepped = place - from;
        return place;
    }
    // The first place the ladder shows: the card last passed, the held card,
    // then those next behind it.
    [[nodiscard]] int ladderStart() const
    {
        return std::clamp(place - 1, 0, std::max(size - StackLadderShown, 0));
    }
    [[nodiscard]] int ladderCount() const { return std::min(size, StackLadderShown); }
    void clear() { *this = StackScrub{}; }
};

// A pane's whole Stack, face first, with the face let go at `place`: the
// cards it passed come forward, and the first is the pane's face after.
template<class List>
List stackScrubOrder(const typename List::value_type &face, const List &behind, int place)
{
    List order = behind;
    const int at = std::clamp(place, 0, int(behind.size()));
    order.insert(order.begin() + at, face);
    return order;
}
} // namespace Kadunce
