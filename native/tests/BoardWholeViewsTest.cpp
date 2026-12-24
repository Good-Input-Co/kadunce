/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "BoardView.h"

#include <cstdlib>
#include <iostream>
#include <array>
#include <random>

// A Board of whole views (BoardBooks.h) as the rest of Kadunce sees it: its
// places, its lines, where its view rests, and what it saves.

namespace
{
using namespace Kadunce::Board;

void require(bool condition, const char *message)
{
    if (condition) return;
    std::cerr << message << '\n';
    std::exit(EXIT_FAILURE);
}
bool near(double a, double b) { return std::abs(a - b) < 0.05; }

const QRectF BenQ(5, 29, 2184, 1377);

Arrival window(WindowId id, QSizeF minimum = QSizeF(300, 200))
{
    return Arrival{id, minimum, QStringLiteral("app%1").arg(id), QString()};
}
Layout board(QRectF area = BenQ, int most = 2)
{
    Layout layout(area, 10.0);
    layout.setUseful(Layout::UsefulSize);
    layout.setBooks(most);
    return layout;
}
QRectF at(const Layout &layout, WindowId id) { return layout.rectOf(layout.placeOf(id)); }

// The tree holds together, and wherever the view rests no place is cut.
void whole(const Layout &layout)
{
    for (NodeId place : layout.places()) {
        const Node *n = layout.node(place);
        require(n->parent == NoNode ? place == layout.root() : layout.node(n->parent) && layout.node(n->parent)->children.contains(place), "a place not in its nest");
    }
    if (layout.isEmpty()) return;
    const double display = layout.area().width() * layout.area().height();
    View view;
    for (double at : view.restingPlaces(layout)) {
        view.setOffset(layout, at);
        require(near(view.offset(), at), "a rest past the end");
        double area = 0.0;
        for (NodeId place : layout.places()) {
            const QRectF r = view.toScreen(layout.rectOf(place));
            if (r.right() <= layout.area().left() + 0.05 || r.left() >= layout.area().right() - 0.05) continue;
            require(r.left() > layout.area().left() - 0.05 && r.right() < layout.area().right() + 0.05, "a place is cut by the edge of the view");
            area += r.width() * r.height();
        }
        if (layout.books()->most() < 3) require(std::abs(area / display - 1.0) < 1e-4, "the view is filled");
        for (const Divider &line : view.lines(layout))
            if (line.axis == Axis::Across && !line.isEdge()) require(line.at > view.shown(layout).left() + 1.0 && line.at < view.shown(layout).right() - 1.0, "a line at the edge is not one to take");
    }
    require(layout.places().size() == layout.windows().size() + layout.waitingPlaces().size(), "every place is somebody's");
}

void opening()
{
    Layout b = board();
    (void)b.add(window(1));
    require(near(at(b, 1).width(), 2184), "one fills the view");
    const NodeId first = b.placeOf(1);
    (void)b.add(window(2), 1);
    require(near(at(b, 1).width(), 1092) && near(at(b, 2).left(), 1097), "two are halves");
    require(b.placeOf(1) == first, "a place keeps its id");
    (void)b.add(window(3), 2);
    (void)b.add(window(4), 2);
    whole(b);
    require(b.windows() == QList<WindowId>{1, 2, 4, 3}, "a new one opens right after the one named");

    View view;
    require(view.reveal(b, 4) && near(view.offset(), 1092), "the view turns to it by one book");
    require(view.fullyShown(b, at(b, 2)) && view.fullyShown(b, at(b, 4)), "and shows it whole beside its neighbour");
    require(view.next(b) && near(view.offset(), 2184) && !view.next(b), "a book at a time to the end");
    require(view.previous(b) && view.previous(b) && near(view.offset(), 0) && !view.previous(b), "and back");
    require(view.restingPlaces(b).size() == 3, "it rests on whole books alone");
}

void lines()
{
    Layout b = board();
    for (WindowId id = 1; id <= 4; ++id) (void)b.add(window(id), id - 1);
    View view;
    view.settle(b);
    require(view.reveal(b, 3) && near(view.offset(), 1092), "the second and the third");
    require(view.lines(b).size() == 1, "one line in the view, none at its edges");
    const Divider line = view.lines(b).first();
    require(near(line.at, 5 + 2184), "between the two");
    const double to = b.drag(line, line.at + 300);
    require(near(to, line.at + 300) && near(at(b, 2).width(), 1392) && near(at(b, 3).width(), 792), "a line trades between two books");
    require(near(at(b, 1).width(), 792) && near(at(b, 4).width(), 1392), "and those beside them take what is left");
    view.settle(b);
    require(near(view.offset(), 792) && view.fullyShown(b, at(b, 2)) && view.fullyShown(b, at(b, 3)), "the view stays on the two");
    whole(b);
    (void)b.drag(view.lines(b).first(), view.lines(b).first().at - 290);
    require(near(at(b, 2).width(), 1092), "it settles at the half");
    (void)b.drag(b.dividers().first(), 900);
    require(b.even(1) && near(at(b, 1).width(), 1092), "evened");
    for (WindowId id : {3, 4}) (void)b.remove(id);
    require(b.move(2, b.placeOf(1), Side::Below), "one below the other");
    whole(b);
    require(near(at(b, 1).height(), 688.5) && near(at(b, 2).width(), 2184), "sharing the book");
    Divider row;
    for (const Divider &d : b.dividers())
        if (d.axis == Axis::Down) row = d;
    require(near(b.drag(row, row.at + 200), row.at + 200) && near(at(b, 1).height(), 888.5), "the line between them");
    whole(b);
}

void returning()
{
    Layout b = board();
    for (WindowId id = 1; id <= 4; ++id) (void)b.add(window(id), id - 1);
    (void)b.drag(b.dividers().first(), 1400);
    const double width = at(b, 1).width();
    b.putAway(1);
    whole(b);
    require(near(at(b, 2).left(), 5) && near(at(b, 2).width() + at(b, 3).width(), 2184), "the next two fill the view");
    b.putAway(2);
    whole(b);
    require(b.books()->rests().size() == 1, "the run closes up");
    (void)b.add(window(2), 3);
    (void)b.add(window(1), 3);
    whole(b);
    require(near(at(b, 1).width(), width) && b.viewOf(1) == 0 && b.viewOf(2) == 0, "a pair comes back as it was");
}

void drops()
{
    Layout b = board();
    for (WindowId id = 1; id <= 4; ++id) (void)b.add(window(id), id - 1);
    require(b.offers(window(9), b.placeOf(1), Side::Left) && !b.offers(window(9, QSizeF(1900, 300)), b.placeOf(1), Side::Left), "beside one, where the run has the room");
    require(b.offers(window(9), b.placeOf(1), Side::Above), "but above one, yes");
    require(b.moveToEdge(4, 1, Side::Left) && b.windows() == QList<WindowId>{4, 1, 2, 3}, "at a full view's edge it is next to it");
    require(b.moveToEdge(3, 4, Side::Right) && b.windows() == QList<WindowId>{4, 3, 1, 2}, "on either side");
    require(b.moveAlone(3, 4) && b.viewOf(3) == 1 && near(at(b, 3).width(), 2184), "a view of its own");
    require(b.swap(4, 2), "two trade places");
    whole(b);
    const Layout before = b;
    b.update(4, QString(), QSizeF(3000, 300));
    require(!b.move(4, b.placeOf(3), Side::Right) && b.windows() == before.windows(), "a drop refused changes nothing");
}

void saved()
{
    Layout b = board();
    for (WindowId id = 1; id <= 3; ++id) (void)b.add(window(id), id - 1);
    (void)b.drag(b.dividers().first(), 1300);
    Layout kept = board(QRectF());
    kept.restore(b.save());
    require(kept.waitingPlaces().size() == 3, "a saved Board waits for its windows");
    kept.setArea(BenQ);
    whole(kept);
    (void)kept.add(window(2));
    require(kept.waitingPlaces().size() == 2 && near(at(kept, 2).width(), at(b, 2).width()), "a window finds its place");
    const Layout now = kept.withoutWaiting();
    whole(now);
    require(near(at(now, 2).width(), 2184) && now.windows().size() == 1, "places still waiting take no room");

    // Saved before views were whole: 1634 and 821 of a 2184 display, and two halves.
    Layout old(BenQ, 10.0);
    old.setUseful(Layout::UsefulSize);
    for (WindowId id = 1; id <= 4; ++id) (void)old.add(window(id), id - 1);
    (void)old.drag(old.dividers().first(), 1639);
    Layout dealt = board(QRectF());
    dealt.restore(old.save());
    dealt.setArea(BenQ);
    whole(dealt);
    require(dealt.books()->rests().size() == 3 && dealt.waitingPlaces().size() == 4, "an uneven row is dealt into whole views");
}

void staysPut()
{
    Layout b = board(BenQ);
    View view;
    for (WindowId id = 1; id <= 6; ++id) (void)b.add(window(id), id - 1);
    view.settle(b);
    require(view.reveal(b, 3) && near(view.offset(), 1092), "the second and the third");
    b.setArea(QRectF(0, 0, 2000, 1354));
    view.settle(b);
    require(near(view.offset(), 1000), "a narrower display still shows those two, whole");
    b.putAway(5);
    (void)b.add(window(5));
    view.settle(b);
    require(near(view.offset(), 1000), "one gone and back elsewhere turns nothing");
    (void)b.remove(1);
    (void)b.remove(2);
    view.settle(b);
    require(near(view.offset(), 0) && view.fullyShown(b, at(b, 3)), "those gone from before it leave it on screen");
    b.update(4, QString(), QSizeF(1900, 200));
    b.makeRoomFor(4);
    view.settle(b, 4);
    require(b.viewOf(4) == 1 && near(view.offset(), 3000), "the one in use is followed to a view of its own");
    (void)b.remove(4);
    view.settle(b);
    require(near(view.offset(), 1000), "a view gone shows the next");
    view.setOffset(b, 700);
    view.settle(b);
    require(near(view.offset(), 700), "one being slid is left where it is");
}

void lands()
{
    Layout b = board(BenQ);
    for (WindowId id = 1; id <= 3; ++id) (void)b.add(window(id), id - 1);
    (void)b.drag(b.dividers().first(), 1300);
    const double wide = at(b, 1).width();
    b.putAway(2);
    const Books before = *b.books();
    (void)b.add(window(9), 1);
    require(b.landFrom(before, {9, {}, {}, {}}, [](Layout &l) { return l.moveBeside(9, 3, Side::Right); }), "let go beside another");
    whole(b);
    require(b.viewOf(9) == b.viewOf(3), "it is there");
    (void)b.add(window(2), 1);
    require(near(at(b, 1).width(), wide) && b.viewOf(2) == 0, "the view it only passed kept its widths, and who is away from it");
}

// One given a view to itself goes back to the share it had, as long as the
// Board stands as it was left.
void putBack()
{
    Layout b = board(BenQ);
    for (WindowId id = 1; id <= 3; ++id) (void)b.add(window(id), id - 1);
    (void)b.drag(b.dividers().first(), 1300);
    const Books before = *b.books();
    const double wide = at(b, 2).width();
    require(b.sharesView(2) == 1 && b.moveAlone(2, 1), "it has a view of its own");
    require(near(at(b, 2).width(), 2184) && b.sharesView(2) == NoWindow, "all of it");
    const Books after = *b.books();
    Layout stepped = b, changed = b;
    require(b.putBack(before, after, 2, 2) && near(at(b, 2).width(), wide) && b.sharesView(2) == 1, "back in its share");
    whole(b);
    stepped.put(window(7), 2);
    require(stepped.putBack(before, after, 2, 7) && near(at(stepped, 7).width(), wide) && !stepped.contains(2), "whoever has its place now goes back");
    whole(stepped);
    (void)changed.moveBeside(3, 1, Side::Right);
    require(!changed.putBack(before, after, 2, 2), "a Board changed since is left alone");
    // One above another goes back above it.
    Layout rows = board(BenQ);
    (void)rows.add(window(1));
    (void)rows.add(window(2), 1);
    require(rows.moveBeside(2, 1, Side::Above), "one above the other");
    const Books stacked = *rows.books();
    const QRectF above = at(rows, 2);
    require(rows.moveAlone(2, 1) && near(at(rows, 2).height(), 1377) && near(at(rows, 1).height(), 1377), "both have all of a view");
    const Books taken = *rows.books();
    require(rows.putBack(stacked, taken, 2, 2) && near(at(rows, 2).height(), above.height()) && at(rows, 2).top() < at(rows, 1).top(), "above it again");
    whole(rows);
}

void ultrawide()
{
    Layout b = board(QRectF(0, 0, 3430, 1354), 3);
    (void)b.add(window(1));
    require(near(at(b, 1).width(), 3430.0 * 2 / 3) && near(at(b, 1).center().x(), 1715), "one alone stands in the middle");
    b.update(1, QString(), QSizeF(2600, 200));
    require(near(at(b, 1).width(), 2610), "as wide as it needs, where that is more");
    b.update(1, QString(), QSizeF(200, 200));
    (void)b.add(window(2), 1);
    (void)b.add(window(3), 2);
    require(near(at(b, 3).width(), 3430.0 / 3) && b.books()->views().size() == 1, "three share it");
    b.setBooks(2);
    b.setArea(BenQ);
    whole(b);
    require(b.books()->rests().size() == 2, "two at a time where the view holds two");
}

void anything(quint32 seed)
{
    std::mt19937 dice(seed);
    const auto below = [&](qsizetype n) { return qsizetype(std::uniform_int_distribution<int>(0, int(n) - 1)(dice)); };
    for (int run = 0; run < 400; ++run) {
        const int most = 1 + int(below(4));
        Layout b = board(QRectF(5, 29, 1100 * most, 1377), most);
        for (int step = 0; step < 40; ++step) {
            const WindowId id = 1 + below(9), other = 1 + below(9);
            switch (below(9)) {
            case 0: case 1: case 2: (void)b.add(window(id, QSizeF(150 + below(700), 100 + below(500))), other); break;
            case 3: (void)b.remove(id); break;
            case 4: b.putAway(id); break;
            case 5: if (b.contains(id) && b.contains(other)) (void)b.move(id, b.placeOf(other), Side(below(4))); break;
            case 6: if (!b.dividers().isEmpty()) (void)b.drag(b.dividers().at(below(b.dividers().size())), double(below(int(b.bounds().width())))); break;
            case 7: (void)b.moveToEdge(id, other, below(2) ? Side::Left : Side::Right); break;
            case 8: {
                Layout again = board(QRectF(), most);
                again.restore(b.save());
                again.setArea(b.area());
                whole(again);
                require(again.waitingPlaces().size() == b.places().size(), "every place is saved");
                require(near(again.bounds().width(), b.bounds().width()), "and stands in the same run");
                break;
            }
            }
            whole(b);
        }
    }
}
}

