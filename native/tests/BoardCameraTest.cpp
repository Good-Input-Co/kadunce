/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "BoardCamera.h"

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

const QRectF BenQ(0, 0, 2174, 1367);

// Ferrite on the left half. On the right, a terminal under a row of an
// Output window and a tight nest of KWrite beside a second terminal, whose
// minimums do not fit their places.
Layout mockBoard()
{
    Layout board(BenQ, 8);
    board.add(Arrival{1, QSizeF(400, 400), QStringLiteral("ferrite"), {}});
    board.add(Arrival{2, QSizeF(500, 400), QStringLiteral("output"), {}}, 1);
    board.add(Arrival{3, QSizeF(300, 200), QStringLiteral("ghostty"), {}}, 2);
    board.add(Arrival{4, QSizeF(400, 300), QStringLiteral("output"), {}}, 2);
    board.add(Arrival{5, QSizeF(560, 420), QStringLiteral("kwrite"), {}}, 4);
    board.add(Arrival{6, QSizeF(560, 420), QStringLiteral("ghostty"), {}}, 5);
    return board;
}

QHash<WindowId, Shown> byWindow(const QList<Shown> &shown)
{
    QHash<WindowId, Shown> out;
    for (const Shown &s : shown) out.insert(s.window, s);
    return out;
}

void wholeBoardShowsRoomyWindowsLiveAndCrampedOnesAsPictures()
{
    const Layout board = mockBoard();
    Camera camera;
    const auto shown = byWindow(camera.shown(board));
    require(shown.size() == 6, "Not every window on the Board was shown");
    for (WindowId id : {WindowId(1), WindowId(2), WindowId(3), WindowId(4)}) {
        require(shown[id].tier == Tier::Live, "A window with room was not live");
    }
    require(shown[5].tier == Tier::Picture && shown[6].tier == Tier::Picture, "Cramped windows were not shown as pictures");
    require(shown[5].size.width() + 0.01 >= 560 && shown[5].size.height() + 0.01 >= 420,
            "A picture's window was sized below its minimum");
    require(near(shown[5].size.width() / shown[5].size.height(), shown[5].screen.width() / shown[5].screen.height()),
            "A picture's window did not keep its place's shape");
}

void lookingCloserBringsCrampedWindowsAlive()
{
    const Layout board = mockBoard();
    Camera camera;
    const NodeId tight = board.node(board.placeOf(5))->parent;
    camera.frame(tight);
    const auto shown = byWindow(camera.shown(board));
    require(shown[5].tier == Tier::Live && shown[6].tier == Tier::Live, "Framing the tight nest did not bring its windows alive");
    require(shown[1].tier == Tier::Parked, "A window outside the view was not parked");
    require(near(camera.scale(board) * board.rectOf(tight).width(), BenQ.width())
                || near(camera.scale(board) * board.rectOf(tight).height(), BenQ.height()),
            "The framed nest did not fill the display");
}

void oneWindowAloneFillsTheDisplayAndBackReturnsExactly()
{
    const Layout board = mockBoard();
    Camera camera;
    const auto whole = camera.shown(board);
    camera.frameAlone(1);
    const auto alone = byWindow(camera.shown(board));
    require(alone[1].tier == Tier::Live && near(alone[1].screen.width(), BenQ.width() - 8), "The window framed alone did not fill the display");
    for (WindowId id = 2; id <= 6; ++id) require(alone[id].tier == Tier::Parked, "Another window stayed in view of a window alone");
    require(camera.back(board), "Back had nowhere to go");
    const auto again = camera.shown(board);
    require(again.size() == whole.size(), "Back did not return to the same view");
    for (qsizetype i = 0; i < whole.size(); ++i) {
        require(whole[i].tier == again[i].tier && whole[i].screen == again[i].screen, "Back did not return to exactly the view before");
    }
    require(camera.forward(board) && camera.view().alone == 1, "Forward did not return to the window alone");
}

