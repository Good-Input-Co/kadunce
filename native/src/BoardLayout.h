/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "BoardBooks.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QRectF>
#include <QSet>
#include <QSizeF>
#include <QString>

#include <algorithm>
#include <cmath>
#include <optional>

namespace Kadunce::Board
{
// A Board is one display's arrangement on one workspace: a tree whose leaves
// are places, each holding one window, and whose inner nodes are nests that
// set their children side by side or one above another. The Board says where
// windows go and owns none of them. It never removes a window to make room:
// every place keeps its share whatever its window's minimum size, and a
// window whose place is smaller than its minimum is drawn smaller than it is
// (BoardCamera.h), so no arrival or minimum ever moves a neighbour.
//
// The Board can be wider than its display. A window splits the window in use
// only while both halves keep a useful size; otherwise the Board grows a new
// column to the right, so no arrival ever makes an existing window smaller.
// The display then shows part of the Board (BoardView.h).

using NodeId = int;

inline constexpr NodeId NoNode = -1;

enum class Axis {
    Across, // children side by side, left to right
    Down, // children one above another, top to bottom
};

// A side of a place or nest, where a window can be set beside it.
enum class Side {
    Left,
    Right,
    Above,
    Below,
};

inline Axis axisOf(Side side)
{
    return side == Side::Left || side == Side::Right ? Axis::Across : Axis::Down;
}
inline bool comesAfter(Side side)
{
    return side == Side::Right || side == Side::Below;
}

struct Node {
    NodeId id = NoNode;
    NodeId parent = NoNode;
    // A place holds a window; a nest holds children.
    bool isPlace = true;
    // Place: the window, or NoWindow while a restored place waits for it.
    WindowId window = NoWindow;
    QSizeF minimum;
    QString app;
    QString title;
    // Which window that is while this session lasts, or nothing.
    QString self;
    // Nest.
    Axis axis = Axis::Across;
    QList<NodeId> children;
    // Each child's share of the nest along its axis; they add up to 1.
    QList<double> weights;
};

// A window arriving on the Board: its smallest usable size, and what a
// restored Board recognises it by.
struct Arrival {
    WindowId window = NoWindow;
    QSizeF minimum;
    QString app;
    QString title;
    // The window itself, while this session lasts.
    QString self = QString();
};

// The line between two neighbouring children of a nest, which can be dragged
// to give one more of their shared space and the other less.
struct Divider {
    NodeId nest = NoNode;
    // The line lies after the child at this index.
    qsizetype after = 0;
    Axis axis = Axis::Across;
    // Along the nest's axis: where the line is, and how far it may go.
    double at = 0.0;
    double least = 0.0;
    double most = 0.0;
    // The line itself, for hit testing and drawing.
    QRectF line;
    // Where a press takes it, for an edge of a window alone in its view: the
    // room outside it. `nest` is then its place, and `after` below none.
    QRectF hit = QRectF();
    [[nodiscard]] bool isEdge() const { return after < 0; }
    [[nodiscard]] Side edge() const { return Side(-1 - after); }
};

// Where a window's place lies on the Board, in the Board's own coordinates,
// which are the display's work area when the camera frames the whole Board.
struct Slot {
    WindowId window = NoWindow;
    NodeId place = NoNode;
    QRectF rect;
    QSizeF minimum;
};

class Layout
{
public:
    explicit Layout(QRectF area = QRectF(), double gap = 10.0)
        : m_area(area)
        , m_gap(gap)
    {
    }

    void setArea(QRectF area)
    {
        const bool resized = m_area.size() != area.size() || m_gap != m_booksGap;
        m_area = area;
        if (m_books && resized && !area.isEmpty()) measureBooks();
    }
    void setGap(double gap) { m_gap = gap; }
    // Every view of the Board is whole, `most` books wide at the most
    // (BoardBooks.h). The books then say where every place is, and the tree
    // below is made from them.
    void setBooks(int most)
    {
        if (m_books && m_most == most) return;
        const bool first = !m_books;
        m_most = most;
        if (first) {
            m_books = Books(m_area.size(), m_gap, most);
            m_books->setOpens(m_opens);
            m_books->setSizesAlone(m_sizesAlone);
            m_dealt = isEmpty();
        }
        if (!m_area.isEmpty()) measureBooks();
    }
    void setOpens(Books::Opens opens)
    {
        m_opens = opens;
        if (m_books) m_books->setOpens(opens);
    }
    // Whether a window alone in its view has edges to pull (BoardBooks.h).
    void setSizesAlone(bool sizes)
    {
        m_sizesAlone = sizes;
        if (m_books) m_books->setSizesAlone(sizes);
    }
    bool widen(WindowId window, double share) { return m_books && byHand(m_books->widen(window, share)); }
    // Stands a window alone in its view there, or takes it one step by key.
    bool standAlone(WindowId window, const Stand &stand) { return m_books && byHand(m_books->standAlone(window, stand)); }
    bool stepAlone(WindowId window, Side side)
    {
        const auto to = m_books ? m_books->stepped(window, axisOf(side) == Axis::Across, comesAfter(side)) : std::nullopt;
        return to && standAlone(window, *to);
    }
    [[nodiscard]] const Books *books() const { return m_books ? &*m_books : nullptr; }
    // The run of books a window is in, from the left (BoardBooks.h).
    [[nodiscard]] qsizetype viewOf(WindowId window) const
    {
        const auto at = m_books ? m_books->find(window) : std::nullopt;
        return at ? at->view : -1;
    }
    // A window it shares a view with, the nearest: one in its book, else one
    // in the book before, else after; none for one alone.
    [[nodiscard]] WindowId sharesView(WindowId window) const
    {
        const auto at = m_books ? m_books->find(window) : std::nullopt;
        if (!at) return NoWindow;
        const BookList &books = m_books->views().at(at->view).books;
        for (const qsizetype book : {at->book, at->book - 1, at->book + 1})
            for (const Row &row : book >= 0 && book < books.size() ? books[book].rows : QList<Row>())
                if (row.window != window) return row.window;
        return NoWindow;
    }
    // A window is put away, and finds its place again when it is added.
    void putAway(WindowId window)
    {
        if (!m_books) {
            (void)remove(window);
            return;
        }
        m_books->minimize(window);
        takeBooks();
    }
    // A view of its own there, unasked; and on a copy that Spread shows, those
    // put away among the rest (BoardBooks.h).
    void lay(WindowId window, qsizetype at, double width)
    {
        if (!m_books || contains(window)) return;
        m_books->lay(window, at, width);
        takeBooks();
    }
    void layAsleep(const QList<Books::Sleeper> &sleepers)
    {
        if (!m_books || sleepers.isEmpty()) return;
        m_books->layAsleep(sleepers);
        takeBooks();
    }
    // One put away will not be back.
    void forgetAway(WindowId window)
    {
        if (m_books && !contains(window)) m_books->close(window);
    }
    // By hand: at a side edge of the view `anchor` is in, or in a view of its
    // own just after that one, or before it.
    bool moveToEdge(WindowId window, WindowId anchor, Side side)
    {
        return m_books && contains(window) && axisOf(side) == Axis::Across && byHand(m_books->setAtEdge(window, anchor, comesAfter(side)));
    }
    bool moveAlone(WindowId window, WindowId anchor, Side side = Side::Right)
    {
        return m_books && contains(window) && byHand(m_books->setAlone(window, anchor, comesAfter(side)));
    }
    // Back as it stood in `before`, where nothing has moved since `after`.
    // Whoever now has the place `was` had, as a Stack that has stepped, goes
    // back in its stead.
    bool putBack(Books before, Books after, WindowId was, WindowId now)
    {
        before.put(now, was);
        after.put(now, was);
        if (!m_books || !m_books->standsAs(after)) return false;
        *m_books = before;
        return byHand(true);
    }
    bool shareAs(const QHash<WindowId, QSizeF> &sizes) { return m_books && byHand(m_books->shareAs(sizes)); }
    // One that has only just come goes where it was let go. The rest stand as
    // they did in `before`, as if it had never been anywhere else.
    template<typename Place>
    bool landFrom(const Books &before, const Arrival &arrival, Place place)
    {
        if (!m_books || before.find(arrival.window)) return place(*this);
        const Books opened = *m_books;
        *m_books = before;
        m_books->setLeast(arrival.window, arrival.minimum);
        if (place(*this)) return true;
        *m_books = opened;
        return false;
    }
    // The display's work area: the part of the Board one screen shows.
    [[nodiscard]] QRectF area() const { return m_area; }
    // The whole Board: the display's height, and at least its width.
    [[nodiscard]] QRectF bounds() const
    {
        return QRectF(m_area.topLeft(), QSizeF(std::max(m_extent, m_area.width()), m_area.height()));
    }
    // The smallest a window is split to, unless its app needs more. With
    // none set, every arrival splits whatever its minimum, and a window too
    // big for its place is drawn smaller; a display's Board sets UsefulSize.
    static constexpr QSizeF UsefulSize = QSizeF(720.0, 480.0);
    // The least a row is made by hand, unless its app needs more.
    static constexpr double LeastRow = 120.0;
    void setUseful(QSizeF useful) { m_useful = useful; }
    [[nodiscard]] QSizeF useful() const { return m_useful; }
    // The Board's columns, left to right: the root's children when it lays
    // them side by side, else the root alone.
    [[nodiscard]] QList<NodeId> columns() const
    {
        const Node *r = node(m_root);
        if (!r) return {};
        if (!r->isPlace && r->axis == Axis::Across) return r->children;
        return {m_root};
    }
    // The column a node lies in.
    [[nodiscard]] NodeId columnOf(NodeId id) const
    {
        const QList<NodeId> all = columns();
        for (int hops = 0; id != NoNode && hops < 256; ++hops) {
            if (all.contains(id)) return id;
            id = node(id) ? node(id)->parent : NoNode;
        }
        return NoNode;
    }
    [[nodiscard]] double gap() const { return m_gap; }
    [[nodiscard]] NodeId root() const { return m_root; }
    [[nodiscard]] bool isEmpty() const { return m_root == NoNode; }
    [[nodiscard]] const Node *node(NodeId id) const
    {
        const auto it = m_nodes.constFind(id);
        return it == m_nodes.cend() ? nullptr : &*it;
    }
    [[nodiscard]] NodeId placeOf(WindowId window) const
    {
        if (window == NoWindow) return NoNode;
        for (const Node &n : m_nodes) {
            if (n.isPlace && n.window == window) return n.id;
        }
        return NoNode;
    }
    [[nodiscard]] bool contains(WindowId window) const { return placeOf(window) != NoNode; }

