/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "BoardView.h"

#include <algorithm>
#include <cmath>

namespace Kadunce::Board
{
// A Board display's Spread: the Board itself, pulled back. Every window keeps
// its place and its shape, drawn smaller, and nothing is laid out again. It
// opens on the whole Board while that is still readable, else around where
// the display stood; from there it zooms about a point and slides along.
class Spread
{
public:
    // The largest it draws the Board, so a short one still reads as pulled back.
    static constexpr double Widest = 0.72;
    // Drawn whole only down to here as it opens; a longer Board opens at Near.
    static constexpr double Readable = 0.38;
    static constexpr double Near = 0.6;
    // As far out as it zooms: a longer Board slides instead of shrinking on.
    static constexpr double Farthest = 0.22;
    static constexpr double Closest = 0.9;
    // Below this a window's words cannot be read: its card shows its app.
    static constexpr double NamesBelow = 0.36;

    // The window the keys act on, and whether they have been used to move it.
    WindowId selected = NoWindow;
    bool byKeys = false;

    void open(const Layout &layout, const View &view)
    {
        const double fit = whole(layout);
        m_scale = fit >= Readable ? fit : Near;
        m_centre = view.shown(layout).center().x();
        settle(layout);
    }

    [[nodiscard]] double scale() const { return m_scale; }
    [[nodiscard]] bool showsNames() const { return m_scale < NamesBelow; }

    // The scale that shows the whole Board, margins and all.
    [[nodiscard]] static double whole(const Layout &layout)
    {
        const QRectF area = layout.area();
        const double board = layout.bounds().width();
        if (area.isEmpty() || board <= 0.0) return Widest;
        return std::min(Widest, (area.width() - 2.0 * margin(layout)) / board);
    }

    [[nodiscard]] QRectF toScreen(const Layout &layout, const QRectF &onBoard) const
    {
        const QPointF middle = layout.area().center();
        return QRectF(QPointF(middle.x() + (onBoard.x() - m_centre) * m_scale,
                              middle.y() + (onBoard.y() - middle.y()) * m_scale),
                      onBoard.size() * m_scale);
    }
    // Where a window is drawn: its place, a little smaller where the pulled
    // back gap would be too thin to tell two cards apart. Its shape stays.
    [[nodiscard]] QRectF cardAt(const Layout &layout, const QRectF &onBoard) const
    {
        const QRectF place = toScreen(layout, onBoard);
        const double thin = layout.gap() * std::min(1.0, m_scale / Readable) - layout.gap() * m_scale;
        if (thin <= 0.0 || place.width() <= thin || place.height() <= thin) return place;
        const double share = std::min((place.width() - thin) / place.width(), (place.height() - thin) / place.height());
        return QRectF(place.center() - QPointF(place.width(), place.height()) * share / 2.0, place.size() * share);
    }
    [[nodiscard]] QPointF toBoard(const Layout &layout, QPointF onScreen) const
    {
        const QPointF middle = layout.area().center();
        return QPointF(m_centre + (onScreen.x() - middle.x()) / m_scale,
                       middle.y() + (onScreen.y() - middle.y()) / m_scale);
    }

    // Zooms by `factor`, what lies under `about` staying under it.
    bool zoom(const Layout &layout, double factor, QPointF about)
    {
        if (!(factor > 0.0)) return false;
        const QPointF held = toBoard(layout, about);
        const double was = m_scale;
        m_scale = std::clamp(m_scale * factor, std::max(whole(layout), Farthest), Closest);
        m_centre = held.x() - (about.x() - layout.area().center().x()) / m_scale;
        settle(layout);
        return std::abs(m_scale - was) > 1e-6;
    }

    // Slides the Board by `distance` on screen; positive moves it right.
    bool slide(const Layout &layout, double distance)
    {
        const double was = m_centre;
        m_centre -= distance / m_scale;
        settle(layout);
        return std::abs(m_centre - was) > 0.01;
    }

