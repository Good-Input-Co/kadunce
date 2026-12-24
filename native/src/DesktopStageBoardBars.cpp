/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// The title bars of a Stack in a Board's Spread (StackBars.h): which card is
// where, one held and passed through the others, one taken out into the hand,
// and the place open for one that is let go among them.
#include "DesktopStageInternal.h"

#include "BoardStage.h"

namespace Kadunce
{
namespace
{
QSet<Board::WindowId> everyone(const QHash<Board::WindowId, QPointer<KWin::EffectWindow>> &windows)
{
    return QSet<Board::WindowId>(windows.keyBegin(), windows.keyEnd());
}
}

DesktopStageController::BoardBars DesktopStageController::boardBars(const BoardOnDisplay &board, Board::WindowId front)
{
    BoardBars bars;
    bars.cards.append(board.windows.value(front));
    for (const auto &member : board.behind.value(front))
        if (member && !member->isDeleted()) bars.cards.append(member);
    const int size = int(bars.cards.size());
    if (board.held && board.held->front == front && board.held->scrub.size == size) {
        const StackScrub &scrub = board.held->scrub;
        bars.cards.move(scrub.from, scrub.place);
        bars.held = scrub.place;
        bars.start = scrub.ladderStart();
    } else if (board.rungs && board.rungs->onto == front) {
        bars.open = std::clamp(board.rungs->open, 0, size);
        bars.cards.insert(bars.open, nullptr);
        bars.start = Board::StackBars::startFor(board.rungs->start, size + 1);
    }
    return bars;
}

QRectF DesktopStageController::boardPlaceOf(const BoardOnDisplay &board, Board::WindowId front) const
{
    const BoardOnDisplay shown = board.hand && board.spread ? boardAsShown(board) : board;
    const Board::NodeId place = shown.row().placeOf(front);
    return place == Board::NoNode ? QRectF() : shown.onScreen(boardStanding(shown.row().rectOf(place), shown.windowOf(front)));
}

void DesktopStageController::boardRaiseAll(const QList<QPointer<KWin::EffectWindow>> &cards)
{
    for (auto card = cards.crbegin(); card != cards.crend(); ++card)
        if (*card && !(*card)->isDeleted() && (*card)->window()) KWin::workspace()->raiseWindow((*card)->window());
}

void DesktopStageController::boardFan(const BoardOnDisplay &board, QList<BoardDrawn> &drawn)
{
    const auto entryOf = [&](KWin::EffectWindow *window) {
        return std::find_if(drawn.begin(), drawn.end(), [window](const BoardDrawn &next) { return next.window == window; });
    };
    QList<Board::WindowId> fronts = board.behind.keys();
    if (board.rungs && !fronts.contains(board.rungs->onto)) fronts.append(board.rungs->onto);
    for (const Board::WindowId id : std::as_const(fronts)) {
        const QPointer<KWin::EffectWindow> front = board.windows.value(id);
        const auto first = entryOf(front);
        if (!front || first == drawn.end()) continue;
        const QRectF place = first->screen;
        const bool spread = board.spread.has_value();
        const BoardBars bars = boardBars(board, id);
        const int size = int(bars.cards.size());
        const Board::StackBars at{place, size, bars.start, spread ? board.pulled : 0.0};
        // The last card in front of each that is there to cover it.
        std::optional<int> covering;
        for (int index = 0; index < size; ++index) {
            KWin::EffectWindow *card = bars.cards.at(index);
            if (!card || card->isDeleted()) continue;
            auto entry = entryOf(card);
            if (entry == drawn.end()) {
                drawn.append(BoardDrawn{});
                entry = std::prev(drawn.end());
                entry->window = card;
            }
            entry->behind = card != front;
            entry->spread = spread;
            if (entry->behind) entry->front = front;
            if (!spread || size < 2) {
                entry->screen = place;
                continue;
            }
            BoardBar bar;
            bar.rung = at.shows(index) ? index - bars.start : -1;
            bar.height = at.height();
            bar.out = board.pulled;
            bar.edge = at.edge(index);
            bar.lift = place.height() - at.card(index).height();
            bar.covered = covering ? at.card(*covering).top() - at.card(index).top() : 0.0;
            bar.place = index + 1;
            bar.of = size;
            bar.held = index == bars.held;
            bar.more = index == at.last() ? size - 1 - index : 0;
            entry->peeks = entry->behind && bar.shows();
            entry->screen = at.card(index);
            entry->bar = bar;
            if (bar.shows()) covering = index;
        }
    }
}

std::optional<DesktopStageController::BoardBarAt> DesktopStageController::boardBarAt(const QString &key, QPointF at) const
{
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend() || !board->spread || board->pulled < 1.0 || board->hand) return std::nullopt;
    const Board::WindowId id = board->spread->at(board->row(), at);
    if (!board->behind.contains(id)) return std::nullopt;
    const BoardBars bars = boardBars(*board, id);
    const auto index = Board::StackBars{boardPlaceOf(*board, id), int(bars.cards.size()), bars.start}.at(at);
    if (!index || !bars.cards.at(*index)) return std::nullopt;
    return BoardBarAt{board->windows.value(id).data(), bars.cards.at(*index).data(), *index};
}

