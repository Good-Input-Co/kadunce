/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// A card lifted in a Board's Spread, and the row it was lifted out of: the
// rest close up behind it, slide as it is carried to a side, and part where
// it would land. The Board itself changes only once the card is let go.
#include "DesktopStageInternal.h"

#include "BoardStage.h"
#include "PanePlaces.h"

namespace Kadunce
{
namespace
{
// Let go this near where it was picked up, a card goes back to its place.
constexpr double HomeReach = 28.0;
// Pulled well down, so far, and pushed back up, it does this share of its
// width around there; nobody finds the very spot again.
constexpr double PulledBeyond = 0.35;
constexpr double PulledHomeShare = 0.4;
// The outer part of a card where one run of books ends: a card let go there
// stands between the two, and one let go nearer the middle joins it.
constexpr double SeamShare = 0.15;

QRectF rowOf(const Board::Layout &layout)
{
    QRectF row;
    for (const Board::Slot &slot : layout.placed()) row |= slot.rect;
    return row;
}
}

DesktopStageController::BoardOnDisplay DesktopStageController::boardWithout(const BoardOnDisplay &board)
{
    BoardOnDisplay row = board;
    row.layout = board.hand->row;
    row.shelf.reset();
    row.hand.reset();
    return row;
}

DesktopStageController::BoardOnDisplay DesktopStageController::boardAsShown(const BoardOnDisplay &board)
{
    if (!board.hand || !board.spread) return board;
    BoardOnDisplay shown = boardWithout(board);
    if (board.hand->parted) {
        shown.layout = *board.hand->parted;
        shown.spread = shown.spread->shifted(board.hand->shift);
    }
    return shown;
}

bool DesktopStageController::boardTakeUp(const QString &key, KWin::EffectWindow *window, QPointF from)
{
    auto board = m_boards.find(key);
    const Board::WindowId id = m_boardIds.value(window, Board::NoWindow);
    if (board == m_boards.end() || !board->spread || !board->layout.books() || !board->layout.contains(id)) return false;
    BoardInHand hand;
    hand.id = id;
    hand.of = board->row().windows();
    hand.row = board->row();
    hand.row.remove(id);
    hand.from = from;
    hand.scale = board->spread->scale();
    hand.centre = board->spread->centre();
    // The two sides of the place it left meet where that was.
    const QRectF left = board->row().rectOf(board->row().placeOf(id));
    const QRectF row = rowOf(hand.row);
    double seam = row.left();
    for (const Board::Slot &slot : board->row().placed())
        if (slot.window != id && slot.rect.center().x() < left.left())
            seam = std::max(seam, hand.row.rectOf(hand.row.placeOf(slot.window)).right());
    // Out of a book that others stay in, the row stands as it did.
    const bool stays = std::any_of(hand.of.cbegin(), hand.of.cend(), [&](Board::WindowId other) {
        return other != id && std::abs(board->row().rectOf(board->row().placeOf(other)).left() - left.left()) < 1.0;
    });
    hand.home = stays ? 0.0 : left.center().x() - seam;
    board->spread->stand(row, hand.centre - hand.home);
    board->hand = hand;
    boardPlaceAll(key, true);
    return true;
}

bool DesktopStageController::boardHosts(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    return board != m_boards.cend() && board->hand && board->hand->guest;
}

bool DesktopStageController::boardHost(const QString &key)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end() || !board->spread || !board->layout.books() || board->windows.isEmpty()) return false;
    if (board->hand) return board->hand->guest;
    BoardInHand hand;
    hand.guest = true;
    hand.of = board->row().windows();
    hand.row = board->row();
    hand.scale = board->spread->scale();
    hand.centre = board->spread->centre();
    hand.slid = true;
    board->hand = hand;
    return true;
}

void DesktopStageController::boardSeeOff(const QString &key)
{
    if (!boardHosts(key)) return;
    auto board = m_boards.find(key);
    const bool parted = board->hand->parted.has_value();
    board->hand.reset();
    if (parted) boardPlaceAll(key, true);
}

void DesktopStageController::boardKeepHand(BoardOnDisplay &board)
{
    if (!board.hand) return;
    if (board.hand->guest) {
        if (!board.spread) board.hand.reset();
        else if (board.hand->of != board.row().windows()) {
            board.hand->of = board.row().windows();
            board.hand->row = board.row();
            board.hand->parted.reset();
            board.hand->shift = 0.0;
        }
        return;
    }
    if (!board.spread || !board.layout.contains(board.hand->id)) {
        // The row it had pulled out comes back to the size it was.
        if (board.spread) {
            board.spread->zoomTo(board.row(), board.hand->scale, board.layout.area().center());
            board.spread->follow(board.row());
        }
        board.hand.reset();
        return;
    }
    if (board.hand->of == board.row().windows()) return;
    board.hand->of = board.row().windows();
    board.hand->row = board.row();
    board.hand->row.remove(board.hand->id);
    board.hand->parted.reset();
    board.hand->shift = 0.0;
    // There is no going back to where it was among others.
    board.hand->slid = true;
    board.spread->stand(rowOf(board.hand->row), board.spread->centre());
}