// What the rest part for under a card in the hand is what the Board is once
// it is let go: taken out and set down is one move of the Board's own.
void inHand(quint32 seed)
{
    std::mt19937 random(seed);
    const auto pick = [&](int below) { return int(random() % quint32(below)); };
    for (int round = 0; round < 400; ++round) {
        Layout layout = board(BenQ, 1 + pick(3));
        layout.setOpens(pick(2) ? Books::Opens::Alone : Books::Opens::AsFits);
        const int count = 2 + pick(6);
        for (int i = 1; i <= count; ++i)
            (void)layout.add(window(i, QSizeF(200 + pick(700), 150 + pick(300))), WindowId(1 + pick(i)));
        const WindowId held = 1 + pick(count), onto = 1 + pick(count);
        if (held == onto) continue;
        const Side side = std::array{Side::Left, Side::Right, Side::Above, Side::Below}[pick(4)];
        const int kind = axisOf(side) == Axis::Across ? pick(3) : 0;
        const auto land = [&](Layout &on) {
            return kind == 0 ? on.moveBeside(held, onto, side) : kind == 1 ? on.moveToEdge(held, onto, side) : on.moveAlone(held, onto, side);
        };
        const QSizeF minimum = layout.node(layout.placeOf(held))->minimum;
        Layout row = layout;
        row.remove(held);
        Layout parted = row;
        const Books before = *row.books();
        (void)parted.add(Arrival{held, minimum, QString(), QString()}, onto);
        const bool shown = parted.landFrom(before, Arrival{held, minimum, QString(), QString()}, land);
        const bool dropped = land(layout);
        require(shown == dropped, "a place shown is one that can be had");
        if (!shown) continue;
        whole(layout);
        for (int i = 1; i <= count; ++i) {
            const QRectF a = at(parted, i), b = at(layout, i);
            require(near(a.left(), b.left()) && near(a.width(), b.width()) && near(a.top(), b.top()) && near(a.height(), b.height()),
                    "each stands where it was shown");
        }
    }
}