    // Slides to the next book on that side: each stands at the display's
    // middle in turn, or as near it as the Board's ends let it.
    bool turn(const Layout &layout, int direction)
    {
        const double was = m_centre;
        double best = was;
        const auto all = layout.rects();
        for (NodeId column : layout.columns()) {
            Spread there = *this;
            there.m_centre = all.value(column).center().x();
            there.settle(layout);
            const double at = there.m_centre;
            if ((at - was) * direction > 0.5 && (best == was || std::abs(at - was) < std::abs(best - was))) best = at;
        }
        m_centre = best;
        return best != was;
    }

    // While a card is in the hand the rest are a row of their own (see
    // BoardHand), which may stand with either end at the display's middle.
    [[nodiscard]] Spread shifted(double along) const
    {
        Spread other = *this;
        other.m_centre += along;
        return other;
    }
    [[nodiscard]] double centre() const { return m_centre; }
    void stand(const QRectF &row, double centre)
    {
        m_centre = row.isEmpty() ? centre : std::clamp(centre, row.left(), row.right());
    }
    // To that scale, what lies under `about` staying under it.
    void zoomTo(const Layout &layout, double scale, QPointF about)
    {
        const double held = toBoard(layout, about).x();
        m_scale = std::clamp(scale, Farthest, Closest);
        m_centre = held - (about.x() - layout.area().center().x()) / m_scale;
    }

    // Slides just far enough to show a window's whole place.
    bool reveal(const Layout &layout, WindowId window)
    {
        const NodeId place = layout.placeOf(window);
        if (place == NoNode) return false;
        const QRectF drawn = toScreen(layout, layout.rectOf(place));
        const QRectF area = layout.area();
        const double edge = margin(layout);
        if (drawn.left() < area.left() + edge) return slide(layout, area.left() + edge - drawn.left());
        if (drawn.right() > area.right() - edge) return slide(layout, area.right() - edge - drawn.right());
        return false;
    }

    // The window under a point on screen.
    [[nodiscard]] WindowId at(const Layout &layout, QPointF onScreen) const
    {
        for (const Slot &slot : layout.placed())
            if (toScreen(layout, slot.rect).contains(onScreen)) return slot.window;
        return NoWindow;
    }

    // The keys go to the neighbour on that side, or stay.
    bool step(const Layout &layout, Side side)
    {
        byKeys = true;
        if (!layout.contains(selected)) {
            const QList<WindowId> all = layout.windows();
            selected = all.isEmpty() ? NoWindow : all.first();
            return selected != NoWindow;
        }
        const WindowId next = layout.neighbour(selected, side);
        if (next == NoWindow) return false;
        selected = next;
        (void)reveal(layout, next);
        return true;
    }

    // After the Board changed: the view keeps on it.
    void settle(const Layout &layout)
    {
        const QRectF area = layout.area();
        const QRectF board = layout.bounds();
        if (area.isEmpty() || board.isEmpty()) {
            m_centre = area.center().x();
            return;
        }
        const double half = (area.width() / 2.0 - margin(layout)) / m_scale;
        const double first = board.left() + half;
        const double last = board.right() - half;
        m_centre = first >= last ? board.center().x() : std::clamp(m_centre, first, last);
    }

private:
    // Kept clear at each end, so the last card never meets the display's edge.
    [[nodiscard]] static double margin(const Layout &layout) { return layout.area().width() * 0.03; }

    double m_scale = 1.0;
    // The place along the Board drawn at the display's middle.
    double m_centre = 0.0;
};

// A Stack in Spread is one card stepped back inside its place: its front card
// gives a narrow edge at the right to each card behind it, every one a little
// shorter than the one before. All keep the place's shape. Cards past the
// fourth stay out of sight. `out` is how far they have come, from 0 to 1.
constexpr int StackCardsShown = 4;
[[nodiscard]] inline QRectF stackCardRect(const QRectF &place, int depth, int count, double out = 1.0)
{
    const int behind = std::min(count, StackCardsShown) - 1;
    if (behind <= 0 || place.isEmpty()) return place;
    const double step = std::min(24.0, place.width() * 0.05) * out;
    const int at = std::clamp(depth, 0, behind);
    const double front = place.width() - step * behind;
    const double height = std::max(1.0, place.height() * front / place.width() - 10.0 * at * out);
    const double width = place.width() * height / place.height();
    return QRectF(place.left() + front + step * at - width, place.center().y() - height / 2.0, width, height);
}
}