    // Places in reading order: depth first, each nest's children in order.
    [[nodiscard]] QList<NodeId> places(NodeId from = NoNode) const
    {
        QList<NodeId> out;
        collectPlaces(from == NoNode ? m_root : from, out);
        return out;
    }
    [[nodiscard]] QList<WindowId> windows() const
    {
        QList<WindowId> out;
        for (NodeId id : places()) {
            if (const Node *n = node(id); n && n->window != NoWindow) out.append(n->window);
        }
        return out;
    }

    // A window arrives. It splits the place of `inUse` when that window is on
    // this Board; otherwise the last place under `inView` (the camera's
    // framed node), otherwise the last place on the Board. The split runs
    // along the place's longer side, and the newcomer takes the right or
    // lower half; with a useful size set, only a full-height place splits,
    // always side by side, so arrivals make halves and never quarters. No other place moves. A place a restored Board kept for
    // this window's app takes it in instead. Returns the window's place.
    NodeId add(const Arrival &arrival, WindowId inUse = NoWindow, NodeId inView = NoNode)
    {
        if (arrival.window == NoWindow) return NoNode;
        if (const NodeId existing = placeOf(arrival.window); existing != NoNode) return existing;
        if (const NodeId kept = reclaim(arrival); kept != NoNode) return kept;
        const NodeId place = newPlace(arrival);
        if (m_books) {
            m_books->setLeast(arrival.window, arrival.minimum);
            m_books->open(arrival.window, inUse);
            takeBooks();
            return placeOf(arrival.window);
        }
        if (m_root == NoNode) {
            m_root = place;
            return place;
        }
        NodeId target = placeOf(inUse);
        if (target == NoNode && inView != NoNode && m_nodes.contains(inView)) {
            const QList<NodeId> under = places(inView);
            if (!under.isEmpty()) target = under.last();
        }
        if (target == NoNode) target = places().last();
        QRectF at = rectOf(target);
        if (at.isEmpty()) at = m_area;
        const Axis axis = !m_useful.isEmpty() || at.width() >= at.height() ? Axis::Across : Axis::Down;
        const QSizeF half = axis == Axis::Across ? QSizeF(at.width() / 2.0, at.height()) : QSizeF(at.width(), at.height() / 2.0);
        // With a useful size set, an arrival never makes a quarter: it splits
        // only a place that runs the Board's full height, side by side, and
        // otherwise opens a column of its own. Quarters come only by hand.
        const bool fullHeight = at.height() + m_gap + 0.5 >= m_area.height();
        const bool halves = m_useful.isEmpty() || fullHeight;
        if (halves && fits(half, arrival.minimum) && fits(half, m_nodes[target].minimum)) {
            splitBeside(target, place, axis);
        } else {
            growAfter(columnOf(target), place, arrival.minimum, false, false, true);
        }
        return place;
    }

    // A window leaves. Its space goes to the child of its nest before it, or
    // after it when it was first, so a window that opens and closes again
    // leaves the Board as it was. A nest left with one child folds into its
    // own parent. Nothing else moves.
    bool remove(WindowId window)
    {
        const NodeId place = placeOf(window);
        if (place == NoNode) return false;
        if (m_books) {
            m_books->close(window);
            takeBooks();
            return true;
        }
        removeNode(place);
        return true;
    }

    // The width the Board last grew to, kept by a saved Board.
    [[nodiscard]] double extent() const { return m_extent; }

    // A window's title or minimum size changed; a saved Board keeps the latest.
    void update(WindowId window, const QString &title, QSizeF minimum)
    {
        const NodeId place = placeOf(window);
        if (place == NoNode) return;
        m_nodes[place].title = title;
        m_nodes[place].minimum = minimum;
        if (m_books) m_books->setLeast(window, minimum);
    }

    // The node that now stands where `id` stood: itself while it is on the
    // Board; the child a folded nest gave its place to; the nest a joining
    // nest merged into; the nest a removed node left. NoNode once nothing does.
    [[nodiscard]] NodeId resolve(NodeId id) const
    {
        for (int hops = 0; id != NoNode && !m_nodes.contains(id) && hops < 64; ++hops) id = m_movedTo.value(id, NoNode);
        return m_nodes.contains(id) ? id : NoNode;
    }

    // Places a restored Board kept for windows that have not come back.
    [[nodiscard]] QList<NodeId> waitingPlaces() const
    {
        QList<NodeId> out;
        for (NodeId id : places()) {
            if (node(id)->window == NoWindow) out.append(id);
        }
        return out;
    }
    // Gives every place still waiting to its neighbours.
    void forgetWaiting()
    {
        if (m_books) {
            for (NodeId id : waitingPlaces()) m_books->close(bookedAs(id));
            takeBooks();
            return;
        }
        for (NodeId id : waitingPlaces()) removeNode(id);
    }
    // The Board as its windows alone make it: a waiting place takes no room,
    // and those beside it share what it kept in the proportions they have.
    [[nodiscard]] Layout withoutWaiting() const
    {
        Layout out = *this;
        if (m_books) {
            out.forgetWaiting();
            return out;
        }
        for (NodeId id : waitingPlaces()) {
            const NodeId parent = out.m_nodes.value(id).parent;
            if (parent != NoNode) {
                Node &nest = out.m_nodes[parent];
                const qsizetype at = nest.children.indexOf(id);
                const double others = 1.0 - nest.weights[at];
                // A column leaving a Board wider than its display is not shared out.
                const bool column = parent == out.m_root && out.m_extent > out.m_area.width() && nest.axis == Axis::Across;
                if (!column && others > 1e-6) {
                    for (double &w : nest.weights) w /= others;
                    nest.weights[at] = 0.0;
                }
            }
            out.removeNode(id);
        }
        return out;
    }
    // Counts what a person changes by hand: a window moved or traded, a line
    // dragged. A shape kept from before no longer holds after one.
    [[nodiscard]] int changesByHand() const { return m_byHand; }

