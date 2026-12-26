/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "BoardLayout.h"

#include <QJsonDocument>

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

bool same(QRectF a, QRectF b)
{
    return near(a.left(), b.left()) && near(a.top(), b.top()) && near(a.width(), b.width()) && near(a.height(), b.height());
}

// The BenQ's work area at its scale, in logical pixels.
const QRectF BenQ(0, 0, 2174, 1367);
const QSizeF Small(300, 200);

Arrival window(WindowId id, QSizeF minimum = Small, const QString &app = QString(), const QString &title = QString())
{
    return Arrival{id, minimum, app.isEmpty() ? QStringLiteral("app%1").arg(id) : app, title};
}

QHash<WindowId, QRectF> slotsByWindow(const Layout &layout)
{
    QHash<WindowId, QRectF> out;
    for (const Slot &slot : layout.placed()) out.insert(slot.window, slot.rect);
    return out;
}

void firstWindowFillsTheBoard()
{
    Layout board(BenQ, 8);
    board.add(window(1));
    const auto all = board.placed();
    require(all.size() == 1, "The first window did not get a place");
    require(same(all.first().rect, BenQ.adjusted(4, 4, -4, -4)), "The first window did not fill the Board");
}

void arrivalSplitsTheWindowInUseAlongItsLongerSide()
{
    Layout board(BenQ, 8);
    board.add(window(1));
    board.add(window(2), 1);
    auto at = slotsByWindow(board);
    // The Board is wider than tall: the newcomer goes to the right.
    require(near(at[1].left(), 4) && near(at[2].left(), BenQ.width() / 2 + 4), "A wide place was not split side by side");
    require(near(at[1].width(), at[2].width()), "The split did not halve the place");
    // Each half is taller than wide: the next arrival in the left half goes below it.
    board.add(window(3), 1);
    at = slotsByWindow(board);
    require(near(at[3].left(), at[1].left()) && at[3].top() > at[1].bottom(), "A tall place was not split one above the other");
    require(near(at[1].height(), at[3].height()), "The tall place was not halved");
}

void withNothingInUseTheLastPlaceInViewIsSplit()
{
    Layout board(BenQ, 8);
    board.add(window(1));
    board.add(window(2), 1);
    board.add(window(3), 1);
    // In view: the left nest, whose last place is window 3.
    const NodeId leftNest = board.node(board.placeOf(1))->parent;
    const auto before = slotsByWindow(board);
    board.add(window(4), NoWindow, leftNest);
    const auto after = slotsByWindow(board);
    require(same(before[1], after[1]) && same(before[2], after[2]), "With nothing in use, a place other than the last in view was split");
    require(before[3].adjusted(-4.01, -4.01, 4.01, 4.01).contains(after[4]), "With nothing in use, the last place in view was not split");
    // Nothing in use and nothing framed: the last place on the Board.
    Layout fresh(BenQ, 8);
    fresh.add(window(1));
    fresh.add(window(2), 1);
    fresh.add(window(3));
    const auto at = slotsByWindow(fresh);
    require(at[3].left() >= at[2].left() - 0.01 && at[3].top() > at[2].top(), "The last place was not the one split");
}

void arrivalMovesNothingOutsideTheSplitPlace()
{
    Layout board(BenQ, 8);
    for (WindowId id = 1; id <= 4; ++id) board.add(window(id), id == 1 ? NoWindow : id - 1);
    const auto before = slotsByWindow(board);
    board.add(window(5), 2);
    const auto after = slotsByWindow(board);
    for (WindowId id : {WindowId(1), WindowId(3), WindowId(4)}) {
        require(same(before[id], after[id]), "An arrival moved a window outside the place it split");
    }
    // The two halves and the gap between them are the place that was split.
    require(same(after[2].united(after[5]), before[2]), "The arrival did not take exactly the place it split");
}

void arrivalNeverRemovesAWindow()
{
    Layout board(BenQ, 8);
    for (WindowId id = 1; id <= 12; ++id) board.add(window(id, QSizeF(900, 700)), id == 1 ? NoWindow : id - 1);
    require(board.windows().size() == 12, "An arrival removed a window");
    require(board.placed().size() == 12, "A window lost its place");
}

