/* SPDX-License-Identifier: GPL-2.0-or-later */
// CARD-LIFECYCLE.md §4 and §5: a Single pair stands in Spread as one entry.

#include "SpreadModel.h"
#include "SpreadPairs.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>

namespace
{
void require(bool condition, const char *message)
{
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(double a, double b)
{
    return std::abs(a - b) < 1e-6;
}
}

int main()
{
    using namespace Kadunce;
    {
        // Four cards, the last two a pair: three entries, the pair one step.
        SpreadModel row(4);
        row.selectIndex(3);
        require(row.join(3, 4), "Two cards side by side did not join");
        require(row.count() == 3 && row.invariantHolds(), "A joined pair is not one entry");
        require(row.joinedForId(3) && row.joinedForId(4) && !row.joinedForId(2), "The pair is not marked joined");
        require(row.entryFacesForId(4) == std::vector<int>({3, 4}) && row.stackSizeForId(4) == 1, "The pair lost its left-to-right order");
        require(row.selectedId() == 4 && row.entryIndexForId(3) == 2, "Joining lost the card in use");
        row.page(-1);
        require(row.selectedId() == 2, "Paging from the pair took more than one step");
        row.page(1);
        require(row.entryIndexForId(row.selectedId()) == 2, "Paging back did not land on the pair");
        // A pair is not a Stack: nothing joins it and it joins nothing.
        row.page(-1);
        require(!row.stackSelectedWith(3) && !row.mergeSelectedInto(3), "A card stacked onto a pair");
        require(!row.join(1, 3), "A third card joined a pair");
        // Unjoined, both stand as cards again, in order.
        require(row.unjoin(3) && row.count() == 4 && !row.joinedForId(3) && !row.joinedForId(4),
                "Unjoining did not stand both as cards");
        require(row.entryIndexForId(3) == 2 && row.entryIndexForId(4) == 3, "Unjoining changed their order");
        // Cards apart never join.
        require(!row.join(1, 3), "Cards that do not stand side by side joined");
        // Closing one card of a pair leaves a lone card.
        require(row.join(3, 4) && row.removeCard(4) && !row.joinedForId(3) && row.invariantHolds(),
                "A pair with one card left still reads as a pair");
    }
    {
        // A Stack is a half: 2 in front of 1, beside 3, then a lone 4.
        const auto paired = [] {
            SpreadModel row(4);
            row.selectIndex(1);
            require(row.stackSelectedWith(1) && row.join(2, 3), "A Stack and a card did not join");
            return row;
        };
        SpreadModel row = paired();
        require(row.count() == 2 && row.invariantHolds() && row.entrySizeForId(3) == 3, "They are not one entry");
        require(row.selectedId() == 2 && row.entryFacesForId(1) == std::vector<int>({2, 3}), "A half lost its face");
        require(row.stackSizeForId(1) == 2 && row.stackMembersForId(2) == std::vector<int>({1, 2})
                    && row.stackSizeForId(3) == 1 && row.stackMembersForId(3) == std::vector<int>({3}),
                "A half's Stack is not its own");
        require(row.stackPaintOrderForId(1) == std::vector<int>({1, 2}), "A half's Stack is painted out of order");
        require(!row.selectedIsStandalone() && !row.detachSelectedMember(), "A card left a pair still joined");
        // The other half in use, and back: each keeps its face.
        require(row.bringForward(3) && row.leadsEntry(3) && row.entryFacesForId(3) == std::vector<int>({2, 3}),
                "Using the other half turned this one's Stack");
        require(row.bringForward(1) && row.entryFacesForId(3) == std::vector<int>({1, 3}), "A tapped edge did not come forward");
        // Every card is reached by stepping.
        std::vector<int> seen;
        for (int step = 0; step < 3; ++step, row.pageStack(1)) seen.push_back(row.selectedId());
        std::sort(seen.begin(), seen.end());
        require(seen == std::vector<int>({1, 2, 3}) && row.invariantHolds(), "Stepping missed a card of the pair");
        // Parted, each half stands as it stood, the one in use still in use.
        row = paired();
        row.bringForward(3);
        require(row.unjoin(1) && row.count() == 3 && row.selectedId() == 3 && row.stackSizeForId(1) == 2
                    && row.stackActivePositionForId(1) == 1 && row.stackSizeForId(3) == 1, "Parting lost a half");
        require(row.join(1, 3) && row.selectedId() == 3 && row.entryFacesForId(1) == std::vector<int>({2, 3}),
                "The pair did not close again");
        // A Stack's front card leaves: the next keeps the half and the pair.
        row = paired();
        require(row.releaseMember(2) && row.joinedForId(1) && row.entryFacesForId(1) == std::vector<int>({1, 3})
                    && !row.joinedForId(2) && row.entryIndexForId(2) == 1, "A card pulled out ended the pair");
        row = paired();
        require(row.removeCard(2) && row.joinedForId(1) && row.entryFacesForId(1) == std::vector<int>({1, 2})
                    && row.selectedId() == 1 && row.invariantHolds(), "A card closed ended the pair");
        // The lone half closes: its Stack stands alone, whole.
        row = paired();
        row.bringForward(3);
        require(row.removeCard(3) && !row.joinedForId(1) && row.stackSizeForId(1) == 2 && row.selectedId() == 2
                    && row.invariantHolds(), "The half left is not the Stack it was");
        // Two Stacks side by side, 2 before 1 and 4 before 3.
        SpreadModel both(4);
        both.selectIndex(3);
        require(both.stackSelectedWith(3), "4 did not stack onto 3");
        both.selectIndex(1);
        require(both.stackSelectedWith(1) && both.join(1, 3) && both.count() == 1
                    && both.entryFacesForId(1) == std::vector<int>({2, 4}) && both.stackSizeForId(4) == 2,
                "Two Stacks did not join");
        require(both.removeCard(4) && both.entryFacesForId(1) == std::vector<int>({2, 3})
                    && both.removeCard(1) && both.entryFacesForId(1) == std::vector<int>({1, 2})
                    && both.invariantHolds(), "Closing cards mixed the halves");
    }
    {
        // Sub-rects: 2/3 and 1/3, with the seam kept on the inner edges only.
        const QRectF place(100, 50, 600, 400);
        const QRectF left = pairPaneRect(place, BentoRect{0.0, 0.0, 2.0 / 3.0, 1.0}, 3.0);
        const QRectF right = pairPaneRect(place, BentoRect{2.0 / 3.0, 0.0, 1.0 / 3.0, 1.0}, 3.0);
        require(near(left.left(), 100) && near(left.right(), 497) && near(left.height(), 400), "The large pane's share is wrong");
        require(near(right.left(), 503) && near(right.right(), 700), "The small pane's share is wrong");
        const QRectF half = pairPaneRect(place, BentoRect{0.0, 0.0, 0.5, 1.0}, 0.0);
        require(near(half.width(), 300), "Halves are not halves");
        // Hit test: each pane answers for itself, the seam for neither.
        require(pairPaneAt(QPointF(200, 200), {left, right}) == 0, "A point on the large pane missed it");
        require(pairPaneAt(QPointF(600, 200), {left, right}) == 1, "A point on the small pane missed it");
        require(pairPaneAt(QPointF(500, 200), {left, right}) == -1, "The seam answered for a pane");
        require(pairPaneAt(QPointF(800, 200), {left, right}) == -1, "A point off the entry hit a pane");
    }
    {
        // Thirds: left and right pair, the middle stacks, off the card is nothing.
        const QRectF card(0, 0, 300, 200);
        require(pairThirdAt(50, card) == PairThird::Left, "The left third did not pair left");
        require(pairThirdAt(150, card) == PairThird::Middle, "The middle third did not stack");
        require(pairThirdAt(250, card) == PairThird::Right, "The right third did not pair right");
        require(pairThirdAt(-1, card) == PairThird::Off && pairThirdAt(301, card) == PairThird::Off,
                "A point off the card named a third");
        require(near(pairThirdRect(card, PairThird::Right).left(), 203)
                    && near(pairThirdRect(card, PairThird::Right).right(), 300),
                "The outline does not stand over the right third, clear of the seam");
        require(near(pairThirdRect(card, PairThird::Left).right(), 97), "The left outline crosses the seam");
        require(pairThirdRect(card, PairThird::Middle).isEmpty(), "The middle third drew a pair outline");
        // Room for it: cut at its side, moved off it at the left, one scale.
        const CardInRoom right = cardInRoom(card, card, 1.0);
        require(near(right.shift, 0) && near(right.right, 197), "A card did not give room at its right");
        const CardInRoom left = cardInRoom(card, card, -1.0);
        require(near(left.shift, 103) && near(left.left, 103) && near(left.right, 300), "A card did not give room at its left");
        require(near(cardInRoom(card, card, 0.5).right, 248.5), "Half the room is not half given");
        const CardInRoom still = cardInRoom(card, card, 0.0);
        require(near(still.shift, 0) && near(still.right, 300), "A card gave room to nothing");
        // A window narrower than its place gives only what stands in the way.
        const QRectF narrow(75, 0, 150, 200);
        require(near(cardInRoom(card, narrow, -1.0).shift, 28) && near(cardInRoom(card, narrow, 1.0).right, 197),
                "A narrow card moved further than the room it gives");
    }
    {
        // A Stack in a half: the face as tall as the half, an edge to each
        // card behind it, all inside the half.
        const QRectF pane(100, 50, 400, 600);
        require(pairStackRect(pane, 0, 1) == pane, "A lone card stepped back");
        const QRectF face = pairStackRect(pane, 0, 3);
        const QRectF last = pairStackRect(pane, 2, 3);
        require(near(face.left(), 100) && near(face.height(), 600) && near(face.width(), 368), "The face is not in place");
        require(near(last.right(), pane.right()) && near(last.top(), 60) && near(last.bottom(), 640),
                "The last card does not end with its half");
        require(pairStackRect(pane, 7, 9) == pairStackRect(pane, 3, 4), "A deep Stack took more than four cards' room");
        require(near(pairStackRect(QRectF(0, 0, 100, 100), 1, 2).left(), 5), "A small half gave a full step");
    }
    std::cout << "A Single pair stands in Spread as one entry\n";
    return EXIT_SUCCESS;
}