    // A node's rectangle on the Board, as `rects()` lays it out.
    [[nodiscard]] QRectF rectOf(NodeId id) const { return rects().value(id); }

    // The same with no place standing in the middle of its view: each reaches
    // the one beside it.
    [[nodiscard]] QHash<NodeId, QRectF> tiled() const
    {
        QHash<NodeId, QRectF> out;
        if (m_root != NoNode) layoutNode(m_root, bounds(), out);
        return out;
    }
    // Each node's rectangle on the Board: every nest shares its own
    // rectangle among its children by their shares.
    [[nodiscard]] QHash<NodeId, QRectF> rects() const
    {
        QHash<NodeId, QRectF> out = tiled();
        if (!m_books || !m_dealt) return out;
        // One with a view to itself, as it stands there.
        const QList<NodeId> all = columns();
        for (qsizetype i = 0; i < all.size(); ++i) {
            const auto [view, book] = bookAt(i);
            if (view < 0 || m_books->views()[view].books.size() > 1) continue;
            const auto [left, width] = m_books->standing(view, book);
            const Stand now = m_books->views()[view].books.first().asleep ? Stand{} : m_books->stand(view);
            const double height = now.size.height();
            layoutNode(all[i], QRectF(m_area.left() + (m_books->leftOf(view) + left) * m_area.width(), m_area.top() + now.y * (1.0 - height) * m_area.height(),
                                      width * m_area.width(), height * m_area.height()), out);
        }
        return out;
    }

    // Every place holding a window, at its rectangle less half a gap on each
    // side, so neighbours sit one gap apart and the Board's edge half a gap in.
    [[nodiscard]] QList<Slot> placed() const
    {
        QList<Slot> out;
        const auto all = rects();
        for (NodeId id : places()) {
            const Node *n = node(id);
            if (n->window == NoWindow) continue;
            const QRectF r = all.value(id);
            // A place thinner than the gap keeps half its own extent.
            const double dx = std::min(m_gap / 2.0, r.width() / 4.0);
            const double dy = std::min(m_gap / 2.0, r.height() / 4.0);
            out.append(Slot{n->window, id, r.adjusted(dx, dy, -dx, -dy), n->minimum});
        }
        return out;
    }

    // The deepest node under `point`, or NoNode.
    [[nodiscard]] NodeId nodeAt(QPointF point, NodeId within = NoNode) const
    {
        const auto all = rects();
        NodeId at = within == NoNode ? m_root : within;
        if (at == NoNode || !all.value(at).contains(point)) return NoNode;
        for (;;) {
            const Node *n = node(at);
            if (n->isPlace) return at;
            NodeId next = NoNode;
            for (NodeId child : n->children) {
                if (all.value(child).contains(point)) {
                    next = child;
                    break;
                }
            }
            if (next == NoNode) return at;
            at = next;
        }
    }

    // A window is set beside a node: a place, a nest, or the whole Board. It
    // leaves its own place first, which gives its space back as closing does,
    // then takes half of the node's space on the chosen side. Nothing else
    // moves. With a useful size set, the column it joins shares its space so
    // that every app in it gets the size it needs, widened where it must be.
    // Returns false, changing nothing, when one of them could not, when the
    // window isn't on the Board, the node is its own place, or it is gone.
    bool move(WindowId window, NodeId target, Side side)
    {
        const NodeId from = placeOf(window);
        if (from == NoNode || target == from || !m_nodes.contains(target)) return false;
        if (m_books) {
            const QList<NodeId> there = places(target);
            const bool after = comesAfter(side);
            const WindowId other = there.isEmpty() ? NoWindow : bookedAs(after ? there.last() : there.first());
            return byHand(axisOf(side) == Axis::Across ? m_books->setBeside(window, other, after) : m_books->setInBook(window, other, after));
        }
        if (target != m_root && isWithin(target, from)) return false;
        const Node kept = m_nodes.value(from);
        if (m_root == from) return false;
        const Layout before = *this;
        const QSet<WindowId> held = suited();
        ++m_byHand;
        removeNode(from);
        target = resolve(target);
        if (target == NoNode) target = m_root;
        Node moved = kept;
        moved.id = m_next++;
        moved.parent = NoNode;
        m_nodes.insert(moved.id, moved);
        m_movedTo.insert(from, moved.id);
        // With a useful size set, a window set at the Board's left or right
        // end opens a column of its own there, and nothing else narrows.
        if (target == m_root && !m_useful.isEmpty() && axisOf(side) == Axis::Across) {
            growAfter(columns().last(), moved.id, moved.minimum, !comesAfter(side));
            return keepsRoom(before, held, {moved.id});
        }
        // Set at the side of a place whose half would be less than a useful
        // size, it opens a column beside that one, and nothing narrows.
        const QRectF at = rectOf(target);
        if (axisOf(side) == Axis::Across && target != m_root
            && !(fits(QSizeF(at.width() / 2.0, at.height()), moved.minimum)
                 && fits(QSizeF(at.width() / 2.0, at.height()), m_nodes[target].minimum))) {
            growAfter(columnOf(target), moved.id, moved.minimum, false, !comesAfter(side));
            return keepsRoom(before, held, {moved.id});
        }
        splitBeside(target, moved.id, axisOf(side), comesAfter(side));
        return keepsRoom(before, held, {moved.id});
    }
    // A window is set beside another window's place.
    bool moveBeside(WindowId window, WindowId other, Side side)
    {
        return move(window, placeOf(other), side);
    }

    // Whether a drop there would be taken, a window not yet here included.
    [[nodiscard]] bool offers(const Arrival &window, NodeId target, Side side) const
    {
        Layout trial = *this;
        if (!trial.contains(window.window)) (void)trial.add(window);
        else trial.update(window.window, trial.node(trial.placeOf(window.window))->title, window.minimum); // as its app asks for now
        return trial.move(window.window, target, side);
    }

    // Two windows trade places; every place keeps its size, unless an app
    // needs more there: then its column makes room, as for `move`.
    bool swap(WindowId a, WindowId b)
    {
        const NodeId pa = placeOf(a);
        const NodeId pb = placeOf(b);
        if (pa == NoNode || pb == NoNode || pa == pb) return false;
        if (m_books) return byHand(m_books->swap(a, b));
        const Layout before = *this;
        const QSet<WindowId> held = suited();
        ++m_byHand;
        Node &na = m_nodes[pa];
        Node &nb = m_nodes[pb];
        std::swap(na.window, nb.window);
        std::swap(na.minimum, nb.minimum);
        std::swap(na.app, nb.app);
        std::swap(na.title, nb.title);
        std::swap(na.self, nb.self);
        return keepsRoom(before, held, {pa, pb});
    }

    // An arrival takes the very place `instead` has, which leaves the Board;
    // the place is saved as the new one's.
    void put(const Arrival &arrival, WindowId instead)
    {
        const NodeId place = placeOf(instead);
        if (place == NoNode || contains(arrival.window)) return;
        if (m_books) {
            m_books->put(arrival.window, instead);
            m_books->close(instead);
            m_books->setLeast(arrival.window, arrival.minimum);
        }
        Node &taken = m_nodes[place];
        taken.window = arrival.window;
        taken.minimum = arrival.minimum;
        taken.app = arrival.app;
        taken.title = arrival.title;
        taken.self = arrival.self;
        ++m_byHand;
    }
    // Its place stays while the window is in the hand, held by nobody.
    // Windows are numbered from 1, and never reach this.
    static constexpr WindowId Vacant = WindowId(1) << 61;
    void vacate(WindowId window)
    {
        if (const NodeId place = placeOf(window); place != NoNode) put({Vacant, node(place)->minimum, {}, {}}, window);
    }
    // Whether a window's place gives its app what it needs.
    [[nodiscard]] bool hasRoom(WindowId window) const
    {
        const NodeId place = placeOf(window);
        return place != NoNode && suits(place, rects());
    }

