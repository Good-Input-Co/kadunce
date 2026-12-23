/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "BoardCamera.h"
#include "BoardLayout.h"

#include <QList>
#include <QRectF>

#include <algorithm>
#include <cmath>

namespace Kadunce::Board
{
// Which part of a Board its display shows. A Board wider than its display is
// seen one screenful at a time, and the view moves along it; the windows never
// move for it. The view only ever rests where it shows whole columns, or at the
// Board's start or end. Where every view is whole (BoardBooks.h), only on one.
class View
{
public:
    // How far along the Board the display's left edge is, in Board pixels.
    [[nodiscard]] double offset() const { return m_offset; }
    void setOffset(const Layout &layout, double offset)
    {
        m_offset = clamped(layout, offset);
        note(layout);
    }

    // The part of the Board on screen.
    [[nodiscard]] QRectF shown(const Layout &layout) const
    {
        const QRectF area = layout.area();
        return QRectF(area.left() + m_offset, area.top(), area.width(), area.height());
    }
    // Where a rectangle on the Board is on the display.
    [[nodiscard]] QRectF toScreen(QRectF onBoard) const
    {
        return onBoard.translated(-m_offset, 0.0);
    }
    [[nodiscard]] bool fullyShown(const Layout &layout, QRectF onBoard) const
    {
        const QRectF s = shown(layout);
        return onBoard.left() >= s.left() - Slack && onBoard.right() <= s.right() + Slack;
    }

    // Moves the least distance, to a resting place, that shows all of
    // `onBoard`, or its left part when it is wider than the display. A
    // rectangle already on screen moves nothing. Returns whether it moved.
    bool reveal(const Layout &layout, QRectF onBoard)
    {
        if (fullyShown(layout, onBoard)) {
            note(layout);
            return false;
        }
        const double width = layout.area().width();
        const double left = layout.area().left();
        double best = onBoard.left() - left;
        double bestDistance = -1.0;
        for (double at : restingPlaces(layout)) {
            const bool covers = onBoard.left() - left >= at - Slack && onBoard.right() - left <= at + width + Slack;
            if (!covers) continue;
            const double distance = std::abs(at - m_offset);
            if (bestDistance < 0.0 || distance < bestDistance) {
                best = at;
                bestDistance = distance;
            }
        }
        const double was = m_offset;
        m_offset = clamped(layout, best);
        note(layout);
        return std::abs(m_offset - was) > Slack;
    }
    // Shows a window's place.
    bool reveal(const Layout &layout, WindowId window)
    {
        const NodeId place = layout.placeOf(window);
        return place != NoNode && reveal(layout, layout.rectOf(place));
    }

    // The next screenful: the first column not wholly shown on the right is
    // brought into view. Returns false at the Board's end.
    bool next(const Layout &layout)
    {
        const auto all = layout.rects();
        const QRectF s = shown(layout);
        for (NodeId column : layout.columns()) {
            const QRectF r = all.value(column);
            if (r.right() > s.right() + Slack) return reveal(layout, r);
        }
        return false;
    }
    // The previous screenful: the last column not wholly shown on the left.
    bool previous(const Layout &layout)
    {
        const auto all = layout.rects();
        const QRectF s = shown(layout);
        const QList<NodeId> columns = layout.columns();
        for (auto it = columns.crbegin(); it != columns.crend(); ++it) {
            const QRectF r = all.value(*it);
            if (r.left() < s.left() - Slack) return reveal(layout, r);
        }
        return false;
    }

