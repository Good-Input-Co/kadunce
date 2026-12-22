/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "BoardLayout.h"

namespace Kadunce::Board
{
// How a window on the Board is drawn from where the camera stands.
enum class Tier {
    Live, // at its real size in its place, taking input as usual
    Picture, // its window kept at a usable size, drawn smaller into its place
    Icon, // too small to read on screen: its app's icon in its place
    Parked, // outside the camera's view, kept off every display
};

struct Shown {
    WindowId window = NoWindow;
    Tier tier = Tier::Parked;
    // Where it is drawn on the display.
    QRectF screen;
    // The size the window itself is given. A live window fills its place; a
    // picture or icon keeps its place's shape at no less than its minimum.
    QSizeF size;
};

// What the camera shows, so Back can return to it exactly.
struct Framing {
    // The node framed, or NoNode for the whole Board.
    NodeId framed = NoNode;
    // A window framed on its own at the display's full size.
    WindowId alone = NoWindow;
    friend bool operator==(const Framing &, const Framing &) = default;
};

// Below this size on screen a window shows as its app's icon.
inline constexpr QSizeF IconBelow(160.0, 100.0);

// The camera over one Board. It moves; the windows on the Board do not.
class Camera
{
public:
    [[nodiscard]] Framing view() const { return m_view; }

    // Frames a node: a place, a nest, or NoNode for the whole Board.
    void frame(NodeId node) { go(Framing{node, NoWindow}); }
    // Frames one window on its own at the display's full size.
    void frameAlone(WindowId window) { go(Framing{NoNode, window}); }
    void frameAll() { go(Framing{}); }

    // One step out: the framed node's nest, then the whole Board.
    bool zoomOut(const Layout &layout)
    {
        const Framing now = current(layout);
        if (now.alone != NoWindow) {
            go(Framing{layout.placeOf(now.alone), NoWindow});
            return true;
        }
        if (now.framed == NoNode) return false;
        // The root's nest is the whole Board.
        const NodeId parent = layout.node(now.framed)->parent;
        go(Framing{parent == layout.root() ? NoNode : parent, NoWindow});
        return true;
    }

    // One step in toward `screenPoint`: the child of the framed node that
    // lies under it.
    bool zoomIn(const Layout &layout, QPointF screenPoint)
    {
        const Framing now = current(layout);
        if (now.alone != NoWindow || layout.isEmpty()) return false;
        const NodeId from = now.framed == NoNode ? layout.root() : now.framed;
        const QPointF onBoard = toBoard(layout, screenPoint);
        const NodeId deepest = layout.nodeAt(onBoard, from);
        if (deepest == NoNode || deepest == now.framed) return false;
        // Walk up from the deepest node to the child of `from` above it.
        NodeId step = deepest;
        while (layout.node(step)->parent != from && layout.node(step)->parent != NoNode) step = layout.node(step)->parent;
        if (step == from) return false;
        go(Framing{step, NoWindow});
        return true;
    }

    // Back and Forward pass over views that now show the same as this one,
    // such as one of a nest that has since left the Board.
    bool back(const Layout &layout) { return travel(layout, m_back, m_forward); }
    bool forward(const Layout &layout) { return travel(layout, m_forward, m_back); }

    // The part of the Board on screen, in Board coordinates: the framed
    // node's rectangle grown to the display's shape, centred on it.
    [[nodiscard]] QRectF visible(const Layout &layout) const
    {
        const Framing now = current(layout);
        const QRectF area = layout.area();
        if (now.alone != NoWindow) return area;
        const QRectF target = now.framed == NoNode ? area : layout.rectOf(now.framed);
        if (target.isEmpty() || area.isEmpty()) return area;
        const double aspect = area.width() / area.height();
        QSizeF size = target.size();
        if (size.width() / size.height() < aspect) size.setWidth(size.height() * aspect);
        else size.setHeight(size.width() / aspect);
        QRectF out(QPointF(), size);
        out.moveCenter(target.center());
        return out;
    }
    [[nodiscard]] double scale(const Layout &layout) const
    {
        const QRectF v = visible(layout);
        return v.width() > 0.0 ? layout.area().width() / v.width() : 1.0;
    }
    [[nodiscard]] QRectF toScreen(const Layout &layout, QRectF onBoard) const
    {
        const QRectF v = visible(layout);
        const double s = scale(layout);
        const QPointF origin = layout.area().topLeft();
        return QRectF(origin + (onBoard.topLeft() - v.topLeft()) * s, onBoard.size() * s);
    }
    [[nodiscard]] QPointF toBoard(const Layout &layout, QPointF onScreen) const
    {
        const QRectF v = visible(layout);
        return v.topLeft() + (onScreen - layout.area().topLeft()) / scale(layout);
    }