    // A window's app needs more than its place gives: its column makes room.
    void makeRoomFor(WindowId window)
    {
        const NodeId place = placeOf(window);
        if (m_books) {
            if (place == NoNode) return;
            m_books->makeRoomFor(window);
            takeBooks();
            return;
        }
        if (place != NoNode && !m_useful.isEmpty() && !suits(place, rects())) makeRoom(columnOf(place));
    }

    // The window whose place lies next to `window`'s on `side`: of the places
    // that touch that edge, the one sharing the most of it, the upper or left
    // one on a tie. NoWindow when that edge is the Board's.
    [[nodiscard]] WindowId neighbour(WindowId window, Side side) const
    {
        const NodeId from = placeOf(window);
        if (from == NoNode) return NoWindow;
        const auto all = tiled();
        const QRectF r = all.value(from);
        const double tolerance = 0.5;
        WindowId best = NoWindow;
        double bestShared = 0.0;
        double bestStart = 0.0;
        for (NodeId id : places()) {
            const Node *n = node(id);
            if (id == from || n->window == NoWindow) continue;
            const QRectF o = all.value(id);
            bool touches = false;
            double shared = 0.0;
            double start = 0.0;
            switch (side) {
            case Side::Left: touches = std::abs(o.right() - r.left()) < tolerance; break;
            case Side::Right: touches = std::abs(o.left() - r.right()) < tolerance; break;
            case Side::Above: touches = std::abs(o.bottom() - r.top()) < tolerance; break;
            case Side::Below: touches = std::abs(o.top() - r.bottom()) < tolerance; break;
            }
            if (!touches) continue;
            if (axisOf(side) == Axis::Across) {
                shared = std::min(o.bottom(), r.bottom()) - std::max(o.top(), r.top());
                start = o.top();
            } else {
                shared = std::min(o.right(), r.right()) - std::max(o.left(), r.left());
                start = o.left();
            }
            if (shared <= tolerance) continue;
            if (best == NoWindow || shared > bestShared + tolerance
                || (std::abs(shared - bestShared) <= tolerance && start < bestStart)) {
                best = n->window;
                bestShared = shared;
                bestStart = start;
            }
        }
        return best;
    }

    // Every line between neighbouring children, deepest last.
    [[nodiscard]] QList<Divider> dividers() const
    {
        QList<Divider> out;
        if (m_root == NoNode) return out;
        const auto all = rects();
        collectDividers(m_root, all, out);
        return out;
    }
    // The edges of every book with a view to itself, where those are pulled:
    // both sides, and of one window its top and bottom too, but for one that
    // stands at the display's own edge. Two meet at a corner, and a press
    // there takes both.
    [[nodiscard]] QList<Divider> edges() const
    {
        QList<Divider> out;
        if (!m_books || !m_dealt || !m_sizesAlone) return out;
        constexpr double Outside = 16.0;
        const auto all = rects();
        const QList<NodeId> places = columns();
        for (qsizetype i = 0; i < places.size(); ++i) {
            const Node *place = node(places[i]);
            const qsizetype view = bookAt(i).first;
            if (view < 0 || !m_books->isLone(view) || !place || (place->isPlace && place->window == NoWindow)) continue;
            const Stand now = m_books->stand(view);
            const QRectF r = all.value(place->id);
            // The window ends half a gap inside.
            const double in = m_gap / 2.0;
            const QRectF around = r.adjusted(-Outside, -Outside, Outside, Outside);
            const auto edge = [&](Side side, double at, QRectF line, QRectF hit) {
                const bool across = axisOf(side) == Axis::Across;
                if (!across && !m_books->isAlone(view)) return;
                if ((across ? now.size.width() : now.size.height()) < 1.0 && (across ? now.x : now.y) == (comesAfter(side) ? 1.0 : 0.0)) return;
                out.append(Divider{place->id, -1 - qsizetype(side), axisOf(side), at, 0.0, 0.0, line, hit});
            };
            edge(Side::Left, r.left(), QRectF(r.left(), r.top(), 0.0, r.height()), QRectF(around.topLeft(), QPointF(r.left() + in, around.bottom())));
            edge(Side::Right, r.right(), QRectF(r.right(), r.top(), 0.0, r.height()), QRectF(QPointF(r.right() - in, around.top()), around.bottomRight()));
            edge(Side::Above, r.top(), QRectF(r.left(), r.top(), r.width(), 0.0), QRectF(around.topLeft(), QPointF(around.right(), r.top() + in)));
            edge(Side::Below, r.bottom(), QRectF(r.left(), r.bottom(), r.width(), 0.0), QRectF(QPointF(around.left(), r.bottom() - in), around.bottomRight()));
        }
        return out;
    }
    // The divider under `point`, the deepest one first, within `reach` of its line.
    [[nodiscard]] std::optional<Divider> dividerAt(QPointF point, double reach) const
    {
        const QList<Divider> all = dividers();
        for (auto it = all.crbegin(); it != all.crend(); ++it) {
            if (it->line.adjusted(-reach, -reach, reach, reach).contains(point)) return *it;
        }
        return std::nullopt;
    }
    // Every divider held by a press at `point`: the nearest one, and where
    // lines between columns and rows meet, both ways.
    [[nodiscard]] QList<Divider> dividersAt(QPointF point, double reach) const { return heldAt(dividers(), point, reach); }
    [[nodiscard]] static QList<Divider> heldAt(const QList<Divider> &all, QPointF point, double reach)
    {
        const auto near = [&](const Divider &line) {
            return line.isEdge() ? line.hit.contains(point) : line.line.adjusted(-reach, -reach, reach, reach).contains(point);
        };
        const auto first = std::find_if(all.crbegin(), all.crend(), near);
        if (first == all.crend()) return {};
        QList<Divider> held{*first};
        for (const Divider &line : all) {
            const bool same = line.nest == first->nest && line.after == first->after;
            if (same || !near(line)) continue;
            // Two rows' lines on either side of a column's move together only
            // where they stand level.
            const auto level = [&](const Divider &other) { return other.axis == line.axis && std::abs(other.at - line.at) > 1.5; };
            if (std::none_of(held.cbegin(), held.cend(), level)) held.append(line);
        }
        return held;
    }
    // A divider is dragged to `position` along its nest's axis. Only the two
    // children either side of it change size; the line stops where either
    // would get thinner than its apps need, and `MinimumShare` at the least.
    // Two children already thinner than that together don't move. Returns
    // where it settled.
    double drag(const Divider &divider, double position)
    {
        if (divider.isEdge()) return dragEdge(divider, position);
        auto nest = m_nodes.find(divider.nest);
        if (nest == m_nodes.end() || nest->isPlace || divider.after + 1 >= nest->children.size()) return divider.at;
        if (m_books) return dragBooks(*nest, divider.after, position);
        const auto all = rects();
        const QRectF rect = all.value(divider.nest);
        const Divider now = dividerFor(*nest, divider.after, rect, all);
        // Two children too thin to give either any more stay as they are.
        if (now.most < now.least) return now.at;
        const double settled = std::clamp(position, now.least, now.most);
        const double total = nest->axis == Axis::Across ? rect.width() : rect.height();
        if (total <= 0.0) return now.at;
        const double moved = (settled - now.at) / total;
        ++m_byHand;
        nest->weights[divider.after] += moved;
        nest->weights[divider.after + 1] -= moved;
        return settled;
    }

    // The windows that stop a dragged line where it is while the hand is at
    // `position` past it: those as thin as their apps go on the side it
    // presses on. None while it follows the hand, or stops at a Board's own
    // least.
    [[nodiscard]] QList<WindowId> stopping(const Divider &line, double position, double past) const
    {
        if (!m_books || std::abs(position - line.at) <= past) return {};
        const bool on = position > line.at;
        const bool across = line.axis == Axis::Across;
        if (line.isEdge()) {
            const qsizetype column = columns().indexOf(line.nest);
            const qsizetype view = column < 0 ? -1 : bookAt(column).first;
            // Drawn past the other way it is as large as it goes.
            if (view < 0 || !m_books->isLone(view) || on == comesAfter(line.edge())) return {};
            return m_books->leastAlone(view, across);
        }
        const auto nest = m_nodes.constFind(line.nest);
        if (nest == m_nodes.cend() || nest->isPlace) return {};
        const qsizetype column = nest->id == m_root && across ? line.after
            : nest->parent == NoNode ? 0 : m_nodes.value(m_root).children.indexOf(nest->id);
        const auto [view, book] = bookAt(column);
        if (view < 0) return {};
        const auto &books = m_books->views()[view].books;
        if (across) return book + 1 < books.size() ? m_books->narrowest(view, book, on) : QList<WindowId>{};
        return line.after + 1 < books[book].rows.size() ? m_books->shortest(view, book, line.after + (on ? 1 : 0)) : QList<WindowId>{};
    }