// The place of a window in the hand stays as it is, and nobody has it.
void placeStaysOpen()
{
    Layout layout = board();
    for (int i = 1; i <= 4; ++i) (void)layout.add(window(i), WindowId(i - 1));
    const QRectF was = at(layout, 2);
    Layout open = layout;
    open.vacate(2);
    require(!open.contains(2) && at(open, Layout::Vacant) == was, "its place stays");
    for (int i : {1, 3, 4}) require(at(open, i) == at(layout, i), "and so do the others");
    (void)open.add(window(2), 4);
    require(open.moveBeside(2, 4, Side::Right) && at(open, Layout::Vacant) == was && at(open, 2).left() > at(open, 4).left(), "with another open elsewhere");
    whole(open);
}

// A window carried to a view its own place is not in, and let go beside a card
// there, stands next to that card, and the card is still on the screen.
void landsInAnotherView()
{
    const auto of = [](int count) {
        Layout b = board();
        for (int id = 1; id <= count; ++id) (void)b.add(window(id), id - 1);
        return b;
    };
    {
        Layout b = of(4);
        View view;
        require(view.reveal(b, 4) && near(view.offset(), 2184), "the third and the fourth");
        require(b.moveBeside(1, 3, Side::Right) && b.windows() == QList<WindowId>{2, 3, 1, 4}, "between the two");
        (void)view.land(b, 3, 1);
        require(near(view.toScreen(at(b, 3)).left(), 5) && near(view.toScreen(at(b, 1)).left(), 1097), "the one it was set beside stays, and it stands next to it");
    }
    {
        Layout b = of(5);
        View view;
        (void)view.reveal(b, 4);
        require(b.moveBeside(1, 4, Side::Below), "under the fourth");
        (void)view.land(b, 4, 1);
        require(near(view.toScreen(at(b, 3)).left(), 5) && near(view.toScreen(at(b, 4)).left(), 1097), "neither of the two there moves");
    }
    std::mt19937 dice(7);
    const auto pick = [&](int below) { return int(dice() % quint32(below)); };
    for (int run = 0; run < 4000; ++run) {
        const int count = 3 + pick(4);
        Layout b = board(pick(2) ? BenQ : QRectF(5, 29, 1270, 714));
        for (int id = 1; id <= count; ++id) (void)b.add(window(id), WindowId(1 + pick(id)));
        View view;
        const QList<double> rests = view.restingPlaces(b);
        view.setOffset(b, rests[pick(int(rests.size()))]);
        const WindowId held = 1 + pick(count), onto = 1 + pick(count);
        const Side side = std::array{Side::Left, Side::Right, Side::Above, Side::Below}[pick(4)];
        if (held == onto || !view.fullyShown(b, at(b, onto)) || !b.moveBeside(held, onto, side)) continue;
        (void)view.land(b, onto, held);
        require(view.fullyShown(b, at(b, onto)) && view.fullyShown(b, at(b, held)), "both are on the screen");
    }
}