bool DesktopStageController::boardHoldBar(const QString &key, const BoardBarAt &bar)
{
    auto board = m_boards.find(key);
    const Board::WindowId id = m_boardIds.value(bar.front, Board::NoWindow);
    if (board == m_boards.end() || !board->spread || board->hand || !board->behind.contains(id)) return false;
    BoardOnDisplay::HeldBar held;
    held.front = id;
    held.scrub.begin(int(boardBehind(bar.front).size()) + 1, bar.index, 0.0);
    held.scrub.bothWays = bar.index > 0;
    board->held = held;
    board->spread->selected = id;
    qInfo() << "Kadunce" << Revision << "Board on" << key << "holds" << logNameOf(bar.card) << "in Spread," << held.scrub.place + 1 << "of" << held.scrub.size;
    boardPlaceAll(key, true);
    return true;
}

KWin::EffectWindow *DesktopStageController::boardHeldBar(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend() || !board->held) return nullptr;
    const BoardBars bars = boardBars(*board, board->held->front);
    return bars.held < 0 ? nullptr : bars.cards.at(bars.held).data();
}

int DesktopStageController::boardHeldFrom(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    return board == m_boards.cend() || !board->held ? 0 : board->held->scrub.from;
}

bool DesktopStageController::boardMoveBar(const QString &key, double travel, int notches)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end() || !board->held) return false;
    StackScrub &scrub = board->held->scrub;
    const int was = scrub.place;
    if (notches) (void)scrub.wheel(notches, travel);
    else (void)scrub.follow(travel);
    if (scrub.place != was) boardPlaceAll(key, true);
    return true;
}

void DesktopStageController::boardLetBar(const QString &key, bool commit)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end() || !board->held) return;
    const BoardOnDisplay::HeldBar held = *board->held;
    const BoardBars bars = boardBars(*board, held.front);
    board->held.reset();
    KWin::EffectWindow *front = board->windows.value(held.front);
    // A card closed meanwhile leaves nothing to order.
    if (commit && front && bars.held >= 0 && held.scrub.place != held.scrub.from) {
        QList<KWin::EffectWindow *> order;
        for (const auto &card : bars.cards) order.append(card.data());
        if (boardOrderStack(front, order)) return;
    }
    boardPlaceAll(key, true);
}