    // Gives every column of a Board half a screen, or what its apps need where
    // that is more, and one that stands alone all of it. Returns whether any
    // column changed; nothing inside a column does.
    // With books, those of the run `inUse` is in share it evenly instead.
    bool even(WindowId inUse = NoWindow)
    {
        if (m_books) return byHand(m_books->even(viewOf(inUse)));
        const Node *strip = node(m_root);
        if (!strip || strip->isPlace || strip->axis != Axis::Across) return false;
        const double was = bounds().width();
        QList<double> widths;
        double sum = 0.0;
        for (NodeId column : strip->children) {
            widths.append(std::max(m_area.width() / 2.0, std::min(needOf(column).width(), m_area.width())));
            sum += widths.last();
        }
        const QList<NodeId> children = strip->children;
        if (sum <= 0.0) return false;
        const double extent = std::max(sum, m_area.width());
        bool changed = std::abs(extent - was) > 0.5;
        Node &even = m_nodes[m_root];
        for (qsizetype i = 0; i < widths.size(); ++i) {
            const double share = widths[i] / sum;
            changed = changed || std::abs(share * extent - even.weights[i] * was) > 0.5;
        }
        if (!changed) return false;
        for (qsizetype i = 0; i < widths.size(); ++i) even.weights[i] = widths[i] / sum;
        ++m_byHand;
        m_extent = extent > m_area.width() + 0.5 ? extent : 0.0;
        for (NodeId column : children) shareOut(column, rectOf(column), true);
        return true;
    }

    // The thinnest a dragged divider leaves a child, in Board pixels.
    static constexpr double MinimumShare = 48.0;

    // The Board's shape and what each place held, so a later session can
    // rebuild it and windows can reclaim their places by app and title.
    [[nodiscard]] QJsonObject save() const
    {
        QJsonObject out;
        if (m_root != NoNode) out.insert(QStringLiteral("root"), saveNode(m_root));
        if (m_extent > 0.0) out.insert(QStringLiteral("extent"), m_extent);
        if (!m_books) return out;
        out.insert(QStringLiteral("view"), m_area.width());
        QJsonArray runs;
        for (const BookView &run : m_books->views()) runs.append(int(run.books.size()));
        out.insert(QStringLiteral("runs"), runs);
        // What a person gave those with a view to themselves, by run.
        QJsonObject alone;
        for (qsizetype v = 0; v < m_books->views().size(); ++v)
            if (const auto has = m_books->given(v))
                alone.insert(QString::number(v), QJsonArray{has->size.width(), has->size.height(), has->x, has->y});
        if (!alone.isEmpty()) out.insert(QStringLiteral("alone"), alone);
        return out;
    }
    // Windows already here stand in these books, `runs` of them to a run, and
    // the rest after them, together as they are. False where nothing changes.
    bool standAs(const BookList &columns, const QList<qsizetype> &runs)
    {
        if (!m_books || columns.isEmpty()) return false;
        QSet<WindowId> named;
        for (const Book &book : columns)
            for (const Row &row : book.rows) named.insert(row.window);
        BookList all = columns;
        QList<qsizetype> counts = runs;
        for (const BookView &view : m_books->views()) {
            qsizetype kept = 0;
            for (Book book : view.books) {
                book.rows.removeIf([&](const Row &row) { return named.contains(row.window); });
                if (book.rows.isEmpty()) continue;
                all.append(book);
                ++kept;
            }
            if (kept) counts.append(kept);
        }
        Books then = *m_books;
        then.deal(all, counts);
        if (then.standsAs(*m_books)) return false;
        *m_books = then;
        return byHand(true);
    }
    // Rebuilds a saved Board with every place waiting for its window.
    void restore(const QJsonObject &saved)
    {
        m_nodes.clear();
        m_movedTo.clear();
        m_root = NoNode;
        m_extent = 0.0;
        const QJsonValue root = saved.value(QStringLiteral("root"));
        if (root.isObject()) m_root = restoreNode(root.toObject(), NoNode);
        m_extent = m_root == NoNode ? 0.0 : std::max(0.0, saved.value(QStringLiteral("extent")).toDouble());
        if (!m_books) return;
        // Dealt into views once the display's size is known.
        m_books = Books(m_area.size(), m_gap, m_most);
        m_books->setOpens(m_opens);
        m_books->setSizesAlone(m_sizesAlone);
        m_savedAlone = saved.value(QStringLiteral("alone")).toObject();
        m_savedView = saved.value(QStringLiteral("view")).toDouble();
        m_savedRuns.clear();
        for (const QJsonValue run : saved.value(QStringLiteral("runs")).toArray()) m_savedRuns.append(run.toInt());
        m_dealt = m_root == NoNode;
        if (!m_area.isEmpty()) measureBooks();
    }

    // Of the places that wait, those kept for a window that is gone wait for
    // any of its app: `here` tells whether one still is.
    template<typename Here> void waitOnlyFor(Here here)
    {
        for (NodeId id : waitingPlaces())
            if (Node &n = m_nodes[id]; !n.self.isEmpty() && !here(n.self)) n.self.clear();
    }

private:
    // What a node needs, the gap its windows keep included: along a nest its
    // children's needs add up, across it the largest counts. No app is taken
    // to need more than the display.
    [[nodiscard]] QSizeF needOf(NodeId id) const
    {
        const Node *n = node(id);
        if (!n) return {};
        if (n->isPlace) return (n->minimum + QSizeF(m_gap, m_gap)).boundedTo(m_area.size());
        QSizeF need(0.0, 0.0);
        for (NodeId child : n->children) {
            const QSizeF each = needOf(child);
            need = n->axis == Axis::Across ? QSizeF(need.width() + each.width(), std::max(need.height(), each.height()))
                                           : QSizeF(std::max(need.width(), each.width()), need.height() + std::max(each.height(), LeastRow));
        }
        return need;
    }
    [[nodiscard]] bool suits(NodeId place, const QHash<NodeId, QRectF> &all) const
    {
        const QSizeF need = needOf(place);
        const QSizeF size = all.value(place).size();
        return size.width() + 1.0 >= need.width() && size.height() + 1.0 >= need.height();
    }
    [[nodiscard]] QSet<WindowId> suited() const
    {
        QSet<WindowId> out;
        if (m_useful.isEmpty()) return out;
        const auto all = rects();
        for (NodeId id : places())
            if (suits(id, all)) out.insert(node(id)->window);
        return out;
    }

    // After a change by hand: the columns of `moved` make room. When a moved
    // app, or one that had what it needs before, still would not, the Board
    // goes back to `before`.
    bool keepsRoom(const Layout &before, const QSet<WindowId> &held, const QList<NodeId> &moved)
    {
        if (m_useful.isEmpty()) return true;
        for (NodeId place : moved) makeRoom(columnOf(place));
        const auto all = rects();
        for (NodeId id : places()) {
            const QRectF r = all.value(id);
            const bool mustSuit = moved.contains(id) || held.contains(node(id)->window);
            if (!mustSuit || (suits(id, all) && r.height() + 1.0 >= LeastRow)) continue;
            *this = before;
            return false;
        }
        return true;
    }