    // How every window on the Board is drawn from here.
    [[nodiscard]] QList<Shown> shown(const Layout &layout, QSizeF iconBelow = IconBelow) const
    {
        QList<Shown> out;
        const Framing now = current(layout);
        const QRectF area = layout.area();
        const QRectF seenPart = visible(layout);
        const double s = seenPart.width() > 0.0 ? area.width() / seenPart.width() : 1.0;
        const double inset = layout.gap() / 2.0;
        for (const Slot &slot : layout.placed()) {
            Shown shown;
            shown.window = slot.window;
            if (now.alone != NoWindow && slot.window != now.alone) {
                shown.tier = Tier::Parked;
                shown.size = slot.rect.size().expandedTo(slot.minimum);
                out.append(shown);
                continue;
            }
            shown.screen = now.alone != NoWindow ? area.adjusted(inset, inset, -inset, -inset)
                                                 : QRectF(area.topLeft() + (slot.rect.topLeft() - seenPart.topLeft()) * s, slot.rect.size() * s);
            const QSizeF seen = shown.screen.size();
            if (!shown.screen.intersects(area)) {
                shown.tier = Tier::Parked;
                shown.size = seen.expandedTo(slot.minimum);
            } else if (now.alone == NoWindow && (seen.width() < iconBelow.width() || seen.height() < iconBelow.height())) {
                shown.tier = Tier::Icon;
                shown.size = keepShape(seen, slot.minimum);
            } else if (seen.width() >= slot.minimum.width() && seen.height() >= slot.minimum.height()) {
                shown.tier = Tier::Live;
                shown.size = QSizeF(std::floor(seen.width()), std::floor(seen.height())).expandedTo(slot.minimum);
            } else {
                shown.tier = Tier::Picture;
                shown.size = keepShape(seen, slot.minimum);
            }
            out.append(shown);
        }
        return out;
    }

    // A window's size at its place's shape, whole pixels, no smaller than
    // its minimum either way.
    static QSizeF keepShape(QSizeF seen, QSizeF minimum)
    {
        const double grow = std::max(seen.width() > 0.0 ? minimum.width() / seen.width() : 1.0,
                                     seen.height() > 0.0 ? minimum.height() / seen.height() : 1.0);
        const QSizeF size = seen * std::max(1.0, grow);
        return QSizeF(std::ceil(size.width()), std::ceil(size.height())).expandedTo(minimum);
    }

private:
    static constexpr qsizetype HistoryLength = 100;

    // The view as the Board stands now: a framed node that folded or left
    // reads as the node standing in its place, a window framed alone that
    // left as the whole Board.
    [[nodiscard]] Framing current(const Layout &layout) const { return resolved(layout, m_view); }
    static Framing resolved(const Layout &layout, Framing v)
    {
        if (v.alone != NoWindow && !layout.contains(v.alone)) v.alone = NoWindow;
        if (v.framed != NoNode) v.framed = layout.resolve(v.framed);
        if (v.framed == layout.root()) v.framed = NoNode;
        return v;
    }
    void go(Framing next)
    {
        if (next == m_view) return;
        m_back.append(m_view);
        if (m_back.size() > HistoryLength) m_back.removeFirst();
        m_forward.clear();
        m_view = next;
    }
    bool travel(const Layout &layout, QList<Framing> &from, QList<Framing> &to)
    {
        const Framing here = current(layout);
        while (!from.isEmpty()) {
            const Framing next = from.takeLast();
            if (resolved(layout, next) == here) continue;
            to.append(m_view);
            m_view = next;
            return true;
        }
        return false;
    }

    Framing m_view;
    QList<Framing> m_back;
    QList<Framing> m_forward;
};
}
