/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// A Stack in one place of a Board (CARD-LIFECYCLE.md § 6, In a pane): the
// front window has the place, and the rest wait behind it, off every display,
// ready at the place's size. They step, close, leave and move as a pane's
// Stack does on a layout.
#include "DesktopStageInternal.h"

#include "BoardStage.h"

namespace Kadunce
{
QString DesktopStageController::boardAppOf(const KWin::EffectWindow *window)
{
    const QString desktopFile = window->window() ? window->window()->desktopFileName() : QString();
    return desktopFile.isEmpty() ? window->windowClass() : desktopFile;
}

namespace
{
// Long enough for an application to answer its move between displays, and for
// a Stack's front to have said which display that is.
constexpr qint64 FollowsWithinMs = 10000;
constexpr int LeavesWithinMs = 3000;

QSizeF leastOf(const KWin::EffectWindow *window)
{
    return window && window->window() ? QSizeF(window->window()->minSize()) : QSizeF();
}
}

QString DesktopStageController::boardHolding(const KWin::EffectWindow *window) const
{
    const Board::WindowId id = m_boardIds.value(window, Board::NoWindow);
    if (id == Board::NoWindow) return QString();
    for (auto board = m_boards.cbegin(); board != m_boards.cend(); ++board)
        if (board->windows.contains(id)) return board.key();
    return QString();
}

KWin::EffectWindow *DesktopStageController::boardWindow(const QString &key, Board::WindowId id) const
{
    const auto board = m_boards.constFind(key);
    return board == m_boards.cend() ? nullptr : board->windows.value(id).data();
}

QList<KWin::EffectWindow *> DesktopStageController::boardBehind(const KWin::EffectWindow *front) const
{
    QList<KWin::EffectWindow *> alive;
    const auto board = m_boards.constFind(boardHolding(front));
    if (board == m_boards.cend()) return alive;
    for (const auto &member : board->behind.value(m_boardIds.value(front)))
        if (member && !member->isDeleted()) alive.append(member.data());
    return alive;
}

KWin::EffectWindow *DesktopStageController::boardFrontOf(const KWin::EffectWindow *window) const
{
    const auto board = m_boards.constFind(boardHolding(window));
    if (board == m_boards.cend()) return nullptr;
    for (auto stack = board->behind.cbegin(); stack != board->behind.cend(); ++stack)
        if (std::any_of(stack->cbegin(), stack->cend(), [window](const auto &member) { return member == window; }))
            return board->windows.value(stack.key()).data();
    return nullptr;
}

QSizeF DesktopStageController::boardNeed(const BoardOnDisplay &board, const KWin::EffectWindow *front) const
{
    // A Stack needs what the largest of its apps does, so stepping through it
    // never moves a neighbour.
    QSizeF need = leastOf(front);
    for (const auto &member : board.behind.value(m_boardIds.value(front, Board::NoWindow))) need = need.expandedTo(leastOf(member));
    return need;
}

KWin::EffectWindow *DesktopStageController::boardTakeOut(BoardOnDisplay &board, Board::WindowId id)
{
    const QPointer<KWin::EffectWindow> gone = board.windows.take(id);
    for (auto &stack : board.behind) stack.removeIf([&](const auto &member) { return !member || member == gone; });
    QList<QPointer<KWin::EffectWindow>> members = board.behind.take(id);
    members.removeIf([](const auto &member) { return !member || member->isDeleted(); });
    board.behind.removeIf([](const auto &stack) { return stack.value().isEmpty(); });
    if (members.isEmpty()) {
        board.layout.remove(id);
        return nullptr;
    }
    // The next one has the place, and the rest wait behind it.
    KWin::EffectWindow *next = members.takeFirst();
    const Board::WindowId nextId = boardId(next);
    if (!members.isEmpty()) board.behind.insert(nextId, members);
    board.layout.put({nextId, boardNeed(board, next), boardAppOf(next), next->caption()}, id);
    if (board.spread && board.spread->selected == id) board.spread->selected = nextId;
    return next;
}

bool DesktopStageController::boardJoin(BoardOnDisplay &board, Board::WindowId id, Board::WindowId onto)
{
    const QPointer<KWin::EffectWindow> window = board.windows.value(id);
    const QPointer<KWin::EffectWindow> front = board.windows.value(onto);
    if (id == onto || !window || !front || !board.layout.contains(onto)) return false;
    // Its own cards come with it, then the one it covers and that one's.
    const auto was = board.behind;
    QList<QPointer<KWin::EffectWindow>> members = board.behind.take(id);
    members.append(front);
    members.append(board.behind.take(onto));
    board.behind.insert(id, members);
    Board::Layout joined = board.layout;
    joined.remove(id);
    const bool fitted = joined.hasRoom(onto);
    joined.put({id, boardNeed(board, window), boardAppOf(window), window->caption()}, onto);
    joined.makeRoomFor(id);
    if (fitted && !joined.hasRoom(id)) {
        board.behind = was;
        return false;
    }
    board.layout = joined;
    return true;
}

bool DesktopStageController::boardJoinFrom(BoardOnDisplay &board, const std::optional<Board::Books> &before,
                                           const Board::Arrival &coming, Board::WindowId onto)
{
    const auto join = [&](Board::Layout &) { return boardJoin(board, coming.window, onto); };
    return before ? board.layout.landFrom(*before, coming, join) : join(board.layout);
}

bool DesktopStageController::boardStacksOn(const QString &key, const KWin::EffectWindow *window, Board::WindowId onto,
                                           QSizeF need) const
{
    // Whether the place there would give each of the Stack's apps its size.
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend() || !board->layout.contains(onto)) return false;
    const Board::WindowId own = m_boardIds.value(window, Board::NoWindow);
    if (own == onto) return false;
    Board::Layout joined = board->layout;
    joined.remove(own);
    const bool fitted = joined.hasRoom(onto);
    const Board::WindowId as = own != Board::NoWindow ? own : std::numeric_limits<Board::WindowId>::max();
    joined.put({as, (window ? boardNeed(*board, window) : need).expandedTo(boardNeed(*board, board->windows.value(onto))), {}, {}}, onto);
    joined.makeRoomFor(as);
    return !fitted || joined.hasRoom(as);
}