bool DesktopStageController::boardPartFor(const QString &key, const BoardAim &aim)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end() || !board->hand) return false;
    BoardInHand &hand = *board->hand;
    if (!aim.after) {
        if (!hand.parted) return false;
        hand.parted.reset();
        hand.shift = 0.0;
    } else {
        if (hand.parted && hand.parted->rects() == aim.after->rects() && hand.shift == aim.shift
            && hand.parted->windows() == aim.after->windows()) return true;
        hand.parted = *aim.after;
        hand.shift = aim.shift;
    }
    boardPlaceAll(key, true);
    return boardParted(key);
}

bool DesktopStageController::boardParted(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    return board != m_boards.cend() && board->hand && board->hand->parted;
}

bool DesktopStageController::boardInHand(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    return board != m_boards.cend() && board->hand;
}

bool DesktopStageController::boardLean(const QString &key, double distance)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end() || !board->hand || !board->spread) return false;
    const double was = board->spread->centre();
    board->spread->stand(rowOf(board->hand->row), was + distance / board->spread->scale());
    if (std::abs(board->spread->centre() - was) < 0.01) return false;
    board->hand->slid = true;
    boardPlaceAll(key, false);
    return true;
}

double DesktopStageController::boardPull(const QString &key, double out, QPointF about)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end() || !board->hand || !board->spread) return 1.0;
    BoardInHand &hand = *board->hand;
    const Board::Layout &layout = board->row();
    // As far out as shows the whole row, card and all, and no further.
    const double far = std::min(hand.scale, std::max(Board::Spread::whole(layout), Board::Spread::Farthest));
    const double scale = hand.scale * std::pow(far / hand.scale, std::clamp(out, 0.0, 1.0));
    hand.down = out;
    hand.pulled = hand.pulled || out > PulledBeyond;
    if (std::abs(scale - board->spread->scale()) > 1e-6) {
        board->spread->zoomTo(layout, scale, about);
        board->spread->stand(rowOf(hand.row), board->spread->centre());
        boardPlaceAll(key, false);
    }
    return board->spread->scale() / hand.scale;
}

void DesktopStageController::boardLetGo(const QString &key, bool lands, QPointF at)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end() || !board->hand) return;
    const BoardInHand hand = *std::exchange(board->hand, std::nullopt);
    if (!board->spread) return;
    if (!lands) {
        *board->spread = board->spread->shifted(hand.centre - board->spread->centre());
        board->spread->zoomTo(board->row(), hand.scale, board->layout.area().center());
        return;
    }
    // What was parted is what the Board now becomes, as it stands, back at
    // the size it was, the landing staying where it is.
    *board->spread = board->spread->shifted(hand.parted ? hand.shift : 0.0);
    board->spread->zoomTo(board->row(), hand.scale, at);
}

