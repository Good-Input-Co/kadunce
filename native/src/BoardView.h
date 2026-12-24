/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "BoardCamera.h"
#include "BoardLayout.h"

#include <QList>
#include <QPair>
#include <QRectF>
#include <QSizeF>

#include <algorithm>
#include <cmath>

namespace Kadunce::Board
{
// How large a card whose place changes size is drawn: `box` is as far as its
// place has come, `window` the size its window has, `asked` the size it goes to.
// Where the window is already that small, the card ends with it, or the rest of
// its box would stand beside it empty; one still to grow keeps its whole box.
[[nodiscard]] inline QSizeF cardEnds(QSizeF box, QSizeF window, QSizeF asked)
{
    constexpr double Reached = 1.5;
    if (window.width() >= asked.width() - Reached) box.setWidth(std::min(box.width(), window.width()));
    if (window.height() >= asked.height() - Reached) box.setHeight(std::min(box.height(), window.height()));
    return box;
}

// Where a card is as it goes from one place to another, `t` of the way, while
// its window has yet to draw a larger size: it moves and narrows as any card
// does, but gets no wider or higher than its window, `own`: one let go smaller
// than that comes to it on the way. Where the new place only reaches further
// out from the old one, a card that `stays` keeps where it is.
[[nodiscard]] inline QRectF beforeItGrows(const QRectF &from, const QRectF &to, double t, bool stays, QSizeF own = {})
{
    constexpr double Same = 1.5;
    const auto axis = [t, stays](double at, double length, double toAt, double toLength, double most) {
        const bool grows = toLength > length + Same;
        const bool around = toAt <= at + Same && toAt + toLength >= at + length - Same;
        return QPair<double, double>(grows && around && stays ? at : at + (toAt - at) * t, length + ((grows ? std::clamp(most, length, toLength) : toLength) - length) * t);
    };
    const auto [x, width] = axis(from.x(), from.width(), to.x(), to.width(), own.width());
    const auto [y, height] = axis(from.y(), from.height(), to.y(), to.height(), own.height());
    return QRectF(x, y, width, height);
}
[[nodiscard]] inline bool grows(QSizeF from, QSizeF to)
{
    return to.width() > from.width() + 1.5 || to.height() > from.height() + 1.5;
}

// Which part of a Board its display shows. A Board wider than its display is
// seen one screenful at a time, and the view moves along it; the windows never
// move for it. The view only ever rests where it shows whole columns, or at the
// Board's start or end. Where every view is whole (BoardBooks.h), it turns by one
// book, and only ever rests on books that fill it.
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
            // Whole on the display, but the view cuts another book since the
            // books changed: it goes on to where it may rest.
            if (!layout.books() || !m_here.isEmpty()) return false;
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

    // Shows a window just set beside `target`: from where the view stood, still
    // with that one, it moves the least that shows them both. What a place map
    // lights and what a drop leaves on screen are both told by this.
    bool land(const Layout &layout, WindowId target, WindowId window)
    {
        const double was = m_offset;
        settle(layout, target);
        (void)reveal(layout, window);
        return std::abs(m_offset - was) > Slack;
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
    // whole, it stays with the windows it showed, wherever they are now: with
    // `inUse` where that is one of them, and with the most of the rest; once
    // they are all gone, on what is now in their place.
    void settle(const Layout &layout, WindowId inUse = NoWindow)
    {
        if (const Books *books = layout.books(); books && !m_here.isEmpty()) {
            const QList<Books::Rest> rests = books->rests();
            const double width = layout.area().width();
            qsizetype best = -1, most = 0;
            for (qsizetype i = 0; i < rests.size(); ++i) {
                qsizetype held = 0;
                for (WindowId window : shownAt(*books, rests[i]))
                    if (m_here.contains(window)) held += window == inUse ? m_here.size() + 1 : 1;
                const auto away = [&](qsizetype rest) { return std::abs(rests[rest].at * width - m_offset); };
                if (held < most || held == 0 || (held == most && away(best) <= away(i))) continue;
                best = i;
                most = held;
            }
            if (best < 0) best = std::clamp<qsizetype>(m_at, 0, std::max<qsizetype>(0, rests.size() - 1));
            m_offset = rests.isEmpty() ? 0.0 : rests[best].at * width;
        }
        m_offset = clamped(layout, m_offset);
        note(layout);
    }

    // The lines a hand can take: where every view is whole, only those inside
    // the one on the display. The last book's is where the view turns.
    [[nodiscard]] QList<Divider> lines(const Layout &layout) const
    {
        QList<Divider> all = layout.dividers();
        if (!layout.books()) return all;
        const QRectF s = shown(layout);
        all.removeIf([&](const Divider &line) {
            return line.axis == Axis::Across ? line.at <= s.left() + 1.0 || line.at >= s.right() - 1.0
                                             : line.line.right() <= s.left() + 1.0 || line.line.left() >= s.right() - 1.0;
        });
        for (const Divider &edge : layout.edges())
            if (fullyShown(layout, layout.rectOf(edge.nest))) all.append(edge);
        return all;
    }
    [[nodiscard]] QList<Divider> linesAt(const Layout &layout, QPointF onBoard, double reach) const
    {
        return Layout::heldAt(lines(layout), onBoard, reach);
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
        if (const Books *books = layout.books()) {
            QList<double> rests;
            for (const Books::Rest &rest : books->rests()) rests.append(clamped(layout, rest.at * layout.area().width()));
            return rests.isEmpty() ? QList<double>{0.0} : rests;
        }
        QList<double> out{0.0, furthest(layout)};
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

    [[nodiscard]] static QList<WindowId> shownAt(const Books &books, const Books::Rest &rest)
    {
        QList<WindowId> out;
        for (const Book &book : books.views()[rest.view].books.mid(rest.book, books.most()))
            for (const Row &row : book.rows) out.append(row.window);
        return out;
    }
    // Whom the whole view on the display holds: nobody while it is slid.
    void note(const Layout &layout)
    {
        m_here.clear();
        const Books *books = layout.books();
        const double width = layout.area().width();
        if (!books || width <= 0.0) return;
        const QList<Books::Rest> rests = books->rests();
        for (qsizetype i = 0; i < rests.size(); ++i) {
            if (std::abs(rests[i].at * width - m_offset) > Slack) continue;
            m_at = i;
            m_here = shownAt(*books, rests[i]);
            return;
        }
    }

    double m_offset = 0.0;
    QList<WindowId> m_here;
    qsizetype m_at = 0;
};
}