    // A column is widened to what its apps need, from its neighbours' spare
    // room while the Board fits its display, else by growing the Board; then
    // it shares its space out.
    void makeRoom(NodeId column)
    {
        if (column == NoNode) return;
        const double lacks = std::min(needOf(column).width(), m_area.width()) - rectOf(column).width();
        if (column != m_root && lacks > 0.5) {
            Node &strip = m_nodes[m_root];
            const double was = bounds().width();
            if (was <= m_area.width() + 0.5 && needOf(m_root).width() <= was) {
                shareOut(m_root, bounds(), false);
            } else {
                const qsizetype at = strip.children.indexOf(column);
                for (qsizetype i = 0; i < strip.weights.size(); ++i)
                    strip.weights[i] = (strip.weights[i] * was + (i == at ? lacks : 0.0)) / (was + lacks);
                m_extent = was + lacks;
            }
        }
        shareOut(column, rectOf(column), true);
    }

    // A nest whose children all fit gives each short one what it needs, the
    // others in proportion to what they have to spare.
    void shareOut(NodeId id, QRectF rect, bool within)
    {
        Node &nest = m_nodes[id];
        if (nest.isPlace) return;
        const bool across = nest.axis == Axis::Across;
        const double total = across ? rect.width() : rect.height();
        QList<double> needs;
        double wanted = 0.0, missing = 0.0, spare = 0.0;
        for (qsizetype i = 0; i < nest.children.size(); ++i) {
            const QSizeF need = needOf(nest.children[i]);
            needs.append(across ? need.width() : std::max(need.height(), LeastRow));
            const double has = nest.weights[i] * total;
            wanted += needs[i];
            missing += std::max(0.0, needs[i] - has);
            spare += std::max(0.0, has - needs[i]);
        }
        if (missing > 0.5 && wanted <= total && spare > 0.0) {
            for (qsizetype i = 0; i < nest.children.size(); ++i) {
                const double has = nest.weights[i] * total;
                nest.weights[i] = (has < needs[i] ? needs[i] : has - (has - needs[i]) * missing / spare) / total;
            }
        }
        if (!within) return;
        const QList<NodeId> children = nest.children;
        const auto all = rects();
        for (NodeId child : children) shareOut(child, all.value(child), true);
    }

    [[nodiscard]] bool fits(QSizeF size, QSizeF minimum) const
    {
        if (m_useful.isEmpty()) return true;
        const QSizeF need = m_useful.expandedTo(minimum + QSizeF(m_gap, m_gap));
        return size.width() + 0.5 >= need.width() && size.height() + 0.5 >= need.height();
    }

    // A new column right after `after`, before it, or first: half a screen wide, or what
    // the window needs, full height. Every other column keeps its width, one
    // that stood alone excepted.
    void growAfter(NodeId after, NodeId place, QSizeF minimum, bool first = false, bool before = false,
                   bool arrives = false)
    {
        const double width = std::max({m_area.width() / 2.0, m_useful.width(), minimum.width() + m_gap});
        const bool alone = m_nodes[m_root].isPlace || m_nodes[m_root].axis != Axis::Across;
        double was = bounds().width();
        // One that has the whole width only because it stood alone gives up
        // half of it to an arrival, as a window does, when both do with one.
        const double half = m_area.width() / 2.0;
        if (arrives && alone && !m_useful.isEmpty() && std::max(width, needOf(m_root).width()) <= half + 0.5) was = std::min(was, half);
        if (alone) {
            Node strip;
            strip.id = m_next++;
            strip.isPlace = false;
            strip.axis = Axis::Across;
            strip.children = {m_root};
            strip.weights = {1.0};
            m_nodes.insert(strip.id, strip);
            m_nodes[m_root].parent = strip.id;
            m_movedTo.insert(m_root, strip.id);
            if (after == m_root) after = m_root;
            m_root = strip.id;
        }
        const double now = was + width;
        Node &strip = m_nodes[m_root];
        for (double &w : strip.weights) w = w * was / now;
        const qsizetype at = first ? 0 : std::max<qsizetype>(0, strip.children.indexOf(after)) + (before ? 0 : 1);
        strip.children.insert(at, place);
        strip.weights.insert(at, width / now);
        m_nodes[place].parent = m_root;
        m_extent = now > m_area.width() + 0.5 ? now : 0.0;
    }

    // A column leaves a Board wider than its display: the others keep their
    // widths and close up, and a Board that would end narrower than the
    // display widens them together, in proportion, until it fills it.
    void removeColumn(NodeId id)
    {
        const double was = bounds().width();
        Node &strip = m_nodes[m_root];
        const qsizetype at = strip.children.indexOf(id);
        m_nodes.remove(id);
        m_movedTo.insert(id, at > 0 ? strip.children[at - 1] : (strip.children.size() > 1 ? strip.children[1] : m_root));
        strip.children.removeAt(at);
        strip.weights.removeAt(at);
        double sum = 0.0;
        for (double &w : strip.weights) {
            w *= was;
            sum += w;
        }
        for (double &w : strip.weights) w = sum > 0.0 ? w / sum : 1.0 / strip.weights.size();
        m_extent = sum > m_area.width() ? sum : 0.0;
        if (strip.children.size() == 1) fold(m_root);
    }

    // Whether `id` lies inside `ancestor` (or is it).
    [[nodiscard]] bool isWithin(NodeId id, NodeId ancestor) const
    {
        for (int hops = 0; id != NoNode && hops < 256; ++hops) {
            if (id == ancestor) return true;
            id = node(id) ? node(id)->parent : NoNode;
        }
        return false;
    }

    Divider dividerFor(const Node &nest, qsizetype after, QRectF rect, const QHash<NodeId, QRectF> &all) const
    {
        Divider d;
        d.nest = nest.id;
        d.after = after;
        d.axis = nest.axis;
        const QRectF first = all.value(nest.children[after]);
        const QRectF second = all.value(nest.children[after + 1]);
        // One already smaller than its apps need may still be given more.
        const bool across = nest.axis == Axis::Across;
        const auto least = [&](qsizetype child, double has) {
            const QSizeF need = m_useful.isEmpty() ? QSizeF() : needOf(nest.children[child]);
            return std::max(MinimumShare, std::min(has, across ? need.width() : need.height()));
        };
        if (nest.axis == Axis::Across) {
            d.at = first.right();
            d.least = first.left() + least(after, first.width());
            d.most = second.right() - least(after + 1, second.width());
            d.line = QRectF(d.at, rect.top(), 0.0, rect.height());
        } else {
            d.at = first.bottom();
            d.least = first.top() + least(after, first.height());
            d.most = second.bottom() - least(after + 1, second.height());
            d.line = QRectF(rect.left(), d.at, rect.width(), 0.0);
        }
        return d;
    }

    void collectDividers(NodeId id, const QHash<NodeId, QRectF> &all, QList<Divider> &out) const
    {
        const Node *n = node(id);
        if (!n || n->isPlace) return;
        for (qsizetype i = 0; i + 1 < n->children.size(); ++i)
            if (!m_books || id != m_root || n->axis != Axis::Across || bookAt(i).first == bookAt(i + 1).first)
                out.append(dividerFor(*n, i, all.value(id), all));
        for (NodeId child : n->children) collectDividers(child, all, out);
    }

    void collectPlaces(NodeId id, QList<NodeId> &out) const
    {
        const Node *n = node(id);
        if (!n) return;
        if (n->isPlace) {
            out.append(id);
            return;
        }
        for (NodeId child : n->children) collectPlaces(child, out);
    }

    NodeId newPlace(const Arrival &arrival)
    {
        Node n;
        n.id = m_next++;
        n.isPlace = true;
        n.window = arrival.window;
        n.minimum = arrival.minimum;
        n.app = arrival.app;
        n.title = arrival.title;
        n.self = arrival.self;
        m_nodes.insert(n.id, n);
        return n.id;
    }

    // The place that waits for this very window, or one of the same app that
    // waits for none that is still here, one with the same title first.
    NodeId reclaim(const Arrival &arrival)
    {
        NodeId best = NoNode;
        for (NodeId id : waitingPlaces()) {
            const Node *n = node(id);
            if (!n->self.isEmpty() && n->self == arrival.self) {
                best = id;
                break;
            }
            if (!n->self.isEmpty() || arrival.app.isEmpty() || n->app != arrival.app) continue;
            if (best == NoNode || (n->title == arrival.title && node(best)->title != arrival.title)) best = id;
        }
        if (best == NoNode) return NoNode;
        Node &n = m_nodes[best];
        n.window = arrival.window;
        n.minimum = arrival.minimum;
        n.app = arrival.app;
        n.title = arrival.title;
        n.self = arrival.self;
        if (m_books) {
            m_books->put(arrival.window, WaitsAs | WindowId(best));
            m_books->close(WaitsAs | WindowId(best));
            m_books->setLeast(arrival.window, arrival.minimum);
            m_books->makeRoomFor(arrival.window);
            takeBooks();
        }
        return best;
    }

