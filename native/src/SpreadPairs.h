/* SPDX-License-Identifier: GPL-2.0-or-later */
// CARD-LIFECYCLE.md §4 and §5: the arithmetic of a Single pair standing in
// Spread as one entry. Pure, so the tests can hold it to its word.
#pragma once

#include "BentoLayout.h"

#include <QPointF>
#include <QRectF>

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

// The third of the card the outline stands over.
[[nodiscard]] inline QRectF pairThirdRect(const QRectF &card, PairThird third)
{
    const double width = card.width() / 3.0;
    switch (third) {
    case PairThird::Left: return QRectF(card.left(), card.top(), width, card.height());
    case PairThird::Right: return QRectF(card.right() - width, card.top(), width, card.height());
    default: return {};
    }
}

} // namespace Kadunce