// A window that joins the view before its own may still be whole on the
// display, next to one now cut. The view goes on to where it stands.
void joinsBefore()
{
    Layout b = board();
    for (WindowId id = 1; id <= 4; ++id) (void)b.add(window(id), id - 1);
    (void)b.moveAlone(3, 2);
    (void)b.moveAlone(4, 3);
    (void)b.drag(b.dividers().first(), 700);
    View view;
    (void)view.reveal(b, 3);
    require(b.moveToEdge(3, 2, Side::Right) && b.viewOf(3) == 0, "it joins the two before it");
    (void)view.reveal(b, 3);
    require(view.fullyShown(b, at(b, 2)) && view.fullyShown(b, at(b, 3)), "the view holds it and its neighbour whole");
    whole(b);
}

// One alone in its view, sized by its edges and by the wheel.
void alone()
{
    Layout b = board();
    b.setOpens(Books::Opens::Alone);
    (void)b.add(window(1));
    require(b.edges().isEmpty(), "no edges where none are to be pulled");
    b.setSizesAlone(true);
    const auto edge = [&](Side side) {
        for (const Divider &line : b.edges())
            if (line.edge() == side && b.node(line.nest)->window == 1) return line;
        return Divider{};
    };
    require(b.edges().size() == 4 && near(at(b, 1).width(), BenQ.width()), "it fills the view, with an edge at each side");
    const double middle = BenQ.center().x();
    require(near(b.drag(edge(Side::Right), middle + BenQ.width() / 4 + 5), middle + BenQ.width() / 4), "its side settles where it has half the view");
    require(near(at(b, 1).width(), BenQ.width() / 2) && near(at(b, 1).center().x(), middle) && near(at(b, 1).height(), BenQ.height()), "in the middle, as high as before");
    (void)b.drag(edge(Side::Above), BenQ.center().y() - BenQ.height() / 4);
    require(near(at(b, 1).height(), BenQ.height() / 2) && near(at(b, 1).center().y(), BenQ.center().y()), "and half as high: a quarter");
    (void)b.drag(edge(Side::Left), middle);
    require(near(at(b, 1).width(), 310), "no narrower than its app allows");
    require(b.widen(1, 0.5) && near(at(b, 1).width(), BenQ.width() / 2), "the wheel gives it a width");
    Layout kept = board();
    kept.setSizesAlone(true);
    kept.restore(b.save());
    (void)kept.add(window(1));
    require(near(at(kept, 1).width(), BenQ.width() / 2) && near(at(kept, 1).height(), BenQ.height() / 2), "saved, it comes back that size");
    b.putAway(1);
    (void)b.add(window(1));
    require(near(at(b, 1).width(), BenQ.width() / 2), "and minimized");
    (void)b.add(window(2), 1);
    require(b.viewOf(2) == 1 && near(at(b, 1).height(), BenQ.height() / 2), "another in a view of its own changes nothing");
    require(b.moveBeside(2, 1, Side::Right) && near(at(b, 1).height(), BenQ.height()), "one beside it, they share the view");
    require(b.widen(2, 0.3) && near(at(b, 2).width(), BenQ.width() * 0.3) && near(at(b, 1).width(), BenQ.width() * 0.7), "the wheel gives one a width and the other the rest");
    require(b.remove(2) && near(at(b, 1).width(), BenQ.width()), "alone again, it fills the view");
    // Alone and narrow, it trades places with one of a pair.
    require(b.widen(1, 0.5), "half as wide");
    (void)b.add(window(2), 1);
    (void)b.add(window(3), 2);
    require(b.moveBeside(3, 2, Side::Right) && b.swap(1, 2), "the two trade places");
    require(near(at(b, 2).width(), BenQ.width()), "the one that came fills the view");
    require(b.remove(3) && near(at(b, 1).width(), BenQ.width()), "and its size went as it came to share one");
    whole(b);
}