    void splitBeside(NodeId target, NodeId place, Axis axis, bool after = true)
    {
        const NodeId parent = m_nodes[target].parent;
        if (parent != NoNode && m_nodes[parent].axis == axis) {
            Node &nest = m_nodes[parent];
            const qsizetype at = nest.children.indexOf(target);
            const double half = nest.weights[at] / 2.0;
            nest.weights[at] = half;
            nest.children.insert(after ? at + 1 : at, place);
            nest.weights.insert(after ? at + 1 : at, half);
            m_nodes[place].parent = parent;
            return;
        }
        Node nest;
        nest.id = m_next++;
        nest.isPlace = false;
        nest.axis = axis;
        nest.parent = parent;
        nest.children = after ? QList<NodeId>{target, place} : QList<NodeId>{place, target};
        nest.weights = {0.5, 0.5};
        m_nodes.insert(nest.id, nest);
        replaceChild(parent, target, nest.id);
        m_nodes[target].parent = nest.id;
        m_nodes[place].parent = nest.id;
    }

    void replaceChild(NodeId parent, NodeId from, NodeId to)
    {
        if (parent == NoNode) {
            m_root = to;
            return;
        }
        Node &p = m_nodes[parent];
        p.children[p.children.indexOf(from)] = to;
    }

    void removeNode(NodeId id)
    {
        const NodeId parent = m_nodes[id].parent;
        if (parent != NoNode && parent == m_root && m_extent > m_area.width() && m_nodes[parent].axis == Axis::Across) {
            removeColumn(id);
            return;
        }
        m_nodes.remove(id);
        m_movedTo.insert(id, parent);
        if (parent == NoNode) {
            m_root = NoNode;
            return;
        }
        Node &nest = m_nodes[parent];
        const qsizetype at = nest.children.indexOf(id);
        const double share = nest.weights[at];
        nest.children.removeAt(at);
        nest.weights.removeAt(at);
        nest.weights[at > 0 ? at - 1 : 0] += share;
        if (nest.children.size() == 1) fold(parent);
    }

    // A nest with one child gives its place in its parent to that child. A
    // child nest running the same way as its new parent joins it, each of its
    // children keeping its share of the space.
    void fold(NodeId nestId)
    {
        const Node nest = m_nodes.take(nestId);
        const NodeId child = nest.children.first();
        const NodeId parent = nest.parent;
        m_movedTo.insert(nestId, child);
        m_nodes[child].parent = parent;
        replaceChild(parent, nestId, child);
        if (parent == NoNode) return;
        Node &p = m_nodes[parent];
        Node &c = m_nodes[child];
        if (c.isPlace || c.axis != p.axis) return;
        const qsizetype at = p.children.indexOf(child);
        const double share = p.weights[at];
        p.children.removeAt(at);
        p.weights.removeAt(at);
        for (qsizetype i = 0; i < c.children.size(); ++i) {
            p.children.insert(at + i, c.children[i]);
            p.weights.insert(at + i, share * c.weights[i]);
            m_nodes[c.children[i]].parent = parent;
        }
        m_nodes.remove(child);
        m_movedTo.insert(child, parent);
    }

    void layoutNode(NodeId id, QRectF rect, QHash<NodeId, QRectF> &out) const
    {
        out.insert(id, rect);
        const Node *n = node(id);
        if (n->isPlace) return;
        const bool across = n->axis == Axis::Across;
        double offset = across ? rect.left() : rect.top();
        const double total = across ? rect.width() : rect.height();
        const double end = offset + total;
        for (qsizetype i = 0; i < n->children.size(); ++i) {
            // The last child ends exactly at the nest's edge.
            const double extent = i + 1 == n->children.size() ? end - offset : total * n->weights[i];
            const QRectF childRect = across ? QRectF(offset, rect.top(), extent, rect.height())
                                            : QRectF(rect.left(), offset, rect.width(), extent);
            layoutNode(n->children[i], childRect, out);
            offset += extent;
        }
    }

    QJsonObject saveNode(NodeId id) const
    {
        const Node *n = node(id);
        QJsonObject out;
        if (n->isPlace) {
            out.insert(QStringLiteral("app"), n->app);
            out.insert(QStringLiteral("title"), n->title);
            if (!n->self.isEmpty()) out.insert(QStringLiteral("window"), n->self);
            out.insert(QStringLiteral("minWidth"), n->minimum.width());
            out.insert(QStringLiteral("minHeight"), n->minimum.height());
            return out;
        }
        out.insert(QStringLiteral("axis"), n->axis == Axis::Across ? QStringLiteral("across") : QStringLiteral("down"));
        QJsonArray children;
        QJsonArray weights;
        for (qsizetype i = 0; i < n->children.size(); ++i) {
            children.append(saveNode(n->children[i]));
            weights.append(n->weights[i]);
        }
        out.insert(QStringLiteral("children"), children);
        out.insert(QStringLiteral("weights"), weights);
        return out;
    }

    NodeId restoreNode(const QJsonObject &saved, NodeId parent)
    {
        Node n;
        n.id = m_next++;
        n.parent = parent;
        const QJsonArray children = saved.value(QStringLiteral("children")).toArray();
        if (children.isEmpty()) {
            n.isPlace = true;
            n.app = saved.value(QStringLiteral("app")).toString();
            n.title = saved.value(QStringLiteral("title")).toString();
            n.self = saved.value(QStringLiteral("window")).toString();
            n.minimum = QSizeF(saved.value(QStringLiteral("minWidth")).toDouble(), saved.value(QStringLiteral("minHeight")).toDouble());
            m_nodes.insert(n.id, n);
            return n.id;
        }
        n.isPlace = false;
        n.axis = saved.value(QStringLiteral("axis")).toString() == QStringLiteral("down") ? Axis::Down : Axis::Across;
        const QJsonArray weights = saved.value(QStringLiteral("weights")).toArray();
        m_nodes.insert(n.id, n);
        QList<NodeId> kids;
        QList<double> shares;
        double sum = 0.0;
        for (qsizetype i = 0; i < children.size(); ++i) {
            kids.append(restoreNode(children[i].toObject(), n.id));
            const double w = i < weights.size() ? std::max(0.0, weights[i].toDouble()) : 0.0;
            shares.append(w);
            sum += w;
        }
        for (double &w : shares) w = sum > 0.0 ? w / sum : 1.0 / shares.size();
        Node &stored = m_nodes[n.id];
        stored.children = kids;
        stored.weights = shares;
        if (kids.size() == 1) {
            // A saved nest of one folds as a live one would.
            const NodeId only = kids.first();
            m_nodes[only].parent = parent;
            m_nodes.remove(n.id);
            return only;
        }
        return n.id;
    }