bool DesktopStageController::boardShowFront(const QString &key, KWin::EffectWindow *front, bool use)
{
    auto board = m_boards.find(key);
    auto session = m_sessions.find(key);
    if (board == m_boards.end() || session == m_sessions.end() || !front) return false;
    const Board::WindowId id = boardId(front);
    if (board->spread) board->spread->selected = id;
    else if (use) (void)board->view.reveal(board->layout, id);
    const bool done = applyBoard(session.value(), use && !board->spread, front);
    KWin::effects->addRepaintFull();
    return done;
}

bool DesktopStageController::boardStack(KWin::EffectWindow *window, KWin::EffectWindow *onto)
{
    const QString key = boardHolding(window);
    auto board = m_boards.find(key);
    if (board == m_boards.end() || boardHolding(onto) != key || boardFrontOf(window)) return false;
    if (KWin::EffectWindow *front = boardFrontOf(onto)) onto = front;
    if (!boardJoin(*board, boardId(window), boardId(onto))) {
        qInfo() << "Kadunce" << Revision << "Board on" << key << "has no room for" << logNameOf(window) << "in front of" << logNameOf(onto);
        return false;
    }
    qInfo() << "Kadunce" << Revision << "Board on" << key << "stacks" << logNameOf(window) << "in front of" << logNameOf(onto)
            << "with" << boardBehind(window).size() << "behind it";
    return boardShowFront(key, window, true);
}

bool DesktopStageController::boardOrderStack(KWin::EffectWindow *front, const QList<KWin::EffectWindow *> &order)
{
    const QString key = boardHolding(front);
    auto board = m_boards.find(key);
    if (board == m_boards.end() || order.size() < 2) return false;
    const Board::WindowId was = boardId(front);
    const Board::WindowId now = boardId(order.first());
    if (!board->behind.contains(was)) return false;
    const QSizeF need = boardNeed(*board, front);
    board->behind.remove(was);
    QList<QPointer<KWin::EffectWindow>> rest;
    for (auto *member : order.mid(1)) rest.append(member);
    board->behind.insert(now, rest);
    if (now != was) board->layout.put({now, need, boardAppOf(order.first()), order.first()->caption()}, was);
    qInfo() << "Kadunce" << Revision << "Board on" << key << "brings" << logNameOf(order.first()) << "to the front of the Stack"
            << logNameOf(front) << "fronted";
    return boardShowFront(key, order.first(), true);
}

bool DesktopStageController::boardStepStack(KWin::EffectWindow *front, int delta)
{
    QList<KWin::EffectWindow *> ring = boardBehind(front);
    if (ring.isEmpty()) return false;
    // Round the ring: forward the old front goes to the back, back it stays
    // next to the front.
    KWin::EffectWindow *next = delta > 0 ? ring.takeFirst() : ring.takeLast();
    if (delta > 0) ring.append(front);
    else ring.prepend(front);
    ring.prepend(next);
    return boardOrderStack(front, ring);
}

bool DesktopStageController::boardCallForward(KWin::EffectWindow *window)
{
    KWin::EffectWindow *front = boardFrontOf(window);
    if (!front) return false;
    // As if stepped to it: the ones it passed go round to the back, in turn.
    const QList<KWin::EffectWindow *> behind = boardBehind(front);
    const qsizetype at = behind.indexOf(window);
    return boardOrderStack(front, behind.mid(at) + QList<KWin::EffectWindow *>{front} + behind.mid(0, at));
}

bool DesktopStageController::boardPullOut(KWin::EffectWindow *front)
{
    const QString key = boardHolding(front);
    auto board = m_boards.find(key);
    if (board == m_boards.end() || !board->behind.contains(boardId(front))) return false;
    const Board::WindowId id = boardId(front);
    KWin::EffectWindow *next = boardTakeOut(*board, id);
    if (!next) return false;
    board->windows.insert(id, front);
    (void)board->layout.add(Board::Arrival{id, leastOf(front), boardAppOf(front), front->caption()}, boardId(next));
    qInfo() << "Kadunce" << Revision << "Board on" << key << "takes" << logNameOf(front) << "out of its Stack;" << logNameOf(next)
            << "keeps the place";
    return boardShowFront(key, front, true);
}