// One alone in its view, stood in a part of it.
void stands()
{
    Layout b = board();
    b.setOpens(Books::Opens::Alone);
    b.setSizesAlone(true);
    (void)b.add(window(1));
    const auto is = [&](WindowId id, double x, double y, double w, double h) {
        const QRectF part(BenQ.left() + x * BenQ.width(), BenQ.top() + y * BenQ.height(), w * BenQ.width(), h * BenQ.height());
        const QRectF has = at(b, id);
        return near(has.left(), part.left()) && near(has.top(), part.top()) && near(has.width(), part.width()) && near(has.height(), part.height());
    };
    require(!b.stepAlone(1, Side::Above) && !b.stepAlone(1, Side::Below), "full, up and down are not steps in its view");
    require(b.stepAlone(1, Side::Left) && is(1, 0, 0, .5, 1), "left from full: the left half");
    require(!b.stepAlone(1, Side::Left), "and no further");
    require(b.stepAlone(1, Side::Above) && is(1, 0, 0, .5, .5), "up: its top quarter");
    require(b.stepAlone(1, Side::Above) && is(1, 0, 0, 1, 1) && !b.stepAlone(1, Side::Above), "up again: full, and no further");
    require(b.stepAlone(1, Side::Left) && b.stepAlone(1, Side::Above) && is(1, 0, 0, .5, .5), "and from full to that quarter again");
    require(b.stepAlone(1, Side::Right) && is(1, .5, 0, .5, .5), "right: straight across");
    require(b.stepAlone(1, Side::Below) && is(1, .5, 0, .5, 1), "down: the half again");
    require(b.stepAlone(1, Side::Below) && is(1, .5, .5, .5, .5), "and its bottom quarter");
    Layout kept = board();
    kept.setSizesAlone(true);
    kept.restore(b.save());
    (void)kept.add(window(1));
    require(near(at(kept, 1).left(), BenQ.center().x()) && near(at(kept, 1).top(), BenQ.center().y()), "saved, it comes back there");
    require(b.stepAlone(1, Side::Above) && b.stepAlone(1, Side::Left) && is(1, .25, 0, .5, 1), "the other way from a half: the middle, as wide");
    require(!b.stepAlone(1, Side::Below), "nothing is below the middle");
    require(b.stepAlone(1, Side::Left) && is(1, 0, 0, .5, 1), "on again: the half on that side");
    require(b.stepAlone(1, Side::Right) && is(1, .25, 0, .5, 1) && b.stepAlone(1, Side::Right) && is(1, .5, 0, .5, 1), "and back the same way");
    require(b.stepAlone(1, Side::Left) && b.stepAlone(1, Side::Above) && is(1, 0, 0, 1, 1), "up from the middle: full");

    // At the display's edge only the other sides are pulled, and that edge stays.
    require(b.standAlone(1, Stand{QSizeF(.5, 1.0), 0.0, .5}), "stood at the left");
    for (const Divider &line : b.edges()) require(line.edge() != Side::Left, "no edge to pull at the display's own");
    for (const Divider &line : b.edges())
        if (line.edge() == Side::Right) {
            (void)b.drag(line, BenQ.left() + BenQ.width() * 2 / 3 + 4);
            break;
        }
    require(is(1, 0, 0, 2.0 / 3, 1), "pulled out from there, its left stays");
    require(b.widen(1, .5) && is(1, 0, 0, .5, 1), "by the wheel too");

    // One beside it set below leaves it no empty half: the two have the view.
    (void)b.add(window(2), 1);
    require(b.moveBeside(2, 1, Side::Below) && is(1, 0, 0, 1, .5) && is(2, 0, .5, 1, .5), "one below it");
    require(b.standAlone(1, Stand{QSizeF(.5, 1.0), 0.0, .5}) && is(1, 0, 0, .5, .5) && is(2, 0, .5, .5, .5), "given a half, the two share it");
    require(b.widen(2, .6) && near(at(b, 1).width(), .6 * BenQ.width()), "the book is sized as one");
    require(b.edges().size() == 1, "by the one side that is not at the display's edge");
    require(b.widen(2, .5) && b.remove(1) && is(2, 0, 0, .5, 1), "the one left keeps the half");

    // Set over or under another each keeps a useful height, and a third that
    // cannot goes beside.
    Layout low = board(QRectF(5, 29, 1270, 766));
    (void)low.add(window(1));
    (void)low.add(window(2), 1);
    (void)low.add(window(3), 2);
    require(low.moveBeside(2, 1, Side::Below) && near(at(low, 1).height(), at(low, 2).height()), "two high");
    require(!low.moveBeside(3, 1, Side::Below), "not three on a low display");
    low.update(3, QString(), QSizeF(300, 600));
    require(!low.moveBeside(1, 3, Side::Below) && low.moveBeside(1, 3, Side::Right), "nor a strip under one that needs the height, but beside it");
    Layout tall = board();
    for (int i = 1; i <= 3; ++i) (void)tall.add(window(i), WindowId(i - 1));
    require(tall.moveBeside(2, 1, Side::Below) && tall.moveBeside(3, 1, Side::Below), "three on a high one");

    // And one of a pair that goes over the other leaves it no empty half.
    (void)b.add(window(3), 2);
    require(b.moveBeside(3, 2, Side::Left) && is(3, 0, 0, .5, 1) && is(2, .5, 0, .5, 1), "a pair");
    require(b.moveBeside(3, 2, Side::Above) && is(3, 0, 0, 1, .5) && is(2, 0, .5, 1, .5), "over the other, the two have the view");
    b.putAway(2);
    require(is(3, 0, 0, 1, 1), "and the one left has all of it");
    (void)b.add(window(2));
    require(b.standAlone(2, Stand{QSizeF(.5, 1.0), 1.0, .5}) && is(3, .5, 0, .5, .5), "sized by hand, the book keeps that");
    b.putAway(2);
    require(is(3, .5, 0, .5, 1), "one of the two put away, the other keeps the half");
    (void)b.add(window(2));
    require(is(3, .5, 0, .5, .5) && is(2, .5, .5, .5, .5), "and shares it as it comes back");
    (void)b.add(window(4), 2);
    require(b.stepAlone(4, Side::Left) && b.swap(4, 3) && is(4, .5, 0, .5, .5), "one that trades places into it changes nothing of it");
    require(b.swap(3, 4) && is(3, .5, 0, .5, .5) && is(2, .5, .5, .5, .5), "nor as it leaves");
    require(b.swap(3, 2) && is(2, .5, 0, .5, .5) && is(3, .5, .5, .5, .5), "the two trade places and keep the half");
    require(b.swap(3, 2) && is(3, .5, 0, .5, .5), "and back");
    b.setSizesAlone(false);
    require(is(3, 0, 0, 1, .5), "where nothing is sized by hand they fill the view");
}

