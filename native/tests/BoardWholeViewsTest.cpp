/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "BoardView.h"

#include <cstdlib>
#include <iostream>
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

// The tree holds together, and no place crosses the edge of a view.
void whole(const Layout &layout)
{
    double area = 0.0;
    for (NodeId place : layout.places()) {
        const QRectF r = layout.rectOf(place);
        const double from = (r.left() - layout.area().left()) / layout.area().width();
        const double to = (r.right() - layout.area().left()) / layout.area().width();
        require(std::floor(from + 1e-6) == std::ceil(to - 1e-6) - 1.0, "a place is cut by the edge of a view");
        area += r.width() * r.height();
        const Node *n = layout.node(place);
        require(n->parent == NoNode ? place == layout.root() : layout.node(n->parent) && layout.node(n->parent)->children.contains(place), "a place not in its nest");
    }
    if (layout.isEmpty()) return;
    const double views = layout.books()->views().size();
    require(near(layout.bounds().width(), views * layout.area().width()), "the Board is as wide as its views");
    if (layout.books()->most() < 3) require(std::abs(area / (layout.bounds().width() * layout.area().height()) - 1.0) < 1e-4, "the views are filled");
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
    (void)b.add(window(4), 1);
    whole(b);
    require(b.viewOf(4) == 1 && b.viewOf(3) == 2, "a new view opens right after the one in use");

    View view;
    require(view.reveal(b, 4) && near(view.offset(), 2184), "the view turns to it");
    require(view.fullyShown(b, at(b, 4)), "and shows all of it");
    require(view.next(b) && near(view.offset(), 4368) && !view.next(b), "a view at a time to the end");
    require(view.previous(b) && view.previous(b) && near(view.offset(), 0) && !view.previous(b), "and back");
    require(view.restingPlaces(b).size() == 3, "it rests on whole views alone");
}

void lines()
{
    Layout b = board();
    for (WindowId id = 1; id <= 4; ++id) (void)b.add(window(id), id - 1);
    require(b.dividers().size() == 2, "no line between two views");
    const Divider line = b.dividers().last();
    require(near(line.at, 5 + 2184 + 1092), "the second view's line");
    const double to = b.drag(line, line.at + 300);
    require(near(to, line.at + 300) && near(at(b, 3).width(), 1392) && near(at(b, 4).width(), 792), "a line trades between two books");
    require(near(at(b, 1).width(), 1092), "and leaves the other view alone");
    require(near(b.drag(b.dividers().last(), line.at + 12), line.at), "it settles at the half");
    (void)b.drag(b.dividers().first(), 900);
    require(b.even(1) && near(at(b, 1).width(), 1092), "evened");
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
    require(near(at(b, 2).width(), 2184), "the other fills the view");
    b.putAway(2);
    require(b.books()->views().size() == 1, "the view closes up");
    (void)b.add(window(2), 3);
    (void)b.add(window(1), 3);
    whole(b);
    require(near(at(b, 1).width(), width) && b.viewOf(1) == 0 && b.viewOf(2) == 0, "a pair comes back as it was");
}

void drops()
{
    Layout b = board();
    for (WindowId id = 1; id <= 4; ++id) (void)b.add(window(id), id - 1);
    require(!b.offers(window(9), b.placeOf(1), Side::Left), "no third book in a view");
    require(b.offers(window(9), b.placeOf(1), Side::Above), "but above one, yes");
    require(b.moveToEdge(4, 1, Side::Left) && b.viewOf(4) == 0 && b.viewOf(1) == 1, "a view of its own at a full one's edge");
    require(b.moveToEdge(3, 4, Side::Right) && b.viewOf(3) == 0, "that side's book where there is room");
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
    require(dealt.books()->views().size() == 2 && dealt.waitingPlaces().size() == 4, "an uneven row is dealt into whole views");
}

void staysPut()
{
    Layout b = board(BenQ);
    View view;
    for (WindowId id = 1; id <= 6; ++id) (void)b.add(window(id), id - 1);
    view.settle(b);
    require(view.reveal(b, 3) && near(view.offset(), 2184), "the second view");
    b.setArea(QRectF(0, 0, 2000, 1354));
    view.settle(b);
    require(near(view.offset(), 2000), "a narrower display still shows that view, whole");
    (void)b.remove(1);
    (void)b.remove(2);
    view.settle(b);
    require(near(view.offset(), 0) && b.viewOf(3) == 0, "a view gone from before it leaves it on screen");
    b.update(4, QString(), QSizeF(1900, 200));
    b.makeRoomFor(4);
    view.settle(b, 4);
    require(b.viewOf(4) == 1 && near(view.offset(), 2000), "the one in use is followed to a view of its own");
    (void)b.remove(4);
    view.settle(b);
    require(near(view.offset(), 2000), "a view gone shows the next");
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
    require(b.books()->views().size() == 2, "parted where the view holds two");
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
                break;
            }
            }
            whole(b);
        }
    }
}
}

int main()
{
    opening();
    lines();
    returning();
    drops();
    saved();
    staysPut();
    lands();
    ultrawide();
    for (quint32 seed = 1; seed <= 3; ++seed) anything(seed);
    std::cout << "Board whole views checks passed\n";
    return 0;
}