void zoomStepsOneNestAtATime()
{
    const Layout board = mockBoard();
    Camera camera;
    // Toward window 6 from the whole Board: first the right-hand column.
    const QRectF six = camera.toScreen(board, board.rectOf(board.placeOf(6)));
    require(camera.zoomIn(board, six.center()), "Zooming in did nothing");
    const NodeId first = camera.view().framed;
    require(board.node(first)->parent == board.root(), "Zooming in skipped a level");
    while (camera.zoomIn(board, camera.toScreen(board, board.rectOf(board.placeOf(6))).center())) {}
    require(camera.view().framed == board.placeOf(6), "Zooming in did not end at the window");
    // Each step out lands on the nest holding the view before, and the
    // root's nest is the whole Board, reached once.
    for (;;) {
        const NodeId before = camera.view().framed;
        if (!camera.zoomOut(board)) break;
        const NodeId parent = board.node(before)->parent;
        require(camera.view().framed == (parent == board.root() ? NoNode : parent), "Zooming out skipped or repeated a level");
    }
    require(camera.view().framed == NoNode, "Zooming out did not end at the whole Board");
}

void tooSmallOnScreenShowsAnIcon()
{
    const Layout board = mockBoard();
    Camera camera;
    const auto shown = byWindow(camera.shown(board, QSizeF(600, 600)));
    require(shown[5].tier == Tier::Icon, "A window too small to read was not an icon");
}

void aViewWhoseNodeLeftShowsWhatStandsInItsPlace()
{
    Layout board = mockBoard();
    Camera camera;
    const NodeId tight = board.node(board.placeOf(5))->parent;
    camera.frame(tight);
    // The tight nest folds when one of its two windows leaves: the camera
    // frames the window left standing in its place.
    board.remove(6);
    require(camera.visible(board).contains(board.rectOf(board.placeOf(5))), "The view lost the window left in a folded nest");
    require(!camera.visible(board).contains(board.rectOf(board.placeOf(1))), "A folded nest's view fell back to the whole Board");
    // Back passes over views that now show the same.
    camera.frame(board.placeOf(5));
    camera.frameAll();
    board.remove(5);
    require(camera.back(board), "Back had nowhere to go");
    require(camera.visible(board) != BenQ, "Back stopped on a view that shows the whole Board again");
}

void aWindowAloneOrTooSmallStaysUsable()
{
    // Framed alone on a display smaller than its minimum, a window is a picture.
    Layout small(QRectF(0, 0, 1280, 800), 8);
    small.add(Arrival{1, QSizeF(1400, 900), QStringLiteral("game"), {}});
    Camera camera;
    camera.frameAlone(1);
    const Shown alone = camera.shown(small).first();
    require(alone.tier == Tier::Picture && alone.size.width() >= 1400 && alone.size.height() >= 900,
            "A window alone was sized below its minimum");
    // A window that reports no minimum still becomes an icon when tiny on screen.
    Layout board(BenQ, 8);
    board.add(Arrival{1, QSizeF(), QStringLiteral("a"), {}});
    for (WindowId id = 2; id <= 12; ++id) board.add(Arrival{id, QSizeF(), QStringLiteral("a"), {}}, id - 1);
    bool icon = false;
    for (const Shown &s : Camera().shown(board)) {
        require(s.screen.width() >= 0 && s.screen.height() >= 0, "A thin place had a negative size");
        require(s.tier != Tier::Parked, "A window on screen was parked");
        icon = icon || s.tier == Tier::Icon;
    }
    require(icon, "A window with no minimum never became an icon");
}
}

int main()
{
    wholeBoardShowsRoomyWindowsLiveAndCrampedOnesAsPictures();
    lookingCloserBringsCrampedWindowsAlive();
    oneWindowAloneFillsTheDisplayAndBackReturnsExactly();
    zoomStepsOneNestAtATime();
    tooSmallOnScreenShowsAnIcon();
    aViewWhoseNodeLeftShowsWhatStandsInItsPlace();
    aWindowAloneOrTooSmallStaysUsable();
    std::cout << "Board camera checks passed\n";
    return 0;
}