void closingGivesSpaceToNeighboursAndFolds()
{
    Layout board(BenQ, 8);
    board.add(window(1));
    board.add(window(2), 1);
    board.add(window(3), 2);
    board.add(window(4), 3);
    const auto before = slotsByWindow(board);
    // Window 4 split window 3, which split window 2: closing 4 gives 3 its space back.
    board.remove(4);
    auto after = slotsByWindow(board);
    require(same(before[1], after[1]) && same(before[2], after[2]), "Closing moved a window outside its nest");
    require(after[3].height() > before[3].height() + 1 || after[3].width() > before[3].width() + 1, "The space was not given back");
    // Window 3 alone in its nest after 2 leaves: the nest folds.
    board.remove(2);
    after = slotsByWindow(board);
    require(board.node(board.root())->children.size() == 2, "A nest left with one window did not fold");
    require(same(after[1], before[1]), "Folding moved the window beside it");
    require(near(after[3].left(), before[2].left()) && near(after[3].height(), BenQ.height() - 8), "The folded window did not take its nest's place");
    board.remove(1);
    board.remove(3);
    require(board.isEmpty(), "The Board was not empty after every window left");
}

void minimumsNeverMoveNeighbours()
{
    Layout board(BenQ, 8);
    board.add(window(1, QSizeF(800, 600)));
    board.add(window(2, QSizeF(500, 300)), 1);
    const auto before = slotsByWindow(board);
    // A window wider than any share it could get still only splits the place in use.
    board.add(window(3, QSizeF(1600, 300)), 2);
    const auto after = slotsByWindow(board);
    require(same(before[1], after[1]), "A large minimum moved a neighbour");
    require(after[3].width() < 1600, "The test's window fitted, so it proved nothing");
    require(board.placed().size() == 3, "A window too large for its place lost it");
}

void focusMovesNothing()
{
    Layout board(BenQ, 8);
    for (WindowId id = 1; id <= 5; ++id) board.add(window(id), id == 1 ? NoWindow : 1);
    const auto before = slotsByWindow(board);
    // The engine has no notion of focus beyond where the next window goes:
    // asking where windows are, with any window in use, changes nothing.
    for (WindowId id = 1; id <= 5; ++id) {
        board.add(window(id), id);
        require(same(slotsByWindow(board)[id], before[id]), "Adding a window already placed moved it");
    }
    require(slotsByWindow(board) == before, "Focus changed the Board");
}

void movingBetweenBoardsArrivesAsNew()
{
    Layout benq(BenQ, 8);
    Layout tablet(QRectF(-1280, 0, 1280, 800), 8);
    benq.add(window(1));
    benq.add(window(2), 1);
    tablet.add(window(3));
    benq.remove(2);
    tablet.add(window(2), 3);
    require(!benq.contains(2) && tablet.contains(2), "The window did not move Boards");
    require(same(slotsByWindow(benq)[1], BenQ.adjusted(4, 4, -4, -4)), "The Board it left did not give its space back");
    require(slotsByWindow(tablet)[2].left() > slotsByWindow(tablet)[3].left(), "It did not arrive as a new window does");
}

void savedBoardIsReclaimedByAppAndTitle()
{
    Layout board(BenQ, 8);
    board.add(window(1, Small, QStringLiteral("ferrite"), QStringLiteral("notes.md")));
    board.add(window(2, Small, QStringLiteral("ghostty"), QStringLiteral("shell")), 1);
    board.add(window(3, Small, QStringLiteral("ghostty"), QStringLiteral("build")), 2);
    const auto before = slotsByWindow(board);
    const QJsonObject saved = board.save();

    Layout again(BenQ, 8);
    again.restore(saved);
    require(again.waitingPlaces().size() == 3, "A restored Board did not keep a place for every window");
    require(again.placed().isEmpty(), "A waiting place showed as a window");
    // New window ids after a restart; the build terminal comes back first.
    again.add(window(30, Small, QStringLiteral("ghostty"), QStringLiteral("build")));
    again.add(window(10, Small, QStringLiteral("ferrite"), QStringLiteral("notes.md")));
    const auto after = slotsByWindow(again);
    require(same(after[30], before[3]), "A window did not reclaim the place with its title");
    require(same(after[10], before[1]), "A window did not reclaim its app's place");
    // The shell never comes back: its place goes to its neighbours.
    again.forgetWaiting();
    require(again.waitingPlaces().isEmpty(), "A place was still waiting after it was given away");
    const auto settled = slotsByWindow(again);
    require(settled[30].height() > before[3].height() + 1 || settled[30].width() > before[3].width() + 1,
            "The forgotten place's space was not given to its neighbour");
    require(same(settled[10], before[1]), "Giving away a place moved a window outside its nest");
}

