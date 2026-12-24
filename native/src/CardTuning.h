/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <algorithm>
#include <optional>

namespace Kadunce
{
// How a person has tuned the cards, read from kwinrc [Effect-kadunce] by
// ActiveSettings.h. Each stands at Kadunce's own value until it is set.
struct CardTuning {
    static constexpr double DefaultCornerRadius = 8.0;
    static constexpr int DefaultStackPauseMs = 250;
    static constexpr double DefaultSpreadPeek = 0.5;

    // CardCornerRadius: the paper corner every window is cut to, from 0, square,
    // to 30 px.
    double cornerRadius = DefaultCornerRadius;
    // SleepingDimmed: whether Spread dims a sleeping card. Unset, it is dimmed
    // unless a context line says it sleeps (CARD-LIFECYCLE.md § Sleeping).
    std::optional<bool> sleepingDimmed;
    // StackPauseMs: the hold of a card in the hand, 100 to 2000 ms. On a Board
    // the first shows a place, and a second goes on from it: a Stack, or the
    // view turning at the display's edge, or Spread's row moving along. Off one
    // it is how long a card rests on another before they stack.
    int stackPauseMs = DefaultStackPauseMs;
    // HoldPlaceMs, HoldStackMs, HoldEdgeMs: one of those by itself, as long as
    // it is set, whatever the hold is.
    std::optional<int> holdPlaceMs, holdStackMs, holdEdgeMs;
    [[nodiscard]] int placeMs() const { return holdPlaceMs.value_or(stackPauseMs); }
    [[nodiscard]] int stackMs() const { return holdStackMs.value_or(2 * stackPauseMs); }
    [[nodiscard]] int edgeMs() const { return holdEdgeMs.value_or(2 * stackPauseMs); }
    // StackBehind: "hairline" shows the cards behind a Stack's front card at
    // their edges in Spread; "none" shows its front card alone.
    bool stackBehindShown = true;
    // SpreadPeek: how far Spread's neighbours show past the centre card, from
    // 0, the narrowest, to 1, the widest; 0.5 is Kadunce's own.
    double spreadPeek = DefaultSpreadPeek;
    // CardShadow: how deep a shadow each loose window and card casts on what
    // is under it, from 0, none, which is Kadunce's own, to 1, the deepest.
    double shadow = 0.0;
    // PulledOutTab: where a tab pulled out of its window by touch or mouse
    // settles when let go where nothing else takes it: "pane" beside the
    // window it came from, Kadunce's own; "stack" in front of it as a Stack;
    // "none" not carried at all, opened as any new window is.
    enum class PulledOut { Pane, Stack, None };
    PulledOut pulledOutTab = PulledOut::Pane;

    [[nodiscard]] double stackPauseScale() const { return double(stackPauseMs) / DefaultStackPauseMs; }
    bool operator==(const CardTuning &) const = default;
};

inline CardTuning &cardTuningStore()
{
    static CardTuning tuning;
    return tuning;
}
[[nodiscard]] inline const CardTuning &cardTuning() { return cardTuningStore(); }
inline void setCardTuning(const CardTuning &tuning) { cardTuningStore() = tuning; }

// The shadow a card casts at a depth from 0 to 1, in logical pixels: how far
// it softens, how far it falls below the card, and how dark it is where it
// meets the card's edge. At 0 there is none.
struct CardShadowShape {
    double blur = 0.0;
    double offset = 0.0;
    double opacity = 0.0;
    [[nodiscard]] bool cast() const { return opacity > 0.0; }
    // How far past the card the shadow reaches on each side, below the most.
    [[nodiscard]] double reachAbove() const { return std::max(0.0, blur - offset); }
    [[nodiscard]] double reachSides() const { return blur; }
    [[nodiscard]] double reachBelow() const { return blur + offset; }
};
[[nodiscard]] inline CardShadowShape cardShadowShape(double depth)
{
    const double d = std::clamp(depth, 0.0, 1.0);
    if (d <= 0.0) return {};
    return {6.0 + 30.0 * d, 2.0 + 6.0 * d, 0.10 + 0.40 * d};
}

// The space between Spread's cards as a share of the work area's width, for a
// peek from 0 to 1: the wider the peek, the narrower the space, so more of
// each neighbour shows beside the centre card without the card itself
// changing size. At 0.5 it is Kadunce's own 0.056.
[[nodiscard]] inline double spreadGutterShare(double peek)
{
    constexpr double Narrowest = 0.12;
    constexpr double Own = 0.056;
    constexpr double Widest = 0.02;
    const double p = std::clamp(peek, 0.0, 1.0);
    return p <= 0.5 ? Narrowest + (Own - Narrowest) * (p / 0.5)
                    : Own + (Widest - Own) * ((p - 0.5) / 0.5);
}
}
