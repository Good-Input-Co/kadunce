/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "BoardView.h"

#include <cstdlib>
#include <iostream>

namespace
{
using namespace Kadunce::Board;

void require(bool condition, const char *message)
{
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(double a, double b)
{
    return std::abs(a - b) < 0.01;
}

bool same(QRectF a, QRectF b)
{
    return near(a.left(), b.left()) && near(a.top(), b.top()) && near(a.width(), b.width()) && near(a.height(), b.height());
}

// The BenQ's work area at its scale, in logical pixels.
const QRectF BenQ(0, 0, 2174, 1367);

Arrival window(WindowId id, QSizeF minimum = QSizeF(300, 200))
{
    return Arrival{id, minimum, QStringLiteral("app%1").arg(id), QString()};
}

// 1 and 2 share the screen in halves; 3 would have made a quarter, so the
// Board grew a half-screen column for it.
Layout grownBoard()
{
    Layout board(BenQ, 8);
    board.setUseful(Layout::UsefulSize);
    board.add(window(1));
    board.add(window(2), 1);
    board.add(window(3), 2);
    return board;
}

void anArrivalWithoutUsefulRoomGrowsTheBoard()
{
    Layout board(BenQ, 8);
    board.setUseful(Layout::UsefulSize);
    board.add(window(1));
    board.add(window(2), 1);
    QHash<WindowId, QRectF> was;
    for (WindowId id : {1, 2}) was.insert(id, board.rectOf(board.placeOf(id)));
    require(near(board.bounds().width(), BenQ.width()), "Splitting into halves grew the Board");
    require(same(was[1], QRectF(0, 0, BenQ.width() / 2, BenQ.height())), "The first split is not halves side by side");
    board.add(window(3), 2);
    require(near(board.bounds().width(), BenQ.width() * 1.5), "The Board did not grow by half a screen");
    for (WindowId id : {1, 2}) require(same(board.rectOf(board.placeOf(id)), was[id]), "Growing the Board moved a window");
    require(same(board.rectOf(board.placeOf(3)), QRectF(BenQ.width(), 0, BenQ.width() / 2, BenQ.height())),
            "The new column is not full height at the Board's end");
}

void arrivalsNeverMakeQuarters()
{
    Layout board = grownBoard();
    for (WindowId id = 4; id <= 8; ++id) board.add(window(id), id - 1);
    for (WindowId id = 1; id <= 8; ++id)
        require(near(board.rectOf(board.placeOf(id)).height(), BenQ.height()), "An arrival made a quarter");
    require(near(board.bounds().width(), BenQ.width() * 4), "Each arrival did not add a half-screen column");
    // By hand, a quarter is still one drop away.
    require(board.moveBeside(8, 7, Side::Below), "A window could not be set below another by hand");
    require(near(board.rectOf(board.placeOf(8)).height(), BenQ.height() / 2), "A drop below did not make a quarter");
}

void aBigAppGetsAColumnItsSize()
{
    Layout board(BenQ, 8);
    board.setUseful(Layout::UsefulSize);
    board.add(window(1));
    board.add(window(2, QSizeF(1400, 900)), 1);
    require(near(board.rectOf(board.placeOf(2)).width(), 1400 + board.gap()), "A big app's column is not its minimum width and its gap");
    require(near(board.rectOf(board.placeOf(1)).width(), BenQ.width()), "The window in use was split for a big app");
}

void closingAGrownColumnClosesUpAndFillsTheScreen()
{
    Layout board = grownBoard();
    const Layout before = [] {
        Layout b(BenQ, 8);
        b.setUseful(Layout::UsefulSize);
        b.add(window(1));
        b.add(window(2), 1);
        return b;
    }();
    board.remove(3);
    require(near(board.bounds().width(), BenQ.width()), "The Board did not shrink back");
    for (WindowId id : {1, 2})
        require(same(board.rectOf(board.placeOf(id)), before.rectOf(before.placeOf(id))), "Opening and closing changed the Board");
    Layout other = grownBoard();
    other.remove(1);
    require(near(other.bounds().width(), BenQ.width()), "A Board narrower than its display was left");
    require(near(other.rectOf(other.placeOf(3)).width(), BenQ.width() / 2), "Columns did not widen together to fill the display");
}

void aWindowSetAtTheBoardsEndOpensAColumnThere()
{
    Layout board = grownBoard();
    require(board.move(1, board.root(), Side::Right), "A window was not set at the Board's right end");
    require(near(board.bounds().width(), BenQ.width() * 1.5), "Setting a window at the end changed the Board's width");
    double x = 0;
    for (WindowId id : {2, 3, 1}) {
        const QRectF r = board.rectOf(board.placeOf(id));
        require(same(r, QRectF(x, 0, BenQ.width() / 2, BenQ.height())), "A column narrowed or moved out of order");
        x += r.width();
    }
    require(board.move(1, board.root(), Side::Left), "A window was not set at the Board's left end");
    require(near(board.rectOf(board.placeOf(1)).left(), 0) && near(board.rectOf(board.placeOf(1)).width(), BenQ.width() / 2),
            "A window set at the left end is not the first half-screen column");
}

void pagingRestsOnColumnsAndStopsAtTheEnds()
{
    const Layout board = grownBoard();
    View view;
    require(!view.previous(board), "The view moved before the Board's start");
    require(view.next(board), "The view did not move to the next screenful");
    require(near(view.offset(), BenQ.width() / 2), "The next screenful does not show the new column whole");
    require(view.fullyShown(board, board.rectOf(board.placeOf(3))), "The new column is not on screen");
    require(view.fullyShown(board, board.rectOf(board.placeOf(2))), "The view did not keep what still fits");
    require(!view.next(board), "The view moved past the Board's end");
    require(view.previous(board) && near(view.offset(), 0), "The view did not come back to the start");
}

void eveningGivesEveryColumnAHalf()
{
    const double half = BenQ.width() / 2;
    Layout board = grownBoard();
    board.add(window(4), 3);
    require(!board.even(), "Columns already even were changed");
    for (const auto &[line, by] : {std::pair<int, double>{0, 300}, {2, -260}}) {
        const auto held = board.dividers().at(line);
        board.drag(held, held.at + by);
    }
    View view;
    view.setOffset(board, half + 300);
    require(board.even(), "Uneven columns were left so");
    view.rest(board);
    for (WindowId id : {1, 2, 3, 4})
        require(near(board.rectOf(board.placeOf(id)).width(), half), "A column is not half a screen");
    require(near(view.offset(), half), "The view does not rest where a column begins");

    // One that needs more keeps it, and two that fit one screen fill it.
    board.update(2, QString(), QSizeF(half + 192, 200));
    require(board.even() && near(board.rectOf(board.placeOf(2)).width(), half + 200), "A column is thinner than its app needs");
    Layout two(BenQ, 8);
    two.setUseful(Layout::UsefulSize);
    two.add(window(1));
    two.add(window(2), 1);
    const auto line = two.dividers().first();
    two.drag(line, line.at + 200);
    require(two.even() && near(two.bounds().width(), BenQ.width()) && near(two.rectOf(two.placeOf(1)).width(), half),
            "Two columns on one screen are not halves of it");
}

void revealingMovesOnlyWhenNeeded()
{
    const Layout board = grownBoard();
    View view;
    require(!view.reveal(board, WindowId(2)), "Picking a window on screen moved the view");
    require(view.reveal(board, WindowId(3)) && view.fullyShown(board, board.rectOf(board.placeOf(3))),
            "Picking a window off screen did not show it");
    require(!view.reveal(board, WindowId(2)), "Picking a window still on screen moved the view");
    require(view.reveal(board, WindowId(1)) && near(view.offset(), 0), "Picking the first window did not return to it");
}

void aGrownBoardComesBackAfterARestart()
{
    const Layout board = grownBoard();
    Layout later(BenQ, 8);
    later.setUseful(Layout::UsefulSize);
    later.restore(board.save());
    for (WindowId id : {3, 2, 1}) later.add(window(id));
    require(near(later.bounds().width(), board.bounds().width()), "A grown Board came back the display's width");
    for (WindowId id : {1, 2, 3})
        require(same(later.rectOf(later.placeOf(id)), board.rectOf(board.placeOf(id))), "A grown Board did not come back as it was");
}

void aCardEndsWithAWindowThatIsAlreadySmaller()
{
    // Whole to a half: the window draws the half before its place gets there.
    require(cardEnds({1100, 704}, {625, 704}, {625, 704}) == QSizeF(625, 704), "A card was wider than its window, which had drawn its half");
    require(cardEnds({640, 704}, {1260, 704}, {625, 704}) == QSizeF(640, 704), "A window yet to draw its half was not cut by its place");
    // A half to the whole: its place opens ahead of it.
    require(cardEnds({900, 704}, {625, 704}, {1260, 704}) == QSizeF(900, 704), "A growing card did not take its place's width");
    // Narrower and taller: each way for itself.
    require(cardEnds({1000, 500}, {625, 347}, {625, 704}) == QSizeF(625, 500), "A card narrower and taller did not end each way for itself");
}

void aCardGrowsOnceItsWindowHas()
{
    const QRectF whole(5, 29, 1270, 704);
    // Its neighbour closed: it stands still, at either side.
    require(beforeItGrows({650, 29, 625, 704}, whole, .5, true) == QRectF(650, 29, 625, 704), "A card slid away before it grew");
    require(beforeItGrows({5, 29, 625, 704}, whole, 1, true) == QRectF(5, 29, 625, 704), "A card grew before its window did");
    // Wider but lower: it gets lower meanwhile.
    require(beforeItGrows({5, 29, 625, 704}, {5, 29, 1270, 352}, 1, true) == QRectF(5, 29, 625, 352), "A card did not get lower as it waited to widen");
    // From elsewhere: it goes there at its own size.
    require(beforeItGrows({1300, 29, 625, 704}, whole, 1, true) == QRectF(5, 29, 625, 704), "A card from another view waited there");
    // Long enough waited for, it goes to its place as it is.
    require(beforeItGrows({650, 29, 625, 704}, whole, 1, false) == QRectF(5, 29, 625, 704), "A card whose window never grew stayed away from its place");
    // Let go smaller than its window, it comes to that size and no further.
    require(beforeItGrows({400, 300, 500, 564}, whole, 1, false, {625, 704}) == QRectF(5, 29, 625, 704), "A card set down did not take its window's size");
    require(grows({625, 704}, {1270, 352}) && !grows({1270, 704}, {625, 704}), "What grows was mistaken");
}
}

int main()
{
    aCardGrowsOnceItsWindowHas();
    aCardEndsWithAWindowThatIsAlreadySmaller();
    anArrivalWithoutUsefulRoomGrowsTheBoard();
    arrivalsNeverMakeQuarters();
    aWindowSetAtTheBoardsEndOpensAColumnThere();
    aBigAppGetsAColumnItsSize();
    closingAGrownColumnClosesUpAndFillsTheScreen();
    pagingRestsOnColumnsAndStopsAtTheEnds();
    eveningGivesEveryColumnAHalf();
    revealingMovesOnlyWhenNeeded();
    aGrownBoardComesBackAfterARestart();
    std::cout << "Board view checks passed\n";
    return 0;
}