DesktopStageController::BoardAim DesktopStageController::boardAimInHand(const BoardOnDisplay &board, const Board::Arrival &coming,
                                                                       QPointF at, const BoardAim &previous) const
{
    using Kind = BoardAim::Kind;
    const BoardInHand &hand = *board.hand;
    BoardAim aim;
    // Every place is told from the row closed up, which stands still under
    // the hand while it parts and closes.
    const BoardOnDisplay row = boardWithout(board);
    const auto shows = [&](BoardAim &found, const Board::Layout &after, double seam, double lands) {
        found.after = QSharedPointer<const Board::Layout>::create(after);
        found.shift = lands - seam;
        const Board::Spread there = row.spread->shifted(found.shift);
        found.lands = found.named = there.cardAt(after, after.rectOf(after.placeOf(coming.window)));
    };
    // Straight down it is still at its place, until the row goes out with it.
    const double wide = hand.guest ? 0.0 : board.layout.rectOf(board.layout.placeOf(coming.window)).width() * hand.scale;
    const double reach = hand.pulled ? std::max(HomeReach, wide * PulledHomeShare) : HomeReach;
    const QPointF gone = at - hand.from;
    if (!hand.slid && hand.down <= PulledBeyond && std::hypot(gone.x(), std::min(0.0, gone.y())) <= reach) {
        aim.kind = Kind::Home;
        aim.target = coming.window;
        shows(aim, board.row(), 0.0, hand.home);
        return aim;
    }
    struct Found { Board::Slot slot; QRectF card; double away; };
    std::optional<Found> found;
    for (const Board::Slot &slot : row.layout.placed()) {
        const QRectF card = row.onScreen(slot.rect);
        const double across = std::max({card.left() - at.x(), at.x() - card.right(), 0.0});
        const double down = std::max({card.top() - at.y(), at.y() - card.bottom(), 0.0});
        const double away = across * 1000.0 + down;
        if (!found || away < found->away) found = Found{slot, card, away};
    }
    if (!found) return aim;
    const QRectF card = found->card;
    const Board::Books &books = *row.layout.books();
    const auto stands = books.find(found->slot.window);
    if (!stands) return aim;
    const Board::BookList &run = books.views()[stands->view].books;
    aim.target = found->slot.window;
    aim.card = aim.named = card;
    const auto lands = [&](BoardAim &one) {
        Board::Layout after = row.layout;
        const Board::Books before = books;
        (void)after.add(coming, one.target);
        after.update(coming.window, QString(), coming.minimum);
        if (!after.landFrom(before, coming, [&](Board::Layout &layout) { return boardLand(layout, coming.window, one); })) return false;
        const QRectF beside = found->slot.rect, own = after.rectOf(after.placeOf(coming.window));
        const bool across = Board::axisOf(one.side) == Board::Axis::Across;
        shows(one, after, !across ? beside.center().x() : one.side == Board::Side::Left ? beside.left() : beside.right(), own.center().x());
        return true;
    };
    const auto beside = [&](Kind kind, Board::Side side) {
        BoardAim one = aim;
        one.kind = kind;
        one.side = side;
        return lands(one) ? one : BoardAim{};
    };
    const auto &runs = books.views();
    if (runs[stands->view].asleep) {
        // One minimized is joined by nothing: beside it, a view of its own.
        // On the Board, which it is not on, that is beside the nearest there.
        const Board::Side side = at.x() < card.center().x() ? Board::Side::Left : Board::Side::Right;
        BoardAim one = beside(Kind::Alone, side);
        const qsizetype toward = side == Board::Side::Left ? -1 : 1;
        for (const qsizetype way : {toward, -toward}) {
            for (qsizetype v = stands->view + way; one.kind != Kind::None && v >= 0 && v < runs.size(); v += way) {
                if (runs[v].asleep) continue;
                one.target = (way < 0 ? runs[v].books.last() : runs[v].books.first()).rows.first().window;
                one.side = way < 0 ? Board::Side::Right : Board::Side::Left;
                return one;
            }
        }
        return {};
    }
    // Where a run ends, a view of its own between the two; past either end of
    // the Board it goes on with the row there, unless windows open alone.
    const double x = std::clamp(at.x(), card.left() + 1.0, card.right() - 1.0);
    const Board::Side near = x < card.center().x() ? Board::Side::Left : Board::Side::Right;
    const bool leads = near == Board::Side::Left;
    const bool ends = leads ? stands->book == 0 : stands->book == run.size() - 1;
    const bool last = ends && (leads ? stands->view == 0 : stands->view == books.views().size() - 1);
    const double from = leads ? x - card.left() : card.right() - x;
    const bool held = previous.kind == Kind::Alone && previous.target == aim.target && previous.side == near;
    if (ends && from <= SeamShare * card.width() + (held ? PanePlaceSettle : 0.0)) {
        const bool alone = !last || run.size() == 1 || books.opens() == Board::Books::Opens::Alone;
        return beside(alone ? Kind::Alone : Kind::Edge, near);
    }
    // Above or below the row, only how far along it the hand is counts.
    const bool over = at.y() >= card.top() && at.y() <= card.bottom();
    const double y = over ? std::clamp(at.y(), card.top() + 1.0, card.bottom() - 1.0) : card.center().y();
    aim.place = panePlaceAt(BentoRect{card.x(), card.y(), card.width(), card.height()}, x, y,
                            previous.target == aim.target ? previous.place : std::nullopt);
    if (!aim.place) return {};
    if (*aim.place == PanePlace::Middle) {
        aim.kind = Kind::Swap;
        return aim;
    }
    if (*aim.place == PanePlace::Top || *aim.place == PanePlace::Bottom) {
        const BoardAim one = beside(Kind::Beside, *aim.place == PanePlace::Top ? Board::Side::Above : Board::Side::Below);
        if (one.kind != Kind::None) return one;
    }
    const BoardAim one = beside(Kind::Beside, near);
    return one.kind != Kind::None ? one : beside(Kind::Edge, near);
}
}
