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

QString DesktopStageController::boardSelfOf(const KWin::EffectWindow *window)
{
    return window ? window->internalId().toString(QUuid::WithoutBraces) : QString();
}

bool DesktopStageController::boardWindowHere(const QString &self)
{
    const QUuid id = QUuid::fromString(self);
    const KWin::EffectWindow *window = id.isNull() ? nullptr : KWin::effects->findWindow(id);
    return window && !window->isDeleted();
}

namespace
{
// Whether a saved place or card waits for this window: for it alone while it
// stayed open, else for one of its application, and with `titled` its title.
template<typename Kept> bool waitsFor(const Kept &kept, const QString &self, const QString &app, const TitleMark &title, bool titled)
{
    if (!kept.self.isEmpty()) return kept.self == self;
    return !app.isEmpty() && kept.app == app && (!titled || kept.title == title);
}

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

int DesktopStageController::boardStackPosition(const KWin::EffectWindow *front) const
{
    // Stepping turns a Stack round, so it is counted from the card that came
    // onto the Board first, which stays the first however far it is turned.
    const QList<KWin::EffectWindow *> behind = boardBehind(front);
    int turned = 0;
    Board::WindowId first = m_boardIds.value(front);
    for (int at = 0; at < behind.size(); ++at) {
        const Board::WindowId id = m_boardIds.value(behind[at]);
        if (id == Board::NoWindow || id >= first) continue;
        first = id;
        turned = int(behind.size()) - at;
    }
    return turned + 1;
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

KWin::EffectWindow *DesktopStageController::boardWidest(const BoardOnDisplay &board, KWin::EffectWindow *front, bool across) const
{
    const auto along = [across](const KWin::EffectWindow *window) { return across ? leastOf(window).width() : leastOf(window).height(); };
    KWin::EffectWindow *widest = front;
    for (const auto &member : board.behind.value(m_boardIds.value(front, Board::NoWindow)))
        if (member && !member->isDeleted() && along(member) > along(widest)) widest = member;
    return widest;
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
    board.layout.put({nextId, boardNeed(board, next), boardAppOf(next), next->caption(), boardSelfOf(next)}, id);
    if (board.spread && board.spread->selected == id) board.spread->selected = nextId;
    // One taken out of this Stack goes back to it, whoever leads it by then.
    if (board.taken && board.taken->onto == id) {
        board.taken->onto = nextId;
        board.taken->at = std::max(0, board.taken->at - 1);
    }
    return next;
}

bool DesktopStageController::boardJoin(BoardOnDisplay &board, Board::WindowId id, Board::WindowId onto, int at)
{
    const QPointer<KWin::EffectWindow> window = board.windows.value(id);
    const QPointer<KWin::EffectWindow> front = board.windows.value(onto);
    if (id == onto || !window || !front || !board.layout.contains(onto)) return false;
    // Its own cards come with it, then the one it covers and that one's.
    // Further in, that one keeps the place, and they go in among those behind it.
    const auto was = board.behind;
    QList<QPointer<KWin::EffectWindow>> members = board.behind.take(id), there = board.behind.take(onto);
    members.prepend(window);
    there.prepend(front);
    at = std::clamp(at, 0, int(there.size()));
    members = there.mid(0, at) + members + there.mid(at);
    members.removeFirst();
    const Board::WindowId leads = at > 0 ? onto : id;
    board.behind.insert(leads, members);
    Board::Layout joined = board.layout;
    joined.remove(id);
    const bool fitted = joined.hasRoom(onto);
    if (at > 0) joined.update(onto, front->caption(), boardNeed(board, front));
    else joined.put({id, boardNeed(board, window), boardAppOf(window), window->caption(), boardSelfOf(window)}, onto);
    joined.makeRoomFor(leads);
    if (fitted && !joined.hasRoom(leads)) {
        board.behind = was;
        return false;
    }
    board.layout = joined;
    return true;
}

bool DesktopStageController::boardJoinFrom(BoardOnDisplay &board, const std::optional<Board::Books> &before,
                                           const Board::Arrival &coming, Board::WindowId onto, int at)
{
    const auto join = [&](Board::Layout &) { return boardJoin(board, coming.window, onto, at); };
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

bool DesktopStageController::boardStack(KWin::EffectWindow *window, KWin::EffectWindow *onto, int at, bool use)
{
    const QString key = boardHolding(window);
    auto board = m_boards.find(key);
    if (board == m_boards.end() || boardHolding(onto) != key || boardFrontOf(window)) return false;
    if (KWin::EffectWindow *front = boardFrontOf(onto)) onto = front;
    if (!boardJoin(*board, boardId(window), boardId(onto), at)) {
        qInfo() << "Kadunce" << Revision << "Board on" << key << "has no room for" << logNameOf(window) << "in front of" << logNameOf(onto);
        return false;
    }
    // Its old place has closed up: the view stays with what it showed.
    if (!board->spread) board->view.settle(board->layout);
    if (KWin::EffectWindow *front = boardFrontOf(window)) {
        qInfo() << "Kadunce" << Revision << "Board on" << key << "puts" << logNameOf(window) << "in the Stack of" << logNameOf(front)
                << "at" << boardBehind(front).indexOf(window) + 2 << "of" << boardBehind(front).size() + 1;
        return boardShowFront(key, front, use);
    }
    qInfo() << "Kadunce" << Revision << "Board on" << key << "stacks" << logNameOf(window) << "in front of" << logNameOf(onto)
            << "with" << boardBehind(window).size() << "behind it";
    return boardShowFront(key, window, use);
}

QSizeF DesktopStageController::boardSizeBefore(const KWin::EffectWindow *window) const
{
    // KWin keeps a floating geometry only for a window it maximized, tiled or
    // made full screen; any other's own size is the one it was taken with.
    for (const Session &session : m_sessions)
        for (const auto &saved : session.snapshots)
            if (saved.window == window) {
                const bool heldAside = saved.maximizeMode != KWin::MaximizeRestore || saved.quickTileMode != KWin::QuickTileMode{} || saved.fullScreen;
                const QSizeF size = QRectF(heldAside ? saved.floatingGeometry : saved.geometry).size();
                return size.isEmpty() ? QRectF(saved.floatingGeometry).size() : size;
            }
    return {};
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
    if (now != was) board->layout.put({now, need, boardAppOf(order.first()), order.first()->caption(), boardSelfOf(order.first())}, was);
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
    (void)board->layout.add(Board::Arrival{id, leastOf(front), boardAppOf(front), front->caption(), boardSelfOf(front)}, boardId(next));
    qInfo() << "Kadunce" << Revision << "Board on" << key << "takes" << logNameOf(front) << "out of its Stack;" << logNameOf(next)
            << "keeps the place";
    return boardShowFront(key, front, true);
}

bool DesktopStageController::boardTakeCard(KWin::EffectWindow *window, KWin::EffectWindow *onto, bool use)
{
    const QString key = boardHolding(window);
    auto board = m_boards.find(key);
    if (board == m_boards.end() || (onto && boardHolding(onto) != key)) return false;
    const Board::WindowId id = boardId(window);
    const auto windows = board->windows;
    const auto behind = board->behind;
    const auto spread = board->spread;
    const auto taken = board->taken;
    const Board::Layout layout = board->layout;
    KWin::EffectWindow *left = boardFrontOf(window);
    if (left) {
        for (auto &stack : board->behind) stack.removeAll(window);
        board->behind.removeIf([](const auto &stack) { return stack.value().isEmpty(); });
    } else if (board->behind.contains(id)) {
        left = boardTakeOut(*board, id);
        board->windows.insert(id, window);
    }
    if (!left) return false;
    if (onto && boardFrontOf(onto)) onto = boardFrontOf(onto);
    if (!onto) (void)board->layout.add(Board::Arrival{id, leastOf(window), boardAppOf(window), window->caption(), boardSelfOf(window)}, boardId(left));
    else if (!boardJoin(*board, id, boardId(onto), 0)) {
        board->windows = windows;
        board->behind = behind;
        board->layout = layout;
        board->spread = spread;
        board->taken = taken;
        return false;
    }
    if (!board->spread) board->view.settle(board->layout);
    qInfo() << "Kadunce" << Revision << "Board on" << key << "takes" << logNameOf(window) << "from the Stack of" << logNameOf(left)
            << (onto ? QStringLiteral("for the one of %1").arg(logNameOf(onto)) : QStringLiteral("for a place of its own"));
    return boardShowFront(key, window, use);
}

QList<DesktopStageController::BoardStands> DesktopStageController::boardViewOf(KWin::EffectWindow *window, bool wholeRun) const
{
    const auto board = m_boards.constFind(boardHolding(window));
    if (board == m_boards.cend()) return {};
    KWin::EffectWindow *front = boardFrontOf(window) ? boardFrontOf(window) : window;
    const qsizetype view = board->layout.viewOf(m_boardIds.value(front, Board::NoWindow));
    const double gap = board->layout.gap();
    // Of a run that goes on past the view, those the view shows with it.
    const bool past = view >= 0 && !wholeRun && board->layout.books()->views()[view].books.size() > board->layout.books()->most();
    const auto with = [&](const Board::Slot &slot) {
        return !past || (board->view.fullyShown(board->layout, board->layout.rectOf(board->layout.placeOf(m_boardIds.value(front))))
                         && board->view.fullyShown(board->layout, slot.rect));
    };
    QList<BoardStands> together;
    for (const Board::Slot &slot : board->layout.placed()) {
        const QPointer<KWin::EffectWindow> here = board->windows.value(slot.window);
        if (here && (here == front || (view >= 0 && board->layout.viewOf(slot.window) == view && with(slot)))) together.append({here, slot.rect, slot.rect.size() + QSizeF(gap, gap)});
    }
    std::sort(together.begin(), together.end(), [](const BoardStands &a, const BoardStands &b) {
        return std::abs(a.at.x() - b.at.x()) > 1.0 ? a.at.x() < b.at.x() : a.at.y() < b.at.y(); });
    return together;
}

void DesktopStageController::boardKeepTogether(const QList<BoardStands> &view)
{
    // Each stands with whom it was sent with last.
    m_boardTogether.removeIf([&view](const auto &kept) {
        return std::any_of(kept.cbegin(), kept.cend(), [&view](const BoardStands &one) {
            return !one.window || std::any_of(view.cbegin(), view.cend(), [&one](const BoardStands &other) { return other.window == one.window; }); });
    });
    if (view.size() > 1) m_boardTogether.append(view);
}

void DesktopStageController::boardUnplug(const QString &key)
{
    // Switched off as it went, it was noted then.
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend()) return;
    m_boardUnplugged.remove(key);
    if (!boardEverywhere() || !board->layout.books()) return;
    // One waiting here for another display waits for that one still.
    const auto waits = [this](const QPointer<KWin::EffectWindow> &window) {
        return std::any_of(m_boardUnplugged.cbegin(), m_boardUnplugged.cend(), [&](const auto &waiting) { return waiting.contains(window); });
    };
    // Its views stay together on the Board that takes its windows in.
    QList<QPointer<KWin::EffectWindow>> all;
    for (const Board::Slot &slot : board->layout.placed()) {
        const QPointer<KWin::EffectWindow> window = board->windows.value(slot.window);
        if (!window || all.contains(window)) continue;
        QList<BoardStands> view = boardViewOf(window, true);
        // On a display of another size they share it as it shares.
        for (BoardStands &one : view) one.size = {};
        boardKeepTogether(view);
        for (const BoardStands &one : view) {
            if (!waits(one.window)) all.append(one.window);
            const auto behind = boardBehind(one.window);
            if (!behind.isEmpty()) boardFollow(one.window, behind);
            for (auto *member : behind) if (!waits(member)) all.append(member);
        }
    }
    qInfo() << "Kadunce" << Revision << "Board on" << key << "is unplugged with" << all.size() << "windows";
    m_boardUnplugged.insert(key, all);
}

void DesktopStageController::boardWaitedFor()
{
    // Nothing waits for a display that is here.
    m_boardUnplugged.removeIf([this](const auto &waiting) { return outputForKey(waiting.key()) != nullptr; });
}

void DesktopStageController::boardParkAgain()
{
    // A display that joins can be nearer to a window waiting out of sight
    // than its own, and KWin then counts it there. It waits further out.
    // One in view now that waited there when KWin last had these displays is
    // put back out of sight with the rest, and comes into view again.
    const BoardStage *stage = m_host->boardStage();
    if (!stage || m_interactionWindow) return;
    const QStringList keys = m_boards.keys();
    for (const QString &key : keys) {
        const auto session = m_sessions.find(key);
        const KWin::LogicalOutput *output = outputForKey(key);
        if (!output || session == m_sessions.end() || session->applying || !session->laidArea) continue;
        const auto snapshots = session->snapshots;
        if (std::any_of(snapshots.cbegin(), snapshots.cend(), [&](const auto &saved) {
                const auto *client = saved.window && !saved.window->isDeleted() && !saved.window->isMinimized() ? saved.window->window() : nullptr;
                if (!client) return false;
                if (stage->parked(saved.window)) return client->moveResizeOutput() != output;
                const auto screens = KWin::effects->screens();
                return std::none_of(screens.cbegin(), screens.cend(), [client](const auto *screen) {
                    return QRectF(screen->geometry()).intersects(QRectF(client->moveResizeGeometry())); }); }))
            (void)applySession(session.value(), false);
    }
}

void DesktopStageController::boardReturnsTo(const QString &key, KWin::EffectWindow *window)
{
    for (auto &waiting : m_boardUnplugged) waiting.removeAll(window);
    if (!key.isEmpty()) m_boardUnplugged[key].append(window);
}

void DesktopStageController::boardStandTogether(BoardOnDisplay &board, KWin::EffectWindow *window, Board::WindowId id)
{
    for (qsizetype each = 0; each < m_boardTogether.size(); ++each) {
        const QList<BoardStands> view = m_boardTogether.at(each);
        const auto mine = std::find_if(view.cbegin(), view.cend(), [window](const BoardStands &one) { return one.window == window; });
        if (mine == view.cend()) continue;
        // Beside the nearest of them that is here, on the side it was.
        const BoardStands *mate = nullptr;
        qsizetype away = view.size();
        bool everyone = true;
        for (auto one = view.cbegin(); one != view.cend(); ++one) {
            const bool here = one->window && board.layout.contains(m_boardIds.value(one->window, Board::NoWindow));
            everyone = everyone && (here || !one->window);
            if (one == mine || !here || std::abs(one - mine) >= away) continue;
            away = std::abs(one - mine);
            mate = &*one;
        }
        if (mate) {
            const bool column = std::abs(mate->at.x() - mine->at.x()) <= 1.0;
            const Board::Side side = column ? (mine->at.y() < mate->at.y() ? Board::Side::Above : Board::Side::Below)
                                            : (mine->at.x() < mate->at.x() ? Board::Side::Left : Board::Side::Right);
            const bool set = board.layout.moveBeside(id, m_boardIds.value(mate->window, Board::NoWindow), side);
            qInfo() << "Kadunce" << Revision << "Board" << (set ? "stands" : "could not stand") << logNameOf(window)
                    << "beside" << logNameOf(mate->window) << "again: they came together";
        }
        if (everyone) {
            QHash<Board::WindowId, QSizeF> sizes;
            for (const BoardStands &one : view)
                if (one.window) sizes.insert(m_boardIds.value(one.window), one.size);
            (void)board.layout.shareAs(sizes);
            m_boardTogether.removeAt(each);
        }
        return;
    }
}

KWin::EffectWindow *DesktopStageController::boardNeighbour(const KWin::EffectWindow *window, Board::Side side) const
{
    const auto board = m_boards.constFind(boardHolding(window));
    if (board == m_boards.cend()) return nullptr;
    return board->windows.value(board->layout.neighbour(m_boardIds.value(window, Board::NoWindow), side)).data();
}

bool DesktopStageController::boardCanPart(const KWin::EffectWindow *window) const
{
    const auto board = m_boards.constFind(boardHolding(window));
    const Board::WindowId id = m_boardIds.value(window, Board::NoWindow);
    if (board == m_boards.cend() || id == Board::NoWindow) return false;
    return board->behind.contains(id) || board->layout.sharesView(id) != Board::NoWindow;
}

bool DesktopStageController::boardPart(KWin::EffectWindow *window)
{
    const QString key = boardHolding(window);
    auto board = m_boards.find(key);
    if (board == m_boards.end()) return false;
    const Board::WindowId id = boardId(window);
    if (board->behind.contains(id)) return boardPullOut(window);
    if (!board->layout.moveAlone(id, board->layout.sharesView(id))) return false;
    qInfo() << "Kadunce" << Revision << "Board on" << key << "gives" << logNameOf(window) << "a view of its own";
    return boardShowFront(key, window, true);
}

bool DesktopStageController::boardStandBy(KWin::EffectWindow *window, KWin::EffectWindow *card, OpenedFrom::Lands lands)
{
    if (lands == OpenedFrom::Lands::InFront) return boardStack(window, card);
    const QString key = boardHolding(window);
    auto board = m_boards.find(key);
    const Board::WindowId id = m_boardIds.value(window, Board::NoWindow);
    const Board::WindowId by = boardPlaceOf(card);
    if (board == m_boards.end() || !board->layout.contains(id) || !board->layout.contains(by) || id == by) return false;
    const bool together = board->layout.viewOf(id) == board->layout.viewOf(by);
    if (lands == OpenedFrom::Lands::Alone) return !together || boardPart(window);
    return together || (board->layout.moveBeside(id, by, Board::Side::Right) && boardShowFront(key, window, true));
}

bool DesktopStageController::boardTakeView(KWin::EffectWindow *window)
{
    if (KWin::EffectWindow *front = boardFrontOf(window)) window = front;
    const QString key = boardHolding(window);
    auto board = m_boards.find(key);
    const Board::WindowId id = m_boardIds.value(window, Board::NoWindow);
    if (board == m_boards.end() || board->filled || !board->layout.books() || !board->layout.contains(id)) return false;
    const Board::WindowId mate = board->layout.sharesView(id);
    if (mate == Board::NoWindow) return false;
    const QRectF its = board->layout.rectOf(board->layout.placeOf(id)), other = board->layout.rectOf(board->layout.placeOf(mate));
    const bool across = its.right() <= other.left() || its.left() >= other.right();
    const Board::Side side = across ? (its.x() < other.x() ? Board::Side::Left : Board::Side::Right)
                                    : (its.y() < other.y() ? Board::Side::Above : Board::Side::Below);
    const Board::Books before = *board->layout.books();
    if (!board->layout.moveAlone(id, mate, side == Board::Side::Left ? Board::Side::Left : Board::Side::Right)) return true;
    // All of the view, whatever part of one it was last given by hand.
    (void)board->layout.standAlone(id, Board::Stand{});
    board->whole = BoardOnDisplay::Whole{window, board->windows.value(mate), id, side, before, *board->layout.books()};
    qInfo() << "Kadunce" << Revision << "Board on" << key << "gives" << logNameOf(window) << "a whole view by the keys";
    return boardShowFront(key, window, true);
}

bool DesktopStageController::boardGiveViewBack(KWin::EffectWindow *window)
{
    if (KWin::EffectWindow *front = boardFrontOf(window)) window = front;
    const QString key = boardHolding(window);
    auto board = m_boards.find(key);
    const Board::WindowId id = m_boardIds.value(window, Board::NoWindow);
    if (board == m_boards.end() || !board->whole || board->filled || !board->layout.contains(id)) return false;
    // Its Stack may have stepped since.
    const auto stack = board->behind.value(id);
    if (board->whole->window != window && !stack.contains(board->whole->window)) return false;
    const auto whole = std::exchange(board->whole, std::nullopt);
    if (!board->layout.putBack(whole->before, whole->after, whole->id, id)) {
        // The Board has changed: beside the same card, where both still stand
        // in views of their own.
        const Board::WindowId mate = whole->mate ? boardPlaceOf(whole->mate) : Board::NoWindow;
        const auto alone = [&board](Board::WindowId of) { return board->layout.contains(of) && board->layout.sharesView(of) == Board::NoWindow; };
        if (!alone(id) || !alone(mate) || board->layout.books()->stand(board->layout.viewOf(id)).size != QSizeF(1.0, 1.0)
            || !board->layout.moveBeside(id, mate, whole->side)) return false;
    }
    qInfo() << "Kadunce" << Revision << "Board on" << key << "puts" << logNameOf(window) << "back in the view it shared";
    return boardShowFront(key, window, true);
}

bool DesktopStageController::boardPairOrPart(KWin::EffectWindow *window)
{
    if (KWin::EffectWindow *front = boardFrontOf(window)) window = front;
    const QString key = boardHolding(window);
    auto board = m_boards.find(key);
    const Board::WindowId id = m_boardIds.value(window, Board::NoWindow);
    if (board == m_boards.end() || !board->layout.books() || !board->layout.contains(id)) return false;
    const auto leftOf = [&board](Board::WindowId of) { return board->layout.rectOf(board->layout.placeOf(of)).x(); };
    if (const Board::WindowId mate = board->layout.sharesView(id); mate != Board::NoWindow) {
        // It keeps its side of the one it leaves, so nothing trades places.
        if (!board->layout.moveAlone(id, mate, leftOf(id) < leftOf(mate) ? Board::Side::Left : Board::Side::Right)) return false;
        board->parted = window;
        board->partedFrom = board->windows.value(mate);
        board->filled.clear();
        qInfo() << "Kadunce" << Revision << "Board on" << key << "sets" << logNameOf(window) << "apart by the keys";
        return boardShowFront(key, window, true);
    }
    struct Beside {
        Board::WindowId window;
        Board::Side side;
        int rank;
    };
    // The one it was last set apart from, then a card with no company to
    // leave, and the one after it before the one ahead of it.
    QList<Beside> beside;
    const QList<Board::BookView> &views = board->layout.books()->views();
    const qsizetype at = board->layout.viewOf(id);
    for (const auto &[view, side] : {std::pair{at + 1, Board::Side::Right}, std::pair{at - 1, Board::Side::Left}}) {
        if (view < 0 || view >= views.size()) continue;
        const Board::BookList &books = views[view].books;
        const Board::WindowId other = (side == Board::Side::Right ? books.first() : books.last()).rows.first().window;
        const KWin::EffectWindow *there = board->windows.value(other);
        const bool was = there && ((board->parted == window && board->partedFrom == there) || (board->parted == there && board->partedFrom == window));
        beside.append({other, side, was ? 0 : board->layout.sharesView(other) == Board::NoWindow ? 1 : 2});
    }
    std::stable_sort(beside.begin(), beside.end(), [](const Beside &a, const Beside &b) { return a.rank < b.rank; });
    for (const Beside &one : std::as_const(beside)) {
        if (!board->layout.moveBeside(one.window, id, one.side)) continue;
        board->filled.clear();
        qInfo() << "Kadunce" << Revision << "Board on" << key << "sets" << logNameOf(board->windows.value(one.window)) << "beside"
                << logNameOf(window) << "by the keys";
        return boardShowFront(key, window, true);
    }
    qInfo() << "Kadunce" << Revision << "Board on" << key << "has no card with room beside" << logNameOf(window);
    if (BoardStage *stage = m_host->boardStage()) stage->saysUnpaired(!beside.isEmpty());
    return false;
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

QJsonArray DesktopStageController::boardStacksSaved(const BoardOnDisplay &board, bool keeps) const
{
    QJsonArray stacks;
    if (!boardEverywhere()) return stacks;
    QSet<Board::WindowId> written;
    const auto write = [&stacks](const QList<BoardOnDisplay::KeptCard> &cards) {
        QJsonArray stack;
        for (const auto &card : cards) {
            QJsonObject one{{QStringLiteral("app"), card.app}, {QStringLiteral("window"), card.self}};
            card.title.saveIn(one);
            stack.append(one);
        }
        stacks.append(stack);
    };
    // While places wait for their windows, so do the cards of a Stack.
    if (keeps)
        for (const auto &stack : board.stacksKept) {
            write(stack);
            for (const auto &card : stack) written.insert(card.id);
        }
    for (auto stack = board.behind.cbegin(); stack != board.behind.cend(); ++stack) {
        QList<QPointer<KWin::EffectWindow>> all = stack.value();
        all.prepend(board.windows.value(stack.key()));
        QList<BoardOnDisplay::KeptCard> cards;
        bool known = false;
        for (const auto &window : std::as_const(all)) {
            if (!window) continue;
            known = known || (keeps && written.contains(m_boardIds.value(window, Board::NoWindow)));
            cards.append({boardAppOf(window), window->caption(), boardSelfOf(window)});
        }
        if (!known && cards.size() > 1) write(cards);
    }
    return stacks;
}

void DesktopStageController::boardStacksRead(BoardOnDisplay &board, const QJsonArray &saved)
{
    for (const auto &each : saved) {
        QList<BoardOnDisplay::KeptCard> stack;
        for (const auto &one : each.toArray()) {
            const QJsonObject card = one.toObject();
            const QString self = card.value(QStringLiteral("window")).toString();
            stack.append({card.value(QStringLiteral("app")).toString(), TitleMark::saved(card),
                          boardWindowHere(self) ? self : QString()});
        }
        if (stack.size() > 1) board.stacksKept.append(stack);
    }
}

void DesktopStageController::boardReadSaved()
{
    const BoardStage *stage = m_host->boardStage();
    if (!stage || !boardEverywhere()) return;
    for (const KWin::LogicalOutput *output : KWin::effects->screens())
        if (output && stage->isOn(output) && !m_sessions.contains(outputKey(output))) (void)openBoard(outputKey(output));
}

KWin::LogicalOutput *DesktopStageController::boardWaitingFor(KWin::EffectWindow *window, bool titledOnly) const
{
    const QString app = window && boardEverywhere() ? boardAppOf(window) : QString();
    if (app.isEmpty()) return nullptr;
    for (const bool titled : {true, false}) {
        if (titledOnly && !titled) break;
        KWin::LogicalOutput *found = nullptr;
        bool several = false;
        for (auto board = m_boards.cbegin(); board != m_boards.cend(); ++board) {
            const auto mine = [&](const auto &place) { return waitsFor(place, boardSelfOf(window), app, window->caption(), titled); };
            bool waits = false;
            if (board->kept)
                for (const Board::NodeId id : board->kept->waitingPlaces())
                    if (const auto *place = board->kept->node(id)) waits = waits || mine(*place);
            for (const auto &stack : board->stacksKept)
                for (const auto &card : stack) waits = waits || (card.id == Board::NoWindow && mine(card));
            KWin::LogicalOutput *output = waits ? outputForKey(board.key()) : nullptr;
            if (!output) continue;
            if (output == window->screen()) return output;
            several = several || found;
            found = output;
        }
        if (found) return several ? nullptr : found;
    }
    return nullptr;
}

bool DesktopStageController::boardBackBehind(BoardOnDisplay &board, KWin::EffectWindow *window, const Board::Arrival &coming)
{
    BoardOnDisplay::KeptCard *card = nullptr;
    QList<BoardOnDisplay::KeptCard> *stack = nullptr;
    // By app and title, or by app alone where no place waits for that app.
    const auto placeWaits = [&](bool titled) {
        if (!board.kept) return false;
        for (const Board::NodeId id : board.kept->waitingPlaces())
            if (const auto *place = board.kept->node(id); place && waitsFor(*place, coming.self, coming.app, coming.title, titled)) return true;
        return false;
    };
    for (const bool titled : {true, false}) {
        if (card || coming.app.isEmpty() || placeWaits(titled)) break;
        for (auto &each : board.stacksKept)
            for (auto &one : each)
                if (!card && one.id == Board::NoWindow && waitsFor(one, coming.self, coming.app, coming.title, titled)) {
                    card = &one;
                    stack = &each;
                }
    }
    if (!card) return false;
    card->id = coming.window;
    // Behind the last of those ahead of it that are here.
    KWin::EffectWindow *ahead = nullptr;
    for (const auto &one : std::as_const(*stack)) {
        if (one.id == card->id) break;
        if (KWin::EffectWindow *here = board.windows.value(one.id).data()) ahead = here;
    }
    if (!ahead) return false;
    KWin::EffectWindow *front = boardFrontOf(ahead) ? boardFrontOf(ahead) : ahead;
    auto &behind = board.behind[boardId(front)];
    behind.insert(behind.indexOf(ahead) + 1, window);
    board.windows.insert(coming.window, window);
    qInfo() << "Kadunce" << Revision << "Board gives" << logNameOf(window) << "back its place behind" << logNameOf(front);
    return true;
}

void DesktopStageController::boardBackInFront(BoardOnDisplay &board, KWin::EffectWindow *window, Board::WindowId id, bool reclaimed)
{
    for (auto &stack : board.stacksKept) {
        // One whose saved place took it in is the front of the Stack that
        // stood there.
        auto mine = std::find_if(stack.begin(), stack.end(), [id](const auto &card) { return card.id == id; });
        if (mine == stack.end() && reclaimed && stack.first().id == Board::NoWindow && stack.first().title == board.reclaimed
            && waitsFor(stack.first(), boardSelfOf(window), boardAppOf(window), QString(), false))
            mine = stack.begin();
        if (mine == stack.end()) continue;
        mine->id = id;
        for (auto card = mine + 1; card != stack.end(); ++card) {
            const QPointer<KWin::EffectWindow> other = board.windows.value(card->id);
            if (!other || board.waits(other)) continue;
            QList<QPointer<KWin::EffectWindow>> members = board.behind.take(card->id);
            members.prepend(other);
            board.layout.remove(card->id);
            board.behind[id].append(members);
            qInfo() << "Kadunce" << Revision << "Board puts" << logNameOf(other) << "back behind" << logNameOf(window);
        }
        return;
    }
}

void DesktopStageController::boardStackCardCame(BoardOnDisplay &board, const KWin::EffectWindow *window) const
{
    const Board::WindowId id = m_boardIds.value(window, Board::NoWindow);
    const QString app = boardAppOf(window);
    for (const bool titled : {true, false})
        for (auto &stack : board.stacksKept)
            for (auto &card : stack) {
                if (card.id == id) return;
                if (card.id != Board::NoWindow || !waitsFor(card, boardSelfOf(window), app, window->caption(), titled)) continue;
                card.id = id;
                return;
            }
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
    if (front == window || !session.windows.contains(front)) return false;
    // The front takes the number of the place it had first, or this one would
    // wait behind the number it drops as it comes.
    boardComeHome(board, session.outputName, front);
    const Board::WindowId id = boardId(window);
    // It may have a place already, having come before the front did.
    board.layout.remove(id);
    // Nor does it stay behind another that came before it, or was left there.
    for (auto &stack : board.behind) stack.removeAll(window);
    board.behind.removeIf([](const auto &stack) { return stack.value().isEmpty(); });
    // Behind the nearest of those that stood ahead of it.
    auto &behind = board.behind[boardId(front)];
    qsizetype at = 0;
    for (const auto &ahead : follow.order) {
        if (ahead == window) break;
        at = std::max(at, qsizetype(behind.indexOf(ahead)) + 1);
    }
    behind.insert(at, window);
    // take() may move what `behind` names.
    const auto brought = board.behind.take(id);
    auto &whole = board.behind[boardId(front)];
    for (const auto &other : brought)
        if (other != front && !whole.contains(other)) whole.append(other);
    board.windows.insert(id, window);
    boardStackCardCame(board, front);
    boardStackCardCame(board, window);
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