    // How every window is drawn from here, at 1:1: a place wholly on screen
    // is live, one partly on screen is a picture of its window at its place's
    // size, and one off screen is parked. A window that needs more than its
    // place gives is a picture too, scaled evenly.
    [[nodiscard]] QList<Shown> drawn(const Layout &layout) const
    {
        QList<Shown> out;
        const QRectF area = layout.area();
        for (const Slot &slot : layout.placed()) {
            Shown s;
            s.window = slot.window;
            s.screen = toScreen(slot.rect);
            const QSizeF size(std::floor(slot.rect.width()), std::floor(slot.rect.height()));
            s.size = size.expandedTo(slot.minimum);
            if (!s.screen.intersects(area.adjusted(Slack, Slack, -Slack, -Slack))) s.tier = Tier::Parked;
            else if (!fullyShown(layout, slot.rect)) s.tier = Tier::Picture;
            else if (size.width() + 1.0 >= slot.minimum.width() && size.height() + 1.0 >= slot.minimum.height()) s.tier = Tier::Live;
            else if (layout.books() && slot.rect.width() + layout.gap() + 1.0 >= area.width() && slot.rect.height() + layout.gap() + 1.0 >= area.height()) {
                // An app too big for the whole display is used at its real
                // size, from the top left. A picture of it could not be.
                s.tier = Tier::Live;
                s.screen.setSize(s.size);
            } else {
                s.tier = Tier::Picture;
                s.size = Camera::keepShape(slot.rect.size(), slot.minimum);
            }
            out.append(s);
        }
        return out;
    }

    // After the Board changed: the view keeps within it. Where every view is
    // whole, it stays with the windows it showed, wherever they are now, and
    // with `inUse` where that is one of them; once they are all gone, on the
    // view now in their place.
    void settle(const Layout &layout, WindowId inUse = NoWindow)
    {
        if (layout.books() && !m_here.isEmpty()) {
            qsizetype view = m_here.contains(inUse) ? layout.viewOf(inUse) : -1;
            for (qsizetype i = 0; view < 0 && i < m_here.size(); ++i) view = layout.viewOf(m_here[i]);
            if (view < 0) view = m_at;
            m_offset = double(view) * layout.area().width();
        }
        m_offset = clamped(layout, m_offset);
        note(layout);
    }

    // After its columns changed width: the nearest place a column begins at.
    void rest(const Layout &layout)
    {
        const QList<double> places = restingPlaces(layout);
        const double was = m_offset;
        m_offset = *std::min_element(places.cbegin(), places.cend(),
                                     [was](double a, double b) { return std::abs(a - was) < std::abs(b - was); });
        note(layout);
    }

    // Where the view may rest: each column's left edge, the Board's start
    // and its last screenful.
    [[nodiscard]] QList<double> restingPlaces(const Layout &layout) const
    {
        const auto all = layout.rects();
        const double left = layout.area().left();
        QList<double> out{0.0, furthest(layout)};
        if (const Books *books = layout.books()) {
            for (qsizetype view = 1; view + 1 < books->views().size(); ++view) out.append(double(view) * layout.area().width());
            std::sort(out.begin(), out.end());
            return out;
        }
        for (NodeId column : layout.columns()) out.append(all.value(column).left() - left);
        for (double &at : out) at = clamped(layout, at);
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end(), [](double a, double b) { return std::abs(a - b) <= Slack; }), out.end());
        return out;
    }

private:
    static constexpr double Slack = 0.5;

    [[nodiscard]] static double furthest(const Layout &layout)
    {
        return std::max(0.0, layout.bounds().width() - layout.area().width());
    }
    [[nodiscard]] static double clamped(const Layout &layout, double offset)
    {
        return std::clamp(offset, 0.0, furthest(layout));
    }

    // Whom the whole view on the display holds: nobody while it is slid.
    void note(const Layout &layout)
    {
        m_here.clear();
        const double width = layout.area().width();
        if (!layout.books() || width <= 0.0) return;
        m_at = qsizetype(std::round(m_offset / width));
        if (std::abs(double(m_at) * width - m_offset) > Slack || m_at >= layout.books()->views().size()) return;
        for (const Book &book : layout.books()->views()[m_at].books)
            for (const Row &row : book.rows) m_here.append(row.window);
    }

    double m_offset = 0.0;
    QList<WindowId> m_here;
    qsizetype m_at = 0;
};
}
