/* SPDX-License-Identifier: GPL-2.0-or-later */
// CARD-LIFECYCLE.md §4 and §5: the arithmetic of a Single pair standing in
// Spread as one entry. Pure, so the tests can hold it to its word.
#pragma once

#include "BentoLayout.h"

#include <QPointF>
#include <QRectF>

#include <algorithm>
#include <cmath>
#include <vector>

namespace Kadunce
{

// A pane's share of the entry's place, with the line between the panes kept
// at `seam` on each side of it and the outer edges left where they are.
[[nodiscard]] inline QRectF pairPaneRect(const QRectF &place, const BentoRect &share, double seam = 3.0)
{
    double left = place.x() + share.x * place.width();
    double top = place.y() + share.y * place.height();
    double right = left + share.width * place.width();
    double bottom = top + share.height * place.height();
    constexpr double Edge = 1e-3;
    if (share.x > Edge) left += seam;
    if (share.x + share.width < 1.0 - Edge) right -= seam;
    if (share.y > Edge) top += seam;
    if (share.y + share.height < 1.0 - Edge) bottom -= seam;
    return QRectF(left, top, std::max(0.0, right - left), std::max(0.0, bottom - top));
}

// A half holding a Stack steps back inside its pane: its front card gives a
// narrow edge at the right to each card behind it, every one a little lower
// and shorter than the one before. Cards past the fourth stay out of sight.
constexpr int PairStackShown = 4;
[[nodiscard]] inline QRectF pairStackRect(const QRectF &pane, int depth, int count)
{
    const int behind = std::min(count, PairStackShown) - 1;
    if (behind <= 0) return pane;
    const double step = std::min(16.0, pane.width() * 0.05);
    const int at = std::clamp(depth, 0, behind);
    return QRectF(pane.x() + step * at, pane.y() + 5.0 * at, std::max(0.0, pane.width() - step * behind),
                  std::max(0.0, pane.height() - 10.0 * at));
}

// Which pane of a pair's entry a point is over, by the panes' drawn rects;
// -1 over the line between them or off the entry.
[[nodiscard]] inline int pairPaneAt(const QPointF &point, const std::vector<QRectF> &panes)
{
    for (std::size_t i = 0; i < panes.size(); ++i)
        if (panes[i].contains(point)) return int(i);
    return -1;
}

// §5: a lone card carried onto another lone card's entry pairs on the side
// whose third it is over, and joins its Stack over the middle third.
enum class PairThird { Left, Middle, Right, Off };

[[nodiscard]] inline PairThird pairThirdAt(double x, const QRectF &card)
{
    if (card.width() <= 0.0 || x < card.left() || x > card.right()) return PairThird::Off;
    const double at = (x - card.left()) / card.width();
    return at < 1.0 / 3.0 ? PairThird::Left : at > 2.0 / 3.0 ? PairThird::Right : PairThird::Middle;
}

// Where the pane the held card would take stands in the card it pairs with:
// the third on its side, as the pair would show it.
[[nodiscard]] inline QRectF pairThirdRect(const QRectF &card, PairThird third)
{
    if (third != PairThird::Left && third != PairThird::Right) return {};
    return pairPaneRect(card, BentoRect{third == PairThird::Right ? 2.0 / 3.0 : 0.0, 0.0, 1.0 / 3.0, 1.0});
}

// A card making room for that pane keeps its scale: moved off a pane at its
// left by `shift`, its picture is cut at `right`, never squeezed.
struct CardInRoom {
    double shift = 0.0;
    double left = 0.0;
    double right = 0.0;
};

// `drawn` is the card in its place `slot`; `room` how much it has given, from
// nothing at 0 to all of it at 1 for a pane at its right and -1 at its left.
[[nodiscard]] inline CardInRoom cardInRoom(const QRectF &slot, const QRectF &drawn, double room, double seam = 3.0)
{
    const double gives = std::min(std::abs(room), 1.0) * (slot.width() / 3.0 + seam);
    if (room > 0.0) return {0.0, drawn.left(), std::max(drawn.left(), std::min(drawn.right(), slot.right() - gives))};
    const double shift = room < 0.0 ? std::max(0.0, slot.left() + gives - drawn.left()) : 0.0;
    return {shift, drawn.left() + shift, std::max(drawn.left() + shift, drawn.right())};
}

} // namespace Kadunce