bool DesktopStageController::boardTakeCard(const QString &key, KWin::EffectWindow *card, QPointF from)
{
    auto board = m_boards.find(key);
    KWin::EffectWindow *front = boardFrontOf(card) ? boardFrontOf(card) : card;
    if (board == m_boards.end() || !card || !board->spread || board->hand || !board->layout.books()
        || !board->behind.contains(m_boardIds.value(front, Board::NoWindow))) return false;
    board->held.reset();
    const Board::WindowId id = boardId(card);
    BoardOnDisplay::Taken taken;
    taken.id = id;
    taken.selected = board->spread->selected;
    taken.at = card == front ? 0 : int(boardBehind(front).indexOf(card)) + 1;
    taken.layout = board->layout;
    taken.behind = board->behind;
    taken.all = everyone(board->windows);
    KWin::EffectWindow *stays = front;
    if (card == front) {
        stays = boardTakeOut(*board, id);
        board->windows.insert(id, card);
    } else {
        for (auto &stack : board->behind) stack.removeIf([card](const auto &member) { return !member || member == card; });
        board->behind.removeIf([](const auto &stack) { return stack.value().isEmpty(); });
    }
    // Meanwhile it has a view of its own on the Board, nothing else moved.
    taken.onto = boardId(stays);
    const Board::Books before = *board->layout.books();
    const Board::Arrival coming{id, boardNeed(*board, card), boardAppOf(card), card->caption(), boardSelfOf(card)};
    (void)board->layout.add(coming, taken.onto);
    BoardAim alone;
    alone.kind = BoardAim::Kind::Alone;
    alone.target = taken.onto;
    if (!board->layout.landFrom(before, coming, [&](Board::Layout &layout) { return boardLand(layout, id, alone); })) {
        board->layout = taken.layout;
        board->behind = taken.behind;
        board->spread->selected = taken.selected;
        return false;
    }
    board->taken = taken;
    board->spread->selected = taken.onto;
    boardShelve(*board, key);
    BoardInHand hand;
    hand.id = id;
    hand.of = board->row().windows();
    hand.row = board->row();
    (void)hand.row.remove(id);
    hand.from = from;
    hand.scale = board->spread->scale();
    hand.was = *board->spread;
    hand.rest = hand.was.centre();
    hand.slid = hand.taken = true;
    board->hand = hand;
    qInfo() << "Kadunce" << Revision << "Board on" << key << "takes" << logNameOf(card) << "out of its Stack into the hand," << taken.at + 1
            << "of" << boardBehind(stays).size() + 2;
    boardPlaceAll(key, true);
    return true;
}

bool DesktopStageController::boardDrawOut(const QString &key, KWin::EffectWindow *front)
{
    auto board = m_boards.find(key);
    auto session = m_sessions.find(key);
    const Board::WindowId id = m_boardIds.value(front, Board::NoWindow);
    if (board == m_boards.end() || session == m_sessions.end() || board->spread || board->taken || !board->layout.books()
        || !board->behind.contains(id)) return false;
    boardUnfill(key, front);
    BoardOnDisplay::Taken taken;
    taken.id = id;
    taken.layout = board->layout;
    taken.behind = board->behind;
    taken.all = everyone(board->windows);
    KWin::EffectWindow *next = boardTakeOut(*board, id);
    board->windows.insert(id, front);
    if (!next) {
        board->layout = taken.layout;
        return false;
    }
    taken.onto = boardId(next);
    board->taken = taken;
    qInfo() << "Kadunce" << Revision << "Board on" << key << "takes" << logNameOf(front) << "alone out of its Stack into the hand;"
            << logNameOf(next) << "shows in its place";
    (void)applyBoard(session.value(), false, nullptr);
    if (front->window()) KWin::workspace()->raiseWindow(front->window());
    return true;
}

void DesktopStageController::boardReturnCard(const QString &key)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end() || !board->taken) return;
    const BoardOnDisplay::Taken taken = *std::exchange(board->taken, std::nullopt);
    if (!board->windows.contains(taken.id)) return;
    if (everyone(board->windows) == taken.all && board->layout.area() == taken.layout.area()) {
        board->layout = taken.layout;
        board->behind = taken.behind;
        if (board->spread) board->spread->selected = taken.selected;
        boardShelve(*board, key);
        return;
    }
    // Others came or went meanwhile: it goes back among those still there.
    if (board->layout.contains(taken.onto)) (void)boardJoin(*board, taken.id, taken.onto, taken.at);
    boardShelve(*board, key);
}

