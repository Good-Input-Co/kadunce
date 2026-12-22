/* SPDX-License-Identifier: GPL-2.0-or-later */
// CARD-LIFECYCLE.md §4 and §5: a Single pair stands in Spread as one entry.

#include "SpreadModel.h"
#include "SpreadPairs.h"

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
        require(row.stackMembersForId(4) == std::vector<int>({3, 4}), "The pair lost its left-to-right order");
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
    std::cout << "A Single pair stands in Spread as one entry\n";
    return EXIT_SUCCESS;
}
