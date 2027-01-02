/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "BoardHandTravel.h"
#include "BoardSpread.h"
#include "StackBars.h"

#include <cstdlib>
#include <iostream>

namespace
{
using namespace Kadunce;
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

// A 3840 x 2560 monitor's work area at 175 %, in logical pixels.
const QRectF Monitor(1280, 24, 2174, 1367);

Layout boardOf(int windows)
{
    Layout board(Monitor);
    board.setUseful(Layout::UsefulSize);
    for (int i = 1; i <= windows; ++i)
        (void)board.add(Arrival{WindowId(i), QSizeF(300, 200), QString(), QString()}, WindowId(i - 1));
    return board;
}

double leftmost(const Layout &board, const Spread &spread)
{
    double left = 1e9;
    for (const Slot &slot : board.placed()) left = std::min(left, spread.toScreen(board, slot.rect).left());
    return left;
}
double rightmost(const Layout &board, const Spread &spread)
{
    double right = -1e9;
    for (const Slot &slot : board.placed()) right = std::max(right, spread.toScreen(board, slot.rect).right());
    return right;
}
}

int main()
{
    // A short Board opens whole, centred, and never larger than Widest.
    {
        const Layout board = boardOf(2);
        View view;
        Spread spread;
        spread.open(board, view);
        require(near(spread.scale(), Spread::Widest), "a screenful is drawn at the widest");
        require(near(leftmost(board, spread) - Monitor.left(), Monitor.right() - rightmost(board, spread)), "centred");
        require(!spread.slide(board, 300), "a Board shown whole does not slide");
        require(!spread.showsNames(), "a readable Board shows its windows");
    }
    // A Board of two screenfuls still opens whole.
    {
        const Layout board = boardOf(4);
        Spread spread;
        spread.open(board, View());
        require(spread.scale() >= Spread::Readable, "two screenfuls are readable");
        require(leftmost(board, spread) >= Monitor.left() && rightmost(board, spread) <= Monitor.right(), "both ends show");
    }
    // A long Board opens near where the display stood, not shrunk to fit.
    {
        const Layout board = boardOf(12);
        View view;
        view.setOffset(board, 5000);
        const double looking = view.shown(board).center().x();
        Spread spread;
        spread.open(board, view);
        require(near(spread.scale(), Spread::Near), "a long Board opens near");
        require(near(spread.toScreen(board, QRectF(looking, 100, 0, 0)).x(), Monitor.center().x()), "around the view");
        // It slides to its ends and no further.
        require(spread.slide(board, 1e6), "slides to the start");
        require(leftmost(board, spread) > Monitor.left() && leftmost(board, spread) < Monitor.left() + 120, "stops at the start");
        require(!spread.slide(board, 50), "goes no further");
        require(spread.slide(board, -1e6), "slides to the end");
        require(rightmost(board, spread) < Monitor.right() && rightmost(board, spread) > Monitor.right() - 120, "stops at the end");
    }
    // The window the keys acted on gone, they go on with the one in the middle.
    {
        Layout board = boardOf(3);
        Spread spread;
        spread.open(board, View());
        spread.selected = 2;
        spread.follow(board);
        require(spread.selected == 2, "one still there stays chosen");
        board.remove(2);
        spread.follow(board);
        require(board.contains(spread.selected), "with it gone, another is chosen");
    }
    // It is the neighbour of the one that went, not another as near the middle.
    {
        Layout board = boardOf(3);
        Spread spread;
        spread.open(board, View());
        const QList<WindowId> row = board.windows();
        for (const auto &[gone, next] : {std::pair{row[2], row[1]}, std::pair{row[1], row[2]}, std::pair{row[0], row[1]}}) {
            Layout left = board;
            Spread there = spread;
            there.selected = gone;
            const WindowId beside = there.beside(left);
            left.remove(gone);
            there.follow(left, beside);
            require(there.selected == next, "the keys go on with the one beside it");
        }
    }
    // Zooming keeps what is under the pointer there, and has a floor.
    {
        const Layout board = boardOf(30);
        View view;
        view.setOffset(board, 9000);
        Spread spread;
        spread.open(board, view);
        const QPointF at(Monitor.left() + 700, Monitor.top() + 500);
        const QPointF held = spread.toBoard(board, at);
        require(spread.zoom(board, 0.8, at), "zooms out");
        const QPointF after = spread.toBoard(board, at);
        require(near(held.x(), after.x()), "the Board stays under the pointer");
        for (int i = 0; i < 40; ++i) (void)spread.zoom(board, 0.8, at);
        require(near(spread.scale(), Spread::Farthest), "never smaller than its floor");
        require(spread.showsNames(), "small cards show their names");
        require(spread.slide(board, 200) || spread.slide(board, -200), "a Board past its floor slides");
        for (int i = 0; i < 40; ++i) (void)spread.zoom(board, 1.25, at);
        require(near(spread.scale(), Spread::Closest), "nor larger than its ceiling");
    }
    // A Board that fits farther out than the floor shows whole.
    {
        const Layout board = boardOf(8);
        Spread spread;
        spread.open(board, View());
        for (int i = 0; i < 40; ++i) (void)spread.zoom(board, 0.8, Monitor.center());
        require(leftmost(board, spread) >= Monitor.left() && rightmost(board, spread) <= Monitor.right(), "zoomed out, whole");
    }
    // The keys walk the windows and bring each into view.
    {
        const Layout board = boardOf(12);
        Spread spread;
        spread.open(board, View());
        spread.selected = 1;
        for (int i = 0; i < 11; ++i) {
            require(spread.step(board, Side::Right), "a window to the right");
            const QRectF drawn = spread.toScreen(board, board.rectOf(board.placeOf(spread.selected)));
            require(drawn.left() >= Monitor.left() && drawn.right() <= Monitor.right(), "it is on screen");
        }
        require(!spread.step(board, Side::Right), "the last has no neighbour");
        require(spread.byKeys, "the keys were used");
    }
    // What is under a point, and nothing beside the Board.
    {
        const Layout board = boardOf(2);
        Spread spread;
        spread.open(board, View());
        for (const Slot &slot : board.placed())
            require(spread.at(board, spread.toScreen(board, slot.rect).center()) == slot.window, "the window drawn there");
        require(spread.at(board, Monitor.topLeft() + QPointF(5, 5)) == NoWindow, "nothing beside the Board");
    }
    // A Stack's cards stand inside its one place, each behind showing its title
    // bar over the one before, a little narrower, down to the place's end.
    {
        for (const QRectF &place : {QRectF(100, 50, 600, 900), QRectF(100, 50, 600, 440), QRectF(100, 50, 120, 90)})
            for (int size = 1; size <= 7; ++size)
                for (int start = 0; start <= std::max(0, size - StackBars::Shown); ++start) {
                    const StackBars bars{place, size, start};
                    QRectF before;
                    for (int index = start; index <= bars.last(); ++index) {
                        const QRectF card = bars.card(index);
                        require(place.adjusted(-0.01, -0.01, 0.01, 0.01).contains(card), "a card stays in the Stack's place");
                        require(near(card.bottom(), place.bottom()), "and reaches its end");
                        if (index > start) {
                            require(near(before.top() - card.top(), bars.height()) && card.width() < before.width(), "and shows its title bar");
                            require(card.left() > before.left() && card.right() < before.right(), "narrower at both sides");
                        }
                        if (size > 1) require(bars.at(bars.bar(index).center()) == index, "which is found under the hand");
                        before = card;
                    }
                    require(bars.shown() == std::min(size, 4) && near(before.top(), place.top() + bars.edges() * bars.edgeHeight()), "four at a time, the last at the place's top");
                    // An edge each for up to three more, which are the last one's to the hand.
                    require(bars.edges() == std::clamp(size - 4 - start, 0, 3), "an edge for each of the rest, to three");
                    for (int past = 1; past <= bars.edges(); ++past) {
                        const QRectF card = bars.card(bars.last() + past);
                        require(bars.edge(bars.last() + past) && near(before.top() - card.top(), bars.edgeHeight()) && card.width() < before.width() && card.top() >= place.top() - 0.01, "each a little higher and narrower");
                        require(bars.at(QPointF(card.center().x(), card.top() + 1.0)) == bars.last(), "and the last top's to hold");
                        before = card;
                    }
                    require(!bars.edge(bars.last()) && near(before.top(), place.top()), "up to the place's top");
                    require(!bars.at(QPointF(place.center().x(), place.bottom() - 1.0)), "the front card itself is no title bar");
                }
        require(near(StackBars{QRectF(0, 0, 600, 900), 3}.height(), 30.0) && near(StackBars{QRectF(0, 0, 600, 200), 3}.height(), 20.0), "lower on a small card");
        require(StackBars{Monitor, 1}.card(0) == Monitor, "a lone card is not moved");
        require(StackBars{Monitor, 3, 0, 0.0}.card(0) == Monitor && StackBars{Monitor, 3, 0, 0.0}.card(2) == Monitor, "nor any before Spread opens");
        // Let go over them, a card goes in where the hand is: in front of the
        // first at the lowest, behind the last shown at the top or just over it.
        const QRectF place(100, 50, 600, 900);
        const StackBars bars{place, 6, 1};
        require(bars.takes(QPointF(300, 54 + 4 * 30 - 1)) == 1 && bars.takes(QPointF(300, 51)) == 4 && bars.takes(QPointF(300, 40)) == 4, "at its place");
        require(!bars.takes(QPointF(300, 54 + 4 * 30 + 1)) && !bars.takes(QPointF(300, 20)) && !bars.takes(QPointF(90, 60)), "and nowhere else");
        require(StackBars::startFor(5, 6) == 2 && StackBars::startFor(5, 3) == 0 && StackBars::startFor(-1, 9) == 0, "the last shown is the last there is");
    }
    // A wheel's notch turns it by one book, which stands in the middle, and
    // back the same way; at an end it rests as far as the Board goes.
    {
        const Layout board = boardOf(9);
        Spread spread;
        spread.open(board, View());
        while (spread.turn(board, -1)) { }
        QList<double> rests{spread.centre()};
        while (spread.turn(board, 1)) rests.append(spread.centre());
        const auto all = board.rects();
        for (qsizetype i = 1; i + 1 < rests.size(); ++i)
            require(std::any_of(all.cbegin(), all.cend(), [&](const QRectF &r) { return near(r.center().x(), rests[i]); }), "a notch lands on a book");
        require(rests.size() >= 5, "and passes none");
        for (qsizetype i = rests.size() - 2; i >= 0; --i) {
            require(spread.turn(board, -1), "a notch back");
            require(near(spread.centre(), rests[i]), "to the one before");
        }
    }
    // Where every view is whole, whichever is in the middle stands at the same
    // place and size, full or shared, at an end or not, and the same edge of
    // its neighbours shows at each side.
    {
        // Views alone and runs of books side by side.
        Layout board(QRectF(0, 0, 1280, 800));
        board.setBooks(2);
        const auto add = [&](int id, int after) { return board.add(Arrival{WindowId(id), QSizeF(300, 200), QString(), QString()}, WindowId(after)); };
        for (int id = 1; id <= 5; ++id) (void)add(id, id - 1);
        require(board.moveAlone(4, 3, Side::Right), "one alone");
        const QList<double> places = View().restingPlaces(board);
        require(places.size() >= 4, "several views");
        const double middle = 640.0, edge = 640.0 - 1280.0 * Spread::Near / 2.0;
        QList<double> rests;
        for (double place : places) {
            View view;
            view.setOffset(board, place);
            Spread spread;
            spread.open(board, view);
            require(near(spread.scale(), Spread::Near), "at one size");
            const QRectF shown = spread.toScreen(board, view.shown(board));
            require(near(shown.center().x(), middle) && near(shown.left(), edge), "in the middle, an edge at each side");
            rests.append(spread.centre());
            // Slid a little and let go, it is back.
            Spread slid = spread;
            (void)slid.slide(board, 40);
            slid.rest(board);
            require(near(slid.centre(), rests.last()), "a little: back again");
        }
        Spread spread;
        spread.open(board, View());
        for (qsizetype i = 1; i < rests.size(); ++i) {
            // A flick goes on to the next, however weak.
            require(near(spread.toRest(board, -5), (rests[i - 1] - rests[i]) * spread.scale()), "a flick goes on");
            require(spread.turn(board, 1) && near(spread.centre(), rests[i]), "a notch lands on the next");
        }
        require(!spread.turn(board, 1) && near(spread.toRest(board, -300), 0.0), "and stops at the last");
        for (qsizetype i = rests.size() - 2; i >= 0; --i) require(spread.turn(board, -1) && near(spread.centre(), rests[i]), "and back");
        (void)spread.slide(board, 1e6);
        require(near(spread.centre(), rests.first()), "it slides no further than the first view");
        // The keys bring the whole view that holds a card.
        for (WindowId id : board.windows()) {
            (void)spread.reveal(board, id);
            require(std::any_of(rests.cbegin(), rests.cend(), [&](double at) { return near(at, spread.centre()); }), "a view in the middle");
            const QRectF card = spread.toScreen(board, board.rectOf(board.placeOf(id)));
            require(card.left() >= edge - 1.0 && card.right() <= 1280.0 - edge + 1.0, "and the card in it");
        }
        // As far out as it goes, its ends keep to the display's.
        for (int i = 0; i < 40; ++i) (void)spread.zoom(board, 0.9, QPointF(900, 400));
        (void)spread.slide(board, 1e6);
        require(leftmost(board, spread) > 0.0 && leftmost(board, spread) < 60.0, "far out, its start at the edge");
        (void)spread.slide(board, -1e6);
        require(rightmost(board, spread) < 1280.0 && rightmost(board, spread) > 1220.0, "and its end");
    }
    // The gap between two cards is the desktop's own, a pair's and a view's.
    {
        Layout board(QRectF(0, 0, 1280, 800));
        board.setGap(14);
        board.setBooks(2);
        for (int id = 1; id <= 5; ++id) (void)board.add(Arrival{WindowId(id), QSizeF(300, 200), QString(), QString()}, WindowId(id - 1));
        require(board.moveAlone(4, 3, Side::Right), "one alone");
        Spread spread;
        spread.open(board, View());
        QList<QRectF> cards;
        for (const Slot &slot : board.placed()) cards.append(spread.cardAt(board, slot.rect));
        std::sort(cards.begin(), cards.end(), [](const QRectF &a, const QRectF &b) { return a.left() < b.left(); });
        for (qsizetype i = 1; i < cards.size(); ++i) require(near(cards[i].left() - cards[i - 1].right(), 14.0), "one gutter everywhere");
    }
    // An empty Board opens, holds nothing and answers every ask.
    {
        const Layout board(Monitor);
        Spread spread;
        spread.open(board, View());
        require(spread.at(board, Monitor.center()) == NoWindow, "nothing there");
        require(!spread.step(board, Side::Right), "nothing to step to");
        (void)spread.zoom(board, 0.5, Monitor.center());
        (void)spread.slide(board, 40);
    }
    // A card in the hand (BoardHandTravel.h): a finger that can't reach the very
    // edge still slides the row, faster further out, at every width in use.
    for (const double width : {1280.0, 1440.0, 2194.0, 3840.0}) {
        const double strip = handStrip(width), left = 100.0;
        require(near(handLean(left + width / 2.0, strip, left, width), 0.0), "the middle holds the row");
        require(near(handLean(left + strip + 1.0, strip, left, width), 0.0), "and so does all but the strip");
        require(near(handLean(left + 40.0, strip, left, width), -1.0) && near(handLean(left + width - 40.0, strip, left, width), 1.0),
                "a fingertip's breadth from the edge is all the way out");
        double was = 0.0;
        for (double off = strip - 1.0; off > 40.0; off -= 5.0) {
            const double speed = handSlideSpeed(handLean(left + width - off, strip, left, width), 600.0);
            require(speed > was && speed <= HandSlideFast + 0.01, "further out is faster");
            was = speed;
        }
        require(handSlideSpeed(1.0, 5000.0) > handSlideSpeed(1.0, 1000.0), "held there, a long row goes by sooner");
        // Picked up at the side it slides nothing until carried further out.
        const double narrow = handStripFrom(0.0, left + width - 60.0, left, width);
        require(near(handLean(left + width - 60.0, narrow, left, width), 0.0) && handLean(left + width - 40.0, narrow, left, width) > 0.0,
                "picked up in the strip, it stands");
        require(near(handStripFrom(narrow, left + width / 2.0, left, width), strip), "carried in, the strip is whole again");
    }
    // Pulled below the row it goes out, and stays out over all of the small one.
    require(!handTakesOut(false, 640.0, 640.0, 306.0, 800.0) && handTakesOut(false, 660.0, 640.0, 306.0, 800.0), "past the foot it goes out");
    require(handTakesOut(true, 400.0, 640.0, 306.0, 800.0) && !handTakesOut(true, 300.0, 640.0, 306.0, 800.0), "and back in above the small row");
    require(handTakesOut(false, 799.0, 790.0, 306.0, 800.0), "a tall row leaves room enough to pull below it");
    {
        const Layout board = boardOf(9);
        Spread spread;
        spread.open(board, board.bounds().center().x());
        const double left = spread.room(board, -1), right = spread.room(board, 1);
        require(left > 1.0 && right > 1.0, "there is more on both sides");
        require(near(spread.shifted(right).room(board, 1), 0.0) && near(spread.shifted(-left).room(board, -1), 0.0), "and nothing past the ends");
        require(near(spread.shifted(right + 500.0).room(board, 1), 0.0), "nor from beyond one");
    }
    return EXIT_SUCCESS;
}
