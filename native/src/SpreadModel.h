/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <array>
#include <vector>

namespace Kadunce
{

class SpreadModel
{
public:
    explicit SpreadModel(int cardCount = 20);

    [[nodiscard]] int count() const;
    [[nodiscard]] int cardCount() const;
    [[nodiscard]] int selectedIndex() const;
    [[nodiscard]] int selectedId() const;
    [[nodiscard]] int pairNeighborSide() const { return m_pairNeighborSide; }
    void setPairNeighborSide(int side) { m_pairNeighborSide = side < 0 ? -1 : 1; }
    [[nodiscard]] int idAtOffset(int offset) const;
    [[nodiscard]] std::array<int, 3> visibleNeighborhood() const;
    [[nodiscard]] std::array<int, 3> detachedNeighborhood(int pageOffset) const;
    // Whether two cards belong to one entry of the row.
    [[nodiscard]] bool sameStack(int firstId, int secondId) const;
    // A card's own Stack: its entry, or in a Single pair the half it is in.
    [[nodiscard]] int stackSizeForId(int cardId) const;
    [[nodiscard]] int stackPositionForId(int cardId) const;
    [[nodiscard]] int stackActivePositionForId(int cardId) const;
    [[nodiscard]] std::vector<int> stackMembersForId(int cardId) const;
    [[nodiscard]] std::vector<int> stackPaintOrderForId(int cardId) const;
    [[nodiscard]] bool selectedIsStandalone() const;
    // The entry a card belongs to, counted along the row, or -1.
    [[nodiscard]] int entryIndexForId(int cardId) const { return stackIndexForId(cardId); }
    [[nodiscard]] int entrySizeForId(int cardId) const;
    // The entry's face, or a pair's two, the left half's first.
    [[nodiscard]] std::vector<int> entryFacesForId(int cardId) const;
    // Whether the card is the one its entry is named for and opens with.
    [[nodiscard]] bool leadsEntry(int cardId) const;
    // The card becomes its entry's face; the selected entry stays.
    bool bringForward(int cardId);
    [[nodiscard]] bool invariantHolds() const;
    // A Single pair (CARD-LIFECYCLE.md §4, Spread): the two panes of a live
    // layout stand as one entry, drawn side by side as the display shows
    // them. Each half is a card or a Stack, ordered left half first, with a
    // face of its own; the entry's face is the pane last in use. Nothing
    // stacks onto a joined entry, and it stops being joined once a half is
    // empty.
    [[nodiscard]] bool joinedForId(int cardId) const;
    // Joins two entries that stand next to each other, the first on the
    // left. Selection stays on the card it was on.
    bool join(int leftId, int rightId);
    // The joined entry holding cardId parts into its halves, side by side.
    bool unjoin(int cardId);

    void page(int delta);
    // Through every card of the selected entry, a pair's halves in turn.
    void pageStack(int delta);
    void selectIndex(int index);
    int appendCard(bool preserveSelection = false);
    int appendCenteredCard();
    bool removeCard(int cardId);
    void moveSelected(int delta);
    enum class InsertionSelection { InsertedCard, DestinationCard };
    bool stackSelectedWith(int destinationId, int insertionIndex = -1,
        InsertionSelection selection = InsertionSelection::InsertedCard);
    // The selected entry, a Stack or a card, joins the Stack of
    // destinationId whole: its cards in front, front to back as they stood,
    // then every card of the destination; the carried face is the new face.
    bool mergeSelectedInto(int destinationId);
    // A member pulled down out of its Stack becomes an individual entry just
    // after it. The Stack keeps its place, its order and the selection; a
    // pulled face gives way to its nearest shoulder. Out of a pair's Stack it
    // leaves the pair whole.
    bool releaseMember(int cardId);
    bool detachSelectedMember();
    bool restoreDetachedMember();
    void commitDetachedMember();
    [[nodiscard]] bool hasDetachedMember() const;

private:
    struct CardStack {
        std::vector<int> cards;
        int activeIndex = 0;
        // A pair: `split` cards are the left half's, and `otherFace` is the
        // face of the half activeIndex is not in.
        bool joined = false;
        int split = 0;
        int otherFace = 0;
    };
    struct Half {
        int begin = 0;
        int end = 0;
        int face = 0;
    };

    struct DetachedMember {
        int cardId = 0;
        int sourceStackIndex = -1;
        int sourceMemberIndex = -1;
        int sourceActiveIndex = -1;
        bool sourceJoined = false;
        bool valid = false;
    };

    [[nodiscard]] int wrappedIndex(int index) const;
    [[nodiscard]] int stackIndexForId(int cardId) const;
    [[nodiscard]] static Half halfAt(const CardStack &stack, int index);
    [[nodiscard]] static int indexInEntry(const CardStack &stack, int cardId);
    static void turnTo(CardStack &stack, int index);
    static void takeFromPair(CardStack &stack, int index);

    std::vector<CardStack> m_stacks;
    DetachedMember m_detachedMember;
    int m_cardCount = 1;
    int m_selectedIndex = 0;
    int m_pairNeighborSide = 1;
};

} // namespace Kadunce