void waitingPlacesTakeNoRoom()
{
    // Five half-screen columns are saved; only the second and the last of
    // their windows come back.
    Layout board(BenQ, 8);
    board.setUseful(Layout::UsefulSize);
    const QStringList apps{QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d"), QStringLiteral("e")};
    for (int i = 0; i < apps.size(); ++i) board.add(window(i + 1, Small, apps[i], apps[i]), i);
    require(board.bounds().width() > BenQ.width() * 2, "Five apps did not make a Board wider than its display");
    Layout kept(BenQ, 8);
    kept.setUseful(Layout::UsefulSize);
    kept.restore(board.save());
    require(kept.withoutWaiting().isEmpty(), "A Board with no window back yet has a place");
    kept.add(window(20, Small, QStringLiteral("b"), QStringLiteral("b")));
    Layout shown = kept.withoutWaiting();
    require(shown.placed().size() == 1 && shown.waitingPlaces().isEmpty() && shown.bounds().width() == BenQ.width(),
            "One window back does not have the display to itself");
    kept.add(window(50, Small, QStringLiteral("e"), QStringLiteral("e")));
    shown = kept.withoutWaiting();
    const auto two = slotsByWindow(shown);
    require(shown.columns().size() == 2 && shown.bounds().width() == BenQ.width() && two[20].right() < two[50].left(),
            "Two windows back are not the two halves of the display, in their order");
    // The third comes back between them, and a new app opens a column.
    kept.add(window(30, Small, QStringLiteral("c"), QStringLiteral("c")));
    kept.add(window(60, Small, QStringLiteral("new"), QStringLiteral("new")), 50);
    shown = kept.withoutWaiting();
    const auto four = slotsByWindow(shown);
    require(four.size() == 4 && four[20].right() < four[30].left() && four[30].right() < four[50].left() && four[50].right() < four[60].left(),
            "A window back late did not take its own place in the order");
    // The rows of a column share what a waiting one kept, as they stood.
    Layout rows(BenQ, 8);
    for (int i = 0; i < 3; ++i) rows.add(window(i + 1, Small, apps[i], apps[i]), i);
    Layout again(BenQ, 8);
    again.restore(rows.save());
    again.add(window(10, Small, apps[0], apps[0]));
    again.add(window(30, Small, apps[2], apps[2]));
    const int before = again.withoutWaiting().changesByHand();
    shown = again.withoutWaiting();
    require(shown.changesByHand() == before, "Leaving waiting places out counted as a change by hand");
    require(shown.swap(10, 30) && shown.changesByHand() == before + 1, "A trade by hand was not counted");
}

void openingAndClosingLeavesTheBoardAsItWas()
{
    // A wide monitor: window 3 joins the row of 1 and 2 beside 2.
    Layout board(QRectF(0, 0, 3440, 1440), 8);
    board.add(window(1));
    board.add(window(2), 1);
    const auto before = slotsByWindow(board);
    board.add(window(3), 2);
    require(board.node(board.root())->children.size() == 3, "A same-way split did not join its nest");
    require(same(slotsByWindow(board)[1], before[1]), "Joining the row moved the window beside it");
    board.remove(3);
    require(slotsByWindow(board) == before, "Opening and closing a window changed the Board");
    // The same after a nest flattens into a row running the same way.
    Layout flat(BenQ, 8);
    flat.add(window(1));
    flat.add(window(2), 1); // across
    flat.add(window(3), 2); // down, in the right half
    flat.add(window(4), 3); // across, inside the lower right
    flat.remove(2); // the right nest folds; 3 and 4 run across like the root
    require(flat.node(flat.root())->children.size() == 3, "A nest folding into one running the same way did not join it");
    const auto row = slotsByWindow(flat);
    flat.add(window(5), 4);
    flat.remove(5);
    require(slotsByWindow(flat) == row, "Opening and closing after a fold changed the Board");
}

void reclaimMatchesTitleThenApp()
{
    Layout board(BenQ, 8);
    board.add(window(1, Small, QStringLiteral("ghostty"), QStringLiteral("shell")));
    board.add(window(2, Small, QStringLiteral("ghostty"), QStringLiteral("build")), 1);
    board.add(window(3, Small, QStringLiteral("kwrite"), QStringLiteral("a.txt")), 2);
    const auto before = slotsByWindow(board);
    Layout again(BenQ, 8);
    again.restore(board.save());
    // A terminal with a new title takes a terminal's place; KWrite with a new
    // title takes KWrite's; an app the Board never held arrives as new.
    again.add(window(20, Small, QStringLiteral("ghostty"), QStringLiteral("build")));
    again.add(window(30, Small, QStringLiteral("kwrite"), QStringLiteral("b.txt")));
    require(same(slotsByWindow(again)[20], before[2]), "Two places waiting for one app: the title did not decide");
    require(same(slotsByWindow(again)[30], before[3]), "A window did not reclaim its app's place by app alone");
    again.add(window(40, Small, QString(), QString()));
    require(again.waitingPlaces().size() == 1, "A window with no app reclaimed a place");
    // A title change is what a later save keeps.
    again.update(30, QStringLiteral("c.txt"), QSizeF(320, 240));
    const QJsonObject saved = again.save();
    Layout later(BenQ, 8);
    later.restore(saved);
    const auto left = slotsByWindow(again)[30];
    later.add(window(50, Small, QStringLiteral("kwrite"), QStringLiteral("c.txt")));
    require(same(slotsByWindow(later)[50], left), "The saved mark was not the latest title's");
    // No title is in what is saved, and one saved before is cleared.
    const QByteArray text = QJsonDocument(saved).toJson();
    for (const char *title : {"a.txt", "b.txt", "c.txt", "build", "shell", "\"title\""})
        require(!text.contains(title), "A title was saved");
    const QJsonObject place{{QStringLiteral("app"), QStringLiteral("kwrite")}, {QStringLiteral("title"), QStringLiteral("a.txt")}};
    const QJsonObject old{{QStringLiteral("root"), QJsonObject{{QStringLiteral("children"), QJsonArray{place, place}}}},
                          {QStringLiteral("stacks"), QJsonArray{QJsonArray{place, place}}}, {QStringLiteral("version"), 1}};
    const QJsonObject cleared = withoutTitles(old).toObject();
    const QByteArray after = QJsonDocument(cleared).toJson();
    require(!after.contains("a.txt") && !after.contains("title") && after.contains("kwrite") && cleared.value(QStringLiteral("version")) == 1,
            "A title saved before was not cleared, or more than titles was");
    require(TitleMark::saved(cleared.value(QStringLiteral("stacks")).toArray().first().toArray().first().toObject()) == TitleMark(QStringLiteral("a.txt")),
            "A title saved before is not known by its mark");
}

void restoreReadsOddSavesSafely()
{
    Layout board(BenQ, 8);
    board.restore(QJsonObject{{QStringLiteral("root"), 5}});
    require(board.isEmpty(), "A root that is not a node made a place");
    const QJsonObject single{{QStringLiteral("root"),
                              QJsonObject{{QStringLiteral("axis"), QStringLiteral("down")},
                                          {QStringLiteral("children"), QJsonArray{QJsonObject{{QStringLiteral("app"), QStringLiteral("a")}}}},
                                          {QStringLiteral("weights"), QJsonArray{1.0}}}}};
    board.restore(single);
    require(board.waitingPlaces().size() == 1 && board.node(board.root())->isPlace, "A saved nest of one did not fold");
    const QJsonObject unweighted{{QStringLiteral("root"),
                                  QJsonObject{{QStringLiteral("children"), QJsonArray{QJsonObject{{QStringLiteral("app"), QStringLiteral("a")}},
                                                                                     QJsonObject{{QStringLiteral("app"), QStringLiteral("b")}}}}}}};
    board.restore(unweighted);
    const Node *root = board.node(board.root());
    require(root->weights.size() == 2 && near(root->weights[0] + root->weights[1], 1.0), "A nest saved without shares did not share evenly");
}

void nodeAtFindsTheDeepestNode()
{
    Layout board(BenQ, 8);
    board.add(window(1));
    board.add(window(2), 1);
    const auto at = slotsByWindow(board);
    require(board.nodeAt(at[2].center()) == board.placeOf(2), "The place under a point was not found");
    require(board.nodeAt(QPointF(-10, -10)) == NoNode, "A point off the Board found a node");
}

// 1 on the left half; 2 above 3 on the right half.
Layout threeWindows()
{
    Layout board(BenQ, 8);
    board.add(window(1));
    board.add(window(2), 1);
    board.add(window(3), 2);
    return board;
}

void movingAWindowBesideAnotherSetsItThere()
{
    Layout board = threeWindows();
    const QRectF one = board.rectOf(board.placeOf(1));
    require(board.moveBeside(3, 1, Side::Left), "A window was not set beside another");
    const QRectF moved = board.rectOf(board.placeOf(3));
    const QRectF now = board.rectOf(board.placeOf(1));
    require(near(moved.right(), now.left()) && near(moved.left(), one.left()), "The moved window is not on the left of the other");
    require(near(moved.height(), BenQ.height()) && near(moved.width() + now.width(), one.width()),
            "The moved window did not take half of the other's place");
    require(same(board.rectOf(board.placeOf(2)), QRectF(one.right(), 0, BenQ.width() - one.width(), BenQ.height())),
            "The window left behind did not take back the moved window's space");
}

void setBesideAHalfItTakesAHalfOfItsOwn()
{
    Layout board(BenQ, 8);
    board.setUseful(Layout::UsefulSize);
    for (int id = 1; id <= 4; ++id) board.add(window(id), id - 1);
    const double half = board.rectOf(board.placeOf(2)).width();
    require(board.moveBeside(4, 2, Side::Left), "A window was not set beside a half");
    require(board.windows() == QList<WindowId>{1, 4, 2, 3}, "The window is not on the chosen side");
    for (const Slot &slot : board.placed())
        require(near(board.rectOf(slot.place).width(), half), "Setting a window beside a half narrowed one");
    require(board.moveBeside(1, 3, Side::Right) && board.windows() == QList<WindowId>{4, 2, 3, 1},
            "The window is not after the last");
    // Above or below still shares the place, and beside one of those opens a column.
    require(board.moveBeside(1, 3, Side::Below), "A window was not set below a half");
    require(near(board.rectOf(board.placeOf(1)).width(), half), "A quarter is not as wide as its half");
    require(board.moveBeside(4, 1, Side::Left), "A window was not set beside a quarter");
    require(near(board.rectOf(board.placeOf(4)).height(), BenQ.height()) && near(board.rectOf(board.placeOf(4)).width(), half),
            "Beside a quarter, the window did not take a half of its own");
}

void settingAWindowAtTheBoardsEdgeSpansIt()
{
    Layout board = threeWindows();
    require(board.move(1, board.root(), Side::Below), "A window was not set along the Board's edge");
    const QRectF moved = board.rectOf(board.placeOf(1));
    require(near(moved.width(), BenQ.width()) && near(moved.bottom(), BenQ.bottom()) && near(moved.height(), BenQ.height() / 2),
            "A window set at the Board's lower edge does not span it");
    require(board.windows().size() == 3, "Moving a window lost one");
}

void aWindowCannotMoveBesideItself()
{
    Layout board = threeWindows();
    const QJsonObject before = board.save();
    require(!board.moveBeside(2, 2, Side::Left), "A window moved beside itself");
    require(!board.moveBeside(9, 2, Side::Left), "A window not on the Board moved");
    require(board.save() == before, "A refused move changed the Board");
    Layout one(BenQ, 8);
    one.add(window(1));
    require(!one.move(1, one.root(), Side::Left), "A lone window moved beside itself");
}

void swappingTradesPlacesAndKeepsEverySize()
{
    Layout board = threeWindows();
    const auto before = board.rects();
    const NodeId p1 = board.placeOf(1);
    const NodeId p3 = board.placeOf(3);
    require(board.swap(1, 3), "Two windows did not swap");
    require(board.placeOf(1) == p3 && board.placeOf(3) == p1, "The windows did not trade places");
    require(board.rects() == before, "Swapping changed a size");
}

void neighboursFollowTheEdges()
{
    const Layout board = threeWindows();
    require(board.neighbour(1, Side::Right) == 2, "The upper window sharing an edge was not chosen on a tie");
    require(board.neighbour(3, Side::Above) == 2, "The window above was not found");
    require(board.neighbour(3, Side::Left) == 1, "The window to the left was not found");
    require(board.neighbour(1, Side::Left) == NoWindow, "The Board's edge found a neighbour");
    require(board.neighbour(2, Side::Above) == NoWindow, "The Board's top found a neighbour");
}

void draggingADividerMovesOnlyItsTwoNeighbours()
{
    Layout board = threeWindows();
    const QRectF one = board.rectOf(board.placeOf(1));
    const QRectF two = board.rectOf(board.placeOf(2));
    const auto line = board.dividerAt(QPointF(two.center().x(), two.bottom() + 2), 6);
    require(line && line->axis == Axis::Down, "The line between the two right windows was not found");
    require(near(board.drag(*line, 400), 400), "The line did not go where it was dragged");
    require(near(board.rectOf(board.placeOf(2)).bottom(), 400) && near(board.rectOf(board.placeOf(3)).top(), 400),
            "The two windows either side did not follow the line");
    require(same(board.rectOf(board.placeOf(1)), one), "A window off the line moved");
    const auto again = board.dividerAt(QPointF(two.center().x(), 401), 6);
    require(again && near(board.drag(*again, -500), Layout::MinimumShare), "A dragged line squeezed a window away");
    const auto across = board.dividerAt(QPointF(one.right(), 700), 6);
    require(across && across->axis == Axis::Across && across->nest == board.root(), "The tall line was not found");
}

void aRearrangedBoardComesBackAsItWas()
{
    Layout board = threeWindows();
    board.moveBeside(1, 3, Side::Below);
    const auto line = board.dividers().first();
    board.drag(line, line.at - 200);
    const auto before = slotsByWindow(board);
    Layout later(BenQ, 8);
    later.restore(board.save());
    for (WindowId id : {3, 1, 2}) later.add(window(id));
    const auto after = slotsByWindow(later);
    for (WindowId id : {1, 2, 3}) require(same(before[id], after[id]), "A rearranged Board did not come back as it was");
}
// Two halves of a Board whose places are kept useful.
Layout halves(QSizeF one = Small, QSizeF two = Small, QSizeF three = Small)
{
    Layout board(BenQ, 10);
    board.setUseful(Layout::UsefulSize);
    board.add(window(1, one));
    board.add(window(2, two), 1);
    board.add(window(3, three), 2);
    return board;
}

bool roomy(const Layout &board)
{
    for (const Slot &slot : board.placed())
        if (slot.rect.width() + 1.0 < slot.minimum.width() || slot.rect.height() + 1.0 < slot.minimum.height()) return false;
    return true;
}

void aColumnSharesItsHeightByNeed()
{
    // 600 high in half of a column's half was squeezed to a third.
    Layout board = halves(Small, Small, QSizeF(800, 600));
    require(board.moveBeside(2, 1, Side::Below), "A second row was refused");
    require(board.moveBeside(3, 2, Side::Below), "A third row that fits was refused");
    require(roomy(board), "A column did not share its height so that every app has what it needs");
    const auto at = slotsByWindow(board);
    require(near(at[1].left(), at[3].left()) && at[3].height() >= 600.0, "The tall app did not get its height");
}

void aRowThatCannotFitIsRefused()
{
    Layout board = halves(QSizeF(300, 700), QSizeF(300, 700), Small);
    const QJsonObject before = board.save();
    const Arrival two{2, QSizeF(300, 700), QString(), QString()};
    require(!board.offers(two, board.placeOf(1), Side::Below), "A place without room was offered");
    require(!board.moveBeside(2, 1, Side::Below), "Two apps too tall for one column were put in it");
    require(board.save() == before, "A refused drop changed the Board");
    require(board.offers(window(9), board.placeOf(1), Side::Below), "A place with room was not offered to a newcomer");
    // Known when it came as smaller than it is now.
    Layout grown = halves(QSizeF(300, 700), QSizeF(300, 200), Small);
    require(grown.offers({2, QSizeF(300, 200), QString(), QString()}, grown.placeOf(1), Side::Below), "A place with room was not offered");
    require(!grown.offers(two, grown.placeOf(1), Side::Below), "A place too small for what the app needs now was offered");
}

void aNarrowColumnIsWidenedForItsApp()
{
    Layout board = halves(Small, Small, QSizeF(1300, 300));
    const double half = board.rectOf(board.placeOf(1)).width();
    require(board.moveBeside(3, 1, Side::Below), "A wide app was refused below a half");
    require(roomy(board), "The column was not widened for the wide app");
    require(board.rectOf(board.placeOf(2)).width() >= std::min(half, 720.0), "Its neighbour gave more than it had to spare");
    Layout traded = halves(Small, Small, QSizeF(1300, 300));
    require(traded.swap(1, 3) && roomy(traded), "Two windows traded places and one was squeezed");
}

void aColumnThatStoodAloneGivesUpHalf()
{
    // Two windows, one above the other, have the whole width; a third opens.
    Layout board(BenQ, 10);
    board.setUseful(Layout::UsefulSize);
    board.add(window(1));
    board.add(window(2), 1);
    require(board.moveBeside(2, 1, Side::Below) && near(board.rectOf(board.placeOf(1)).width(), BenQ.width()),
            "A column alone did not have the whole width");
    board.add(window(3), 1);
    require(near(board.bounds().width(), BenQ.width()), "The third window made a Board wider than its display");
    for (const WindowId id : {1, 2, 3})
        require(near(board.rectOf(board.placeOf(id)).width(), BenQ.width() / 2), "They did not stand in halves");
    require(near(board.rectOf(board.placeOf(1)).height(), BenQ.height() / 2), "The column's rows moved");
}

void aLineStopsAtWhatTheAppsNeed()
{
    Layout board = halves(QSizeF(700, 300), QSizeF(900, 300));
    const auto line = board.dividers().first();
    require(near(board.drag(line, 0), BenQ.left() + 710), "A line squeezed the app on its left");
    require(roomy(board), "A dragged line left an app less than it needs");
}

void linesHoldBothWaysWhereTheyMeet()
{
    Layout board = halves();
    board.moveBeside(3, 2, Side::Below);
    const QRectF two = board.rectOf(board.placeOf(2));
    const auto meet = board.dividersAt(QPointF(two.left() + 3, two.bottom() - 3), 11);
    require(meet.size() == 2 && meet[0].axis != meet[1].axis, "Where a column and a row meet, both lines were not held");
    require(board.dividersAt(QPointF(two.left() + 3, two.top() + 100), 11).size() == 1, "Away from the meeting, more than one line was held");
    require(board.dividersAt(two.center(), 11).isEmpty(), "A line was held inside a window");
}
}

