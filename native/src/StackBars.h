/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <QPointF>
#include <QRectF>

#include <algorithm>
#include <cmath>
#include <optional>

namespace Kadunce::Board
{
// A Stack in Spread, inside its one place: the front card, and over it the
// title bar of each card behind, up to four in all. Each card behind stands a
// bar higher and a little narrower, and every one reaches the place's end,
// where the ones before cover it. `start` is the first one shown, counted from
// the front; `out` is how far they have come as Spread opens, from 0 to 1.
struct StackBars
{
    static constexpr int Shown = 4;
    static constexpr double Highest = 30.0;
    static constexpr double HighestShare = 0.1;
    static constexpr double Narrower = 0.01;

    QRectF place;
    int size = 1;
    int start = 0;
    double out = 1.0;

    [[nodiscard]] int shown() const { return std::clamp(size, 1, Shown); }
    [[nodiscard]] int last() const { return start + shown() - 1; }
    [[nodiscard]] bool shows(int index) const { return index >= start && index <= last(); }
    [[nodiscard]] static int startFor(int start, int size) { return std::clamp(start, 0, std::max(0, size - Shown)); }
    [[nodiscard]] double height() const { return size > 1 ? std::min(Highest, place.height() * HighestShare) * out : 0.0; }
    // Where the card at `index` is drawn. One out of sight stands with the
    // nearest that is not.
    [[nodiscard]] QRectF card(int index) const
    {
        const int rung = std::clamp(index - start, 0, shown() - 1);
        const double inset = place.width() * Narrower * rung * out;
        return place.adjusted(inset, (shown() - 1 - rung) * height(), -inset, 0.0);
    }
    [[nodiscard]] QRectF bar(int index) const
    {
        const QRectF box = card(index);
        return QRectF(box.topLeft(), QSizeF(box.width(), height()));
    }
    // The card whose title bar is under a point.
    [[nodiscard]] std::optional<int> at(QPointF point) const
    {
        if (height() <= 0.0) return std::nullopt;
        for (int index = start; index <= last(); ++index)
            if (bar(index).contains(point)) return index;
        return std::nullopt;
    }
    // The place among them a card let go at a point goes in at, the bars
    // standing as they do once they have made way for it (`size` counts it).
    // A hand just over the topmost is still on it.
    [[nodiscard]] std::optional<int> takes(QPointF point) const
    {
        constexpr double Over = 20.0;
        const double high = height(), down = point.y() - place.top();
        if (high <= 0.0 || point.x() < place.left() || point.x() > place.right() || down < -Over || down >= shown() * high) return std::nullopt;
        return last() - int(std::max(0.0, down) / high);
    }
};
}