    // Books. A place a restored Board keeps stands in them under its own id.
    static constexpr WindowId WaitsAs = WindowId(1) << 62;
    [[nodiscard]] WindowId bookedAs(NodeId place) const
    {
        const Node *n = node(place);
        return !n ? NoWindow : n->window != NoWindow ? n->window : WaitsAs | WindowId(place);
    }
    bool byHand(bool done)
    {
        if (!done) return false;
        ++m_byHand;
        takeBooks();
        return true;
    }
    // The display's size is known, or another: a saved row is dealt into
    // runs, and a run that no longer fits is parted.
    void measureBooks()
    {
        m_booksGap = m_gap;
        if (m_dealt) {
            m_books->resize(m_area.size(), m_gap, m_most);
            takeBooks();
            return;
        }
        m_dealt = true;
        const Node *strip = node(m_root);
        const bool row = strip && !strip->isPlace && strip->axis == Axis::Across;
        const double view = m_savedView > 0.0 ? m_savedView : m_area.width();
        const double along = std::max(m_extent, view) / view;
        BookList columns;
        for (qsizetype i = 0; i < (row ? strip->children.size() : 1); ++i) {
            const NodeId column = row ? strip->children[i] : m_root;
            Book book{row ? strip->weights[i] * along : 1.0, {}};
            const QHash<NodeId, QRectF> all = rects();
            const double height = std::max(1.0, all.value(column).height());
            for (NodeId place : places(column)) {
                m_books->setLeast(bookedAs(place), node(place)->minimum);
                book.rows.append(Row{bookedAs(place), all.value(place).height() / height});
            }
            columns.append(book);
        }
        m_books->resize(m_area.size(), m_gap, m_most);
        m_books->deal(columns, m_savedRuns);
        if (m_books->views().size() == m_savedRuns.size())
            for (auto it = m_savedAlone.constBegin(); it != m_savedAlone.constEnd(); ++it) {
                const qsizetype view = it.key().toInt();
                const QJsonArray has = it.value().toArray();
                if (view >= 0 && view < m_savedRuns.size() && has.size() >= 2 && m_books->isLone(view))
                    m_books->keepAlone(m_books->views()[view].books.first().rows.first().window,
                                       Stand{QSizeF(has[0].toDouble(1.0), has[1].toDouble(1.0)), std::clamp(has[2].toDouble(0.5), 0.0, 1.0), std::clamp(has[3].toDouble(0.5), 0.0, 1.0)});
            }
        takeBooks();
    }
    // The run and the book in it of a column of the strip.
    [[nodiscard]] QPair<qsizetype, qsizetype> bookAt(qsizetype column) const
    {
        for (qsizetype v = 0; v < m_books->views().size(); ++v) {
            const qsizetype count = m_books->views()[v].books.size();
            if (column < count) return {v, column};
            column -= count;
        }
        return {-1, -1};
    }
    // An edge goes with the hand. In the middle of the view the one across
    // from it goes as far the other way; at an edge of the display that one
    // stays. Near a share people use it settles there.
    double dragEdge(const Divider &divider, double position)
    {
        const qsizetype column = m_books ? columns().indexOf(divider.nest) : -1;
        const qsizetype view = column < 0 ? -1 : bookAt(column).first;
        if (view < 0 || !m_books->isLone(view)) return position;
        const WindowId window = m_books->views()[view].books.first().rows.first().window;
        const bool across = divider.axis == Axis::Across;
        const bool after = comesAfter(divider.edge());
        const double extent = across ? m_area.width() : m_area.height();
        const double from = across ? m_area.left() + m_books->leftOf(view) * extent : m_area.top();
        Stand now = m_books->stand(view);
        double &stands = across ? now.x : now.y;
        // Full, it has no side; pulled at the edge it stood at, it leaves it.
        if (stands == (after ? 1.0 : 0.0)) stands = 0.5;
        const double held = from + stands * extent;
        const double way = after ? 1.0 : -1.0;
        const double reach = stands == 0.5 ? extent / 2.0 : extent;
        double share = std::clamp(way * (position - held) / reach, 0.0, 1.0);
        constexpr double Pull = 12.0;
        for (const double stop : {1.0, 3.0 / 4.0, 2.0 / 3.0, 1.0 / 2.0, 1.0 / 3.0, 1.0 / 4.0})
            if (std::abs(stop - share) * reach <= Pull) {
                share = stop;
                break;
            }
        (across ? now.size.rwidth() : now.size.rheight()) = share;
        (void)byHand(m_books->standAlone(window, now));
        now = m_books->stand(view);
        return held + way * (across ? now.size.width() : now.size.height()) * reach;
    }
    double dragBooks(const Node &nest, qsizetype after, double position)
    {
        const qsizetype column = nest.id == m_root && nest.axis == Axis::Across ? after
            : nest.parent == NoNode ? 0 : m_nodes.value(m_root).children.indexOf(nest.id);
        const auto [view, book] = bookAt(column);
        // A line held while its view changed is one no longer.
        const auto &views = m_books->views();
        if (view < 0 || (nest.axis == Axis::Across ? book + 1 >= views[view].books.size() : after + 1 >= views[view].books[book].rows.size()))
            return position;
        double at = 0.0;
        if (nest.axis == Axis::Across) {
            const double left = m_area.left() + m_books->leftOf(view) * m_area.width();
            at = left + m_books->dragBook(view, book, (position - left) / m_area.width()) * m_area.width();
        } else {
            at = m_area.top() + m_books->dragRow(view, book, after, (position - m_area.top()) / m_area.height()) * m_area.height();
        }
        ++m_byHand;
        takeBooks();
        return at;
    }
    // Makes the tree say what the books do. Places keep their ids, and so do
    // nests that still hold one of theirs.
    void takeBooks()
    {
        const QHash<NodeId, Node> old = m_nodes;
        const NodeId was = m_root;
        QHash<WindowId, NodeId> placed;
        for (const Node &n : old)
            if (n.isPlace) placed.insert(n.window != NoWindow ? n.window : WaitsAs | WindowId(n.id), n.id);
        m_nodes.clear();
        const auto nestOf = [&](NodeId reuse, Axis axis, const QList<NodeId> &children, const QList<double> &weights) {
            Node nest;
            nest.id = reuse != NoNode && !m_nodes.contains(reuse) ? reuse : m_next++;
            nest.isPlace = false;
            nest.axis = axis;
            nest.children = children;
            nest.weights = weights;
            for (NodeId child : children) m_nodes[child].parent = nest.id;
            m_nodes.insert(nest.id, nest);
            return nest.id;
        };
        QList<NodeId> columns;
        QList<double> widths;
        const double views = std::max(1.0, m_books->leftOf(m_books->views().size()));
        for (const BookView &view : m_books->views()) {
            for (const Book &book : view.books) {
                QList<NodeId> rows;
                QList<double> heights;
                NodeId reuse = NoNode;
                for (const Row &row : book.rows) {
                    Node place = old.value(placed.value(row.window, NoNode));
                    if (place.id == NoNode) {
                        place.id = m_next++;
                        place.isPlace = true;
                        place.window = row.window;
                    }
                    const Node before = old.value(place.parent);
                    if (reuse == NoNode && !before.isPlace && before.axis == Axis::Down) reuse = place.parent;
                    place.parent = NoNode;
                    m_nodes.insert(place.id, place);
                    rows.append(place.id);
                    heights.append(row.height);
                }
                columns.append(rows.size() == 1 ? rows.first() : nestOf(reuse, Axis::Down, rows, heights));
                widths.append(book.width / views);
            }
        }
        m_root = columns.isEmpty() ? NoNode : columns.first();
        if (columns.size() > 1) {
            const Node top = old.value(was);
            m_root = nestOf(!top.isPlace && top.axis == Axis::Across ? was : NoNode, Axis::Across, columns, widths);
        }
        m_extent = views > 1.0 + 1e-6 ? views * m_area.width() : 0.0;
        for (const Node &n : old) {
            if (m_nodes.contains(n.id)) continue;
            NodeId to = m_root;
            for (NodeId child : n.children)
                if (m_nodes.contains(child)) to = m_nodes.value(child).parent == NoNode || n.id == was ? m_root : m_nodes.value(child).parent == m_root ? child : m_nodes.value(child).parent;
            m_movedTo.insert(n.id, to);
        }
    }

    std::optional<Books> m_books;
    int m_most = 2;
    // Whether the places there are have been dealt into views, and how wide
    // a view was where they were saved.
    Books::Opens m_opens = Books::Opens::AsFits;
    bool m_dealt = true;
    double m_savedView = 0.0;
    QJsonObject m_savedAlone;
    bool m_sizesAlone = false;
    QList<qsizetype> m_savedRuns;
    double m_booksGap = 0.0;

    QRectF m_area;
    double m_gap = 8.0;
    int m_byHand = 0;
    // How wide the Board has grown; 0 while it is the display's width.
    double m_extent = 0.0;
    QSizeF m_useful;
    NodeId m_root = NoNode;
    NodeId m_next = 1;
    QHash<NodeId, Node> m_nodes;
    // Where nodes that left the tree went, for `resolve`.
    QHash<NodeId, NodeId> m_movedTo;
};
}