int main()
{
    firstWindowFillsTheBoard();
    arrivalSplitsTheWindowInUseAlongItsLongerSide();
    withNothingInUseTheLastPlaceInViewIsSplit();
    arrivalMovesNothingOutsideTheSplitPlace();
    arrivalNeverRemovesAWindow();
    closingGivesSpaceToNeighboursAndFolds();
    minimumsNeverMoveNeighbours();
    focusMovesNothing();
    movingBetweenBoardsArrivesAsNew();
    savedBoardIsReclaimedByAppAndTitle();
    openingAndClosingLeavesTheBoardAsItWas();
    reclaimMatchesTitleThenApp();
    restoreReadsOddSavesSafely();
    waitingPlacesTakeNoRoom();
    nodeAtFindsTheDeepestNode();
    movingAWindowBesideAnotherSetsItThere();
    setBesideAHalfItTakesAHalfOfItsOwn();
    settingAWindowAtTheBoardsEdgeSpansIt();
    aWindowCannotMoveBesideItself();
    swappingTradesPlacesAndKeepsEverySize();
    neighboursFollowTheEdges();
    draggingADividerMovesOnlyItsTwoNeighbours();
    aRearrangedBoardComesBackAsItWas();
    aColumnSharesItsHeightByNeed();
    aRowThatCannotFitIsRefused();
    aNarrowColumnIsWidenedForItsApp();
    aColumnThatStoodAloneGivesUpHalf();
    aLineStopsAtWhatTheAppsNeed();
    linesHoldBothWaysWhereTheyMeet();
    std::cout << "Board layout checks passed\n";
    // Two of one app and one title: each window still here has its own place,
    // whichever comes first, and a place whose window is gone takes any other.
    {
        Layout board(QRectF(0, 0, 2000, 1000));
        const auto one = [](int id, const char *self) { return Arrival{WindowId(id), QSizeF(300, 200), QStringLiteral("app"), QStringLiteral("same"), QString::fromLatin1(self)}; };
        (void)board.add(one(1, "a"));
        (void)board.add(one(2, "b"), 1);
        (void)board.add(one(3, "c"), 2);
        const auto was = [&](int id) { return board.rectOf(board.placeOf(WindowId(id))); };
        Layout later(QRectF(0, 0, 2000, 1000));
        later.restore(board.save());
        later.waitOnlyFor([](const QString &self) { return self != QStringLiteral("b"); });
        (void)later.add(one(13, "c"));
        (void)later.add(one(12, "new"));
        (void)later.add(one(11, "a"));
        for (int id : {1, 2, 3}) require(later.rectOf(later.placeOf(WindowId(id + 10))) == was(id), "each has its own place");
    }
    return 0;
}