void DesktopStageController::boardFollow(KWin::EffectWindow *front, const QList<KWin::EffectWindow *> &members)
{
    m_boardFollows.removeIf([](const auto &follow) { return !follow.value().front || follow.value().since.elapsed() > FollowsWithinMs; });
    BoardFollow follow{front, {front}, {}};
    follow.since.start();
    for (auto *member : members)
        if (member && member != front) follow.order.append(member);
    for (qsizetype at = 1; at < follow.order.size(); ++at) m_boardFollows.insert(follow.order.at(at).data(), follow);
}

bool DesktopStageController::boardTakesFollower(BoardOnDisplay &board, const Session &session, KWin::EffectWindow *window)
{
    const auto found = m_boardFollows.constFind(window);
    if (found == m_boardFollows.cend() || !found->front || !session.windows.contains(found->front)) return false;
    const BoardFollow follow = *found;
    m_boardFollows.erase(found);
    // Kept by address, which a window opened later may have been given.
    if (follow.since.elapsed() > FollowsWithinMs || !follow.order.contains(window)) return false;
    KWin::EffectWindow *front = follow.front;
    if (KWin::EffectWindow *stacked = boardFrontOf(front)) front = stacked;
    if (front == window) return false;
    const Board::WindowId id = boardId(window);
    // It may have a place already, having come before the front did.
    board.layout.remove(id);
    // Behind the nearest of those that stood ahead of it.
    auto &behind = board.behind[boardId(front)];
    qsizetype at = 0;
    for (const auto &ahead : follow.order) {
        if (ahead == window) break;
        at = std::max(at, qsizetype(behind.indexOf(ahead)) + 1);
    }
    behind.insert(at, window);
    behind.append(board.behind.take(id));
    board.windows.insert(id, window);
    qInfo() << "Kadunce" << Revision << "Board on" << session.outputName << "keeps" << logNameOf(window) << "behind" << logNameOf(front);
    return true;
}

void DesktopStageController::boardLeaves(const QList<KWin::EffectWindow *> &members)
{
    // On their way to another display behind their front: no place here is
    // opened for them meanwhile.
    m_boardLeaving.removeIf([](const auto &window) { return !window || window->isDeleted(); });
    QList<QPointer<KWin::EffectWindow>> gone;
    for (auto *member : members) {
        auto board = m_boards.find(boardHolding(member));
        if (board == m_boards.end()) continue;
        for (auto &stack : board->behind) stack.removeIf([member](const auto &other) { return other == member; });
        board->behind.removeIf([](const auto &stack) { return stack.value().isEmpty(); });
        m_boardLeaving.append(member);
        gone.append(member);
    }
    // One whose move never came would have no place anywhere.
    if (!gone.isEmpty()) QTimer::singleShot(LeavesWithinMs, m_host->boardStage(), [this, gone] { boardLeaversStay(gone); });
}

void DesktopStageController::boardLeaversStay(const QList<QPointer<KWin::EffectWindow>> &leavers)
{
    QSet<QString> boards;
    for (const auto &member : leavers) {
        if (!member || !m_boardLeaving.removeAll(member)) continue;
        if (const QString key = boardHolding(member); !key.isEmpty()) {
            boards.insert(key);
            qInfo() << "Kadunce" << Revision << "Board on" << key << "keeps" << logNameOf(member) << "that did not follow its Stack";
        }
    }
    for (const QString &key : std::as_const(boards))
        if (auto session = m_sessions.find(key); session != m_sessions.end()) (void)applyBoard(session.value(), false, nullptr);
}

void DesktopStageController::boardStays(KWin::EffectWindow *front, const QList<KWin::EffectWindow *> &members)
{
    // They did not go after all: one Stack again, behind their front where
    // that stayed too, else behind the first of them.
    QString key;
    for (auto *member : members) {
        m_boardLeaving.removeAll(member);
        if (key.isEmpty()) key = boardHolding(member);
    }
    if (key.isEmpty()) return;
    if (boardHolding(front) != key) front = members.first();
    boardFollow(front, members);
    if (auto session = m_sessions.find(key); session != m_sessions.end()) (void)applyBoard(session.value(), false, nullptr);
}

std::optional<NativeMoveSnapshot> DesktopStageController::boardRecord(KWin::EffectWindow *window) const
{
    const auto session = m_sessions.constFind(boardHolding(window));
    if (session == m_sessions.cend() || !window->window()) return std::nullopt;
    for (const auto &saved : session->snapshots)
        if (saved.window == window && saved.valid) return NativeMoveSnapshot{saved, window->window(), outputForKey(saved.outputName)};
    return std::nullopt;
}

bool DesktopStageController::boardGiveUp(KWin::EffectWindow *window)
{
    if (boardHolding(window).isEmpty()) return false;
    removeWindow(window, false);
    return true;
}
}