// Dragged past where it stops, a line names the windows that stop it.
void aLineSaysWhoStopsIt()
{
    Layout b = board();
    (void)b.add(window(1, {600, 300}), NoWindow);
    (void)b.add(window(2, {500, 300}), 1);
    (void)b.add(window(3, {900, 300}), 2);
    (void)b.add(window(4, {500, 300}), 3);
    require(b.books()->views().size() == 1, "the four are not one run");
    Divider line = b.dividers().first();
    line.at = b.drag(line, line.at - 100.0);
    require(b.stopping(line, line.at, 8.0).isEmpty(), "a line that follows the hand is stopped");
    // The third is as wide as the first, out of view.
    line.at = b.drag(line, 100.0);
    require(b.stopping(line, 100.0, 8.0) == QList<WindowId>{3}, "the one out of view does not stop it");
    require(b.stopping(line, line.at - 5.0, 8.0).isEmpty(), "a hand's shake is a stop");
    line.at = b.drag(line, 2100.0);
    require(b.stopping(line, 2100.0, 8.0) == QList<WindowId>({2, 4}), "both that stop it are not named");
    // An app that asks for next to nothing is not what stops it.
    Layout c = board();
    (void)c.add(window(1, {0, 0}), NoWindow);
    (void)c.add(window(2, {500, 300}), 1);
    Divider only = c.dividers().first();
    only.at = c.drag(only, 20.0);
    require(c.stopping(only, 20.0, 8.0).isEmpty(), "an app is named for the Board's own least");
    // Between rows, the one the hand presses on.
    (void)c.add(window(3, {300, 600}), 2);
    require(c.moveBeside(3, 2, Side::Below), "no row below");
    for (Divider row : c.dividers()) {
        if (row.axis != Axis::Down) continue;
        row.at = c.drag(row, 1370.0);
        require(c.stopping(row, 1370.0, 8.0) == QList<WindowId>{3}, "the lower row does not stop it");
        row.at = c.drag(row, 40.0);
        require(c.stopping(row, 40.0, 8.0) == QList<WindowId>{2}, "the upper row does not stop it");
    }
}

int main()
{
    alone();
    stands();
    opening();
    joinsBefore();
    landsInAnotherView();
    placeStaysOpen();
    lines();
    aLineSaysWhoStopsIt();
    returning();
    drops();
    saved();
    staysPut();
    lands();
    putBack();
    ultrawide();
    for (quint32 seed = 1; seed <= 3; ++seed) anything(seed);
    for (quint32 seed = 1; seed <= 3; ++seed) inHand(seed);
    std::cout << "Board whole views checks passed\n";
    return 0;
}