void DesktopStageController::boardKeepCard(const QString &key)
{
    if (auto board = m_boards.find(key); board != m_boards.end()) board->taken.reset();
}

std::optional<DesktopStageController::BoardAim> DesktopStageController::boardAimRung(const BoardOnDisplay &board, const Board::Layout &closed,
                                                                                     const Board::Arrival &coming, Board::WindowId target,
                                                                                     QPointF at, bool front) const
{
    const int size = int(boardBars(board, target).cards.size()) - (board.rungs && board.rungs->onto == target ? 1 : 0);
    const bool taken = board.hand && board.hand->taken;
    // A card with none behind it has no title bars to go in among, but for
    // one just taken from it.
    if (size < 2 && !taken) return std::nullopt;
    const QRectF place = boardPlaceOf(board, target);
    const int start = board.rungs && board.rungs->onto == target ? board.rungs->start : 0;
    const auto rung = front ? std::optional<int>(0)
                            : Board::StackBars{place, size + 1, Board::StackBars::startFor(start, size + 1)}.takes(at);
    if (!rung) return std::nullopt;
    // Refused where the place cannot give it, or them, the size they need.
    Board::Layout joined = closed;
    const bool fitted = joined.hasRoom(target);
    joined.update(target, QString(), coming.minimum.expandedTo(boardNeed(board, board.windows.value(target))));
    joined.makeRoomFor(target);
    if (fitted && !joined.hasRoom(target)) return std::nullopt;
    BoardAim aim;
    aim.kind = BoardAim::Kind::Stack;
    aim.target = target;
    aim.card = aim.named = place;
    aim.rung = rung;
    Board::Layout after = closed;
    after.layAsleep(board.sleepers);
    if (board.hand && !board.hand->guest && !taken) {
        const double lands = after.rectOf(after.placeOf(target)).left();
        after = board.layout;
        after.vacate(coming.window);
        after.layAsleep(board.sleepers);
        aim.closes = lands - after.rectOf(after.placeOf(target)).left();
    }
    const Board::Layout &row = board.hand ? board.hand->row : board.row();
    aim.shift = after.rectOf(after.placeOf(target)).left() - row.rectOf(row.placeOf(target)).left();
    aim.after = QSharedPointer<const Board::Layout>::create(after);
    return aim;
}

bool DesktopStageController::boardOpenRungs(BoardOnDisplay &board, const BoardAim &aim)
{
    if (!aim.rung) return std::exchange(board.rungs, std::nullopt).has_value();
    const bool same = board.rungs && board.rungs->onto == aim.target;
    if (same && board.rungs->open == *aim.rung) return false;
    board.rungs = BoardOnDisplay::Rungs{aim.target, same ? board.rungs->start : 0, *aim.rung};
    return true;
}

QRectF DesktopStageController::boardOpenRung(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend() || !board->spread || !board->rungs) return {};
    const BoardBars bars = boardBars(*board, board->rungs->onto);
    const Board::StackBars at{boardPlaceOf(*board, board->rungs->onto), int(bars.cards.size()), bars.start};
    if (bars.open < 0 || !at.shows(bars.open)) return {};
    // In front of them all it is the whole card.
    return bars.open == bars.start ? at.card(bars.open) : at.bar(bars.open);
}

int DesktopStageController::boardRungsMore(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend() || !board->rungs || !boardParted(key)) return 0;
    const BoardBars bars = boardBars(*board, board->rungs->onto);
    const int size = int(bars.cards.size());
    if (bars.open == bars.start + Board::StackBars::Shown - 1 && bars.open < size - 1) return 1;
    return bars.open == bars.start && bars.start > 0 ? -1 : 0;
}

bool DesktopStageController::boardRungsOn(const QString &key, int by)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end() || !board->rungs) return false;
    const int size = int(boardBars(*board, board->rungs->onto).cards.size());
    const int start = Board::StackBars::startFor(board->rungs->start + by, size);
    const int went = start - board->rungs->start;
    if (!went) return false;
    board->rungs->start = start;
    board->rungs->open += went;
    boardPlaceAll(key, true);
    return true;
}
}
