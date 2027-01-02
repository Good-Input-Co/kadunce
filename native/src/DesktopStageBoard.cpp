/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// A display whose Board switch is on places its windows by the Board
// (BoardLayout.h) and shows them a screenful at a time (BoardView.h). The
// windows stay panes of this stage's session on that display: the Board says
// where each goes, and owns none of them.
#include "DesktopStageInternal.h"

#include "BoardStage.h"
#include "PanePlaces.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <virtualdesktops.h>

#include <QJsonDocument>

namespace Kadunce
{
namespace
{
QRectF boardRect(const KWin::Rect &rect)
{
    return QRectF(rect.x(), rect.y(), rect.width(), rect.height());
}

// The largest frame a window takes; its application may say none.
QSizeF largestFrame(const KWin::Window *client)
{
    const QSizeF most = client->maxSize();
    const QSizeF edges = QRectF(client->frameGeometry()).size() - QRectF(client->clientGeometry()).size();
    constexpr double Any = 1e6;
    return QSizeF(most.width() > 0.0 ? most.width() + edges.width() : Any, most.height() > 0.0 ? most.height() + edges.height() : Any);
}

// How far either side of a line between places a press takes it.
constexpr double BoardLineReach = 16.0;

// How far `point` stands from a display.
double distanceTo(const KWin::LogicalOutput *output, QPointF point)
{
    const QRectF rect(output->geometry());
    return std::hypot(std::max({rect.left() - point.x(), 0.0, point.x() - rect.right()}),
                      std::max({rect.top() - point.y(), 0.0, point.y() - rect.bottom()}));
}

// Beyond every display, far enough that no pointer, edge or neighbouring
// display reaches it: to the right, below, above or to the left, the first
// of them that leaves `output` the nearest display, which is the one KWin
// counts the window on. Nothing where another display is nearer each way.
std::optional<QRectF> parkedFrame(const KWin::LogicalOutput *output, QSizeF size, double top)
{
    constexpr double Beyond = 4000.0;
    const auto screens = KWin::effects->screens();
    QRectF all;
    for (const KWin::LogicalOutput *other : screens)
        if (other) all = all.united(QRectF(other->geometry()));
    const double left = output->geometry().x();
    for (const QPointF at : {QPointF(all.right() + Beyond, top), QPointF(left, all.bottom() + Beyond),
                             QPointF(left, all.top() - Beyond - size.height()), QPointF(all.left() - Beyond - size.width(), top)}) {
        const QRectF frame(at, size);
        const double own = distanceTo(output, frame.center());
        if (std::all_of(screens.cbegin(), screens.cend(), [&](const KWin::LogicalOutput *other) {
                return !other || other == output || distanceTo(other, frame.center()) > own; })) return frame;
    }
    return std::nullopt;
}

QString savedKey(const QString &key)
{
    const KWin::VirtualDesktop *desktop = KWin::effects->currentDesktop();
    return key + QLatin1Char('@') + (desktop ? desktop->id() : QString());
}

}

bool DesktopStageController::isBoardSession(const Session &session) const
{
    return m_boards.contains(session.outputName);
}

Board::WindowId DesktopStageController::boardId(KWin::EffectWindow *window)
{
    auto found = m_boardIds.constFind(window);
    if (found != m_boardIds.cend()) return *found;
    const BoardAway away = m_boardAway.take(window);
    const Board::WindowId id = away.window == window && away.id != Board::NoWindow ? away.id : m_nextBoardWindow++;
    m_boardIds.insert(window, id);
    return id;
}

DesktopStageController::BoardOnDisplay &DesktopStageController::openBoard(const QString &key)
{
    auto found = m_boards.find(key);
    if (found != m_boards.end()) return *found;
    BoardOnDisplay board;
    // Halves first: an arrival splits a place only while both halves stay
    // useful, else it opens a half-screen column and the Board grows.
    board.layout.setUseful(Board::Layout::UsefulSize);
    // Measured for its display as it is laid out, or first asked what it can
    // hold (boardMeasure).
    if (boardWholeViews()) board.layout.setBooks(2);
    const KSharedConfigPtr config = KSharedConfig::openConfig(QStringLiteral("kaduncerc"));
    const KConfigGroup saved = config->group(QStringLiteral("BoardSaved"));
    const QByteArray text = saved.readEntry(savedKey(key), QByteArray());
    if (!text.isEmpty()) {
        board.kept = board.layout;
        const QJsonObject was = QJsonDocument::fromJson(text).object();
        board.kept->restore(was);
        board.kept->waitOnlyFor(boardWindowHere);
        // Read from the file: at sign-in a Board opens while its stage is
        // still being made, before boardEverywhere() can answer.
        if (boardWholeViews() && (BoardStage::always(*config) || config->group(QStringLiteral("Board")).readEntry("AnyDisplay", true))) boardStacksRead(board, was.value(QStringLiteral("stacks")).toArray());
        qInfo() << "Kadunce" << Revision << "Board on" << key << "remembers"
                << board.kept->waitingPlaces().size() << "places for windows that come back";
        if (board.kept->isEmpty()) board.kept.reset();
        board.asleepKept = was.value(QStringLiteral("asleep")).toArray();
    }
    return *m_boards.insert(key, board);
}

void DesktopStageController::saveBoard(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend()) return;
    if (const BoardStage *stage = m_host->boardStage(); stage && stage->sessionEnding()) {
        qInfo() << "Kadunce" << Revision << "Board on" << key << "is not saved while the session may be ending";
        return;
    }
    KConfigGroup saved = KSharedConfig::openConfig(QStringLiteral("kaduncerc"))->group(QStringLiteral("BoardSaved"));
    const bool keeps = board->kept && board->keptAt == board->layout.changesByHand();
    QJsonObject now = (keeps ? *board->kept : board->layout).save();
    if (const QJsonArray stacks = boardStacksSaved(*board, keeps); !stacks.isEmpty()) now.insert(QStringLiteral("stacks"), stacks);
    if (const QJsonArray asleep = boardAsleepSaved(*board, key); !asleep.isEmpty()) now.insert(QStringLiteral("asleep"), asleep);
    saved.writeEntry(savedKey(key), QJsonDocument(now).toJson(QJsonDocument::Compact));
    saved.sync();
}

void DesktopStageController::boardTrimKept(BoardOnDisplay &board)
{
    if (!board.kept) return;
    if (board.keptAt != board.layout.changesByHand()) {
        board.kept.reset();
        return;
    }
    for (const Board::WindowId id : board.kept->windows())
        if (!board.layout.contains(id)) {
            // One put away finds its place in the saved Board too.
            if (board.layout.books() && board.layout.books()->isAway(id)) board.kept->putAway(id);
            else (void)board.kept->remove(id);
        }
}

Board::WindowId DesktopStageController::boardBeside(const BoardOnDisplay &board, const KWin::EffectWindow *arrival) const
{
    // Beside the window in use while the view shows it. The arrival can have
    // the focus before it has a place, so the one used before it counts, and
    // with none of them in view, the last window that is.
    const auto inView = [&](Board::WindowId id) {
        return id != Board::NoWindow && board.layout.contains(id)
            && board.view.fullyShown(board.layout, board.layout.rectOf(board.layout.placeOf(id)));
    };
    const BoardStage *stage = m_host->boardStage();
    for (KWin::EffectWindow *used : {KWin::effects->activeWindow(), stage ? stage->lastUsed() : nullptr,
                                     stage ? stage->usedBefore() : nullptr}) {
        if (!used || used == arrival) continue;
        const Board::WindowId id = m_boardIds.value(boardFrontOf(used) ? boardFrontOf(used) : used, Board::NoWindow);
        if (!inView(id)) continue;
        // Where every view is whole, right after the last one in it.
        Board::WindowId after = id;
        for (const Board::WindowId next : board.layout.windows())
            if (board.layout.books() && inView(next) && board.layout.viewOf(next) == board.layout.viewOf(id)) after = next;
        return after;
    }
    Board::WindowId last = Board::NoWindow;
    for (const Board::WindowId id : board.layout.windows())
        if (inView(id)) last = id;
    return last;
}

bool DesktopStageController::boardPlace(BoardOnDisplay &board, const Board::Arrival &arrival, Board::WindowId inUse)
{
    boardTrimKept(board);
    if (!board.kept) {
        (void)board.layout.add(arrival, inUse);
        return false;
    }
    Board::Layout &kept = *board.kept;
    kept.setGap(board.layout.gap());
    if (board.layout.books()) kept.setBooks(board.layout.books()->most());
    kept.setArea(board.layout.area());
    QHash<Board::NodeId, TitleMark> waited;
    for (const Board::NodeId id : kept.waitingPlaces()) waited.insert(id, kept.node(id)->title);
    (void)kept.add(arrival, inUse);
    const QList<Board::NodeId> waiting = kept.waitingPlaces();
    const bool reclaimed = waiting.size() < waited.size();
    for (const Board::NodeId id : waiting) waited.remove(id);
    board.reclaimed = waited.isEmpty() ? TitleMark() : waited.constBegin().value();
    board.layout = kept.withoutWaiting();
    for (const Board::WindowId id : board.layout.windows()) board.layout.makeRoomFor(id);
    board.keptAt = board.layout.changesByHand();
    if (kept.waitingPlaces().isEmpty()) board.kept.reset();
    return reclaimed;
}

bool DesktopStageController::boardForgetLate(const QString &key, bool shown)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end() || (!board->kept && board->stacksKept.isEmpty()) || !board->opened.isValid() || board->opened.elapsed() < BoardKeepsPlacesMs) return false;
    qInfo() << "Kadunce" << Revision << "Board on" << key << "lets go of"
            << (board->kept ? board->kept->waitingPlaces().size() : 0) << "places whose windows did not come back";
    board->kept.reset();
    board->stacksKept.clear();
    if (shown) saveBoard(key);
    return true;
}

void DesktopStageController::boardTidy(const QString &key)
{
    auto board = m_boards.find(key);
    const auto session = m_sessions.find(key);
    if (board == m_boards.end() || session == m_sessions.end() || session->applying) return;
    // In Spread it rests, as the other keys that size a card do.
    if (board->spread) return;
    board->kept.reset();
    const BoardStage *stage = m_host->boardStage();
    KWin::EffectWindow *inUse = KWin::effects->activeWindow();
    if (!board->windows.values().contains(inUse)) inUse = stage ? stage->lastUsed() : nullptr;
    if (inUse) inUse = boardFrontOf(inUse) ? boardFrontOf(inUse) : inUse;
    board->filled.clear();
    const Board::WindowId id = m_boardIds.value(inUse, Board::NoWindow);
    const bool evened = board->layout.even(id);
    if (evened) board->view.rest(board->layout);
    const bool paged = board->layout.contains(id) && board->view.reveal(board->layout, id);
    qInfo() << "Kadunce" << Revision << "Meta+B" << (evened ? "evens" : "tidies") << "the Board on" << key
            << (paged ? "and pages to" : "around") << logNameOf(inUse);
    (void)applyBoard(session.value(), false, nullptr);
}

// How long after it opens an application may still be putting its window back
// as it was left.
constexpr int BoardOpeningMs = 2000;

// A window that comes maximized or tiled stands in a place of its own like any
// other. How it came is in its record, and is given back on release. Full
// screen is the application's own and fills the screen over the Board.
void DesktopStageController::boardStandDown(KWin::EffectWindow *window)
{
    KWin::Window *client = window && !window->isDeleted() ? window->window() : nullptr;
    const BoardStage *stage = m_host->boardStage();
    if (!client || !stage || stage->sizesItself(window)) return;
    if (client->requestedMaximizeMode() != KWin::MaximizeRestore) client->maximize(KWin::MaximizeRestore);
    if (client->requestedQuickTileMode() != KWin::QuickTileMode{})
        client->setQuickTileMode(KWin::QuickTileMode{}, window->frameGeometry().center());
}

bool DesktopStageController::boardAdmits(KWin::EffectWindow *window, bool returning)
{
    BoardStage *stage = m_host->boardStage();
    // One just sent to another display is still on the old one until its
    // application answers: the Board there takes it, not the one it left.
    KWin::LogicalOutput *output = window && window->window() ? window->window()->moveResizeOutput() : nullptr;
    if (!stage || !output || !stage->isOn(output)) return false;
    const QString key = outputKey(output);
    if (!m_boards.contains(key) && m_sessions.contains(key)) {
        // A Bento layout already here gives its windows back first.
        restoreSession(key);
    }
    (void)openBoard(key);
    Session &session = m_sessions[key];
    session.outputName = key;
    for (const auto &saved : std::as_const(session.snapshots))
        if (saved.window == window) return true;
    session.snapshots.append(makeSnapshot(window));
    if (!returning) {
        m_boardOpened.removeIf([](const auto &opened) { return !opened.first || opened.second.hasExpired(BoardOpeningMs); });
        QElapsedTimer now;
        now.start();
        m_boardOpened.append({window, now});
        boardStandDown(window);
    }
    qInfo() << "Kadunce" << Revision << "Board on" << key << "takes" << logNameOf(window);
    // An app opened from Spread is what the person asked to see.
    if (auto board = m_boards.find(key); board != m_boards.end()) {
        board->spread.reset();
        board->hand.reset();
    }
    (void)applyBoard(session, true, window);
    return true;
}

bool DesktopStageController::boardRemoved(const QString &key, KWin::EffectWindow *window)
{
    m_boardLeaving.removeAll(window);
    m_boardFollows.remove(window);
    const bool keeps = m_boardKeepsPlaceOf.remove(window);
    auto board = m_boards.find(key);
    if (board == m_boards.end()) {
        m_boardIds.remove(window);
        return false;
    }
    const Board::WindowId beside = board->spread ? board->spread->beside(board->row()) : Board::NoWindow;
    const Board::WindowId id = m_boardIds.value(window, Board::NoWindow);
    BoardStage *drawnBy = m_host->boardStage();
    bool wasUsed = KWin::effects->activeWindow() == window || (drawnBy && drawnBy->lastUsed() == window);
    KWin::EffectWindow *next = id != Board::NoWindow && !boardSendAway(*board, key, id, keeps) ? boardTakeOut(*board, id) : nullptr;
    // Taken from a workspace not shown, the next gets no keys: KWin would go there.
    wasUsed = wasUsed && next && next->isOnCurrentDesktop();
    m_boardIds.remove(window);
    board->lost.start();
    boardShelve(*board, key);
    if (board->spread && !board->hand) board->spread->follow(board->row(), beside);
    if (BoardStage *stage = m_host->boardStage()) stage->forget(window);
    qInfo() << "Kadunce" << Revision << "Board on" << key << "gives back the place of" << logNameOf(window);
    saveBoard(key);
    auto session = m_sessions.find(key);
    if (session == m_sessions.end()) return true;
    if (session->snapshots.isEmpty()) {
        m_sessions.erase(session);
        boardPlaceAll(key, true);
        return true;
    }
    (void)applyBoard(session.value(), wasUsed && !board->spread, next);
    // KWin picks a window of its own as one closes; the Stack's next is what
    // now stands where the person was.
    if (wasUsed)
        QTimer::singleShot(0, &m_settleTimer, [this, key, front = QPointer<KWin::EffectWindow>(next)] {
            const auto now = m_boards.constFind(key);
            if (front && !front->isDeleted() && now != m_boards.cend() && !now->spread && !boardFrontOf(front) && front->isOnCurrentDesktop()) KWin::effects->activateWindow(front);
        });
    return true;
}

bool DesktopStageController::boardMinimizedChanged(KWin::EffectWindow *window)
{
    if (!window || !window->window()) return false;
    const QString key = outputKey(window->screen());
    auto session = m_sessions.find(key);
    const bool held = session != m_sessions.end() && session->windows.contains(window);
    if (!window->isMinimized()) {
        if (held || ownsWindow(window)) return false;
        BoardStage *stage = m_host->boardStage();
        if (stage && stage->isOn(window->screen()) && stage->heldAsCard(window)) {
            stage->gatherSoon();
            return true;
        }
        return boardAdmits(window, true);
    }
    if (!held || !isBoardSession(*session) || session->applying) return false;
    boardRemember(key, window);
    qInfo() << "Kadunce" << Revision << "Board on" << key << ":" << logNameOf(window)
            << "was minimized, so its place closes up";
    BoardStage *stage = m_host->boardStage();
    const bool away = stage && stage->parked(window);
    const bool used = stage && window->isOnCurrentDesktop() && (KWin::effects->activeWindow() == window || stage->lastUsed() == window);
    const QPointer<KWin::Window> client = window->window();
    const QPointF home = boardRect(stageArea(window->screen())).topLeft();
    removeWindow(window, false);
    // It comes back on its display, whoever brings it back.
    if (away && client) client->move(home);
    if (used) stage->keysAfterMinimizing(key);
    return true;
}

void DesktopStageController::boardHolds(Session &session)
{
    // The Board keeps its own places; the windows it shows are those the
    // session holds awake.
    session.windows.clear();
    for (const auto &saved : std::as_const(session.snapshots))
        if (saved.window && !saved.userMinimized && !saved.parked) session.windows.append(saved.window);
    session.rects.resize(std::size_t(session.windows.size()));
}

bool DesktopStageController::boardKeeps(Session &session, const char *path)
{
    boardHolds(session);
    if (!m_boardLogged.contains(QString::fromLatin1(path))) {
        m_boardLogged.insert(QString::fromLatin1(path));
        qInfo() << "Kadunce" << Revision << "Board on" << session.outputName << "keeps its places:" << path
                << "does not lay out a Board display";
    }
    return true;
}

bool DesktopStageController::boardHoldsRailAt(QPointF position)
{
    return !boardKeyAt(position).isEmpty();
}

bool DesktopStageController::boardBeginRail(const QString &key, QPointF position)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end() || board->spread) return false;
    // A window over the Board there takes its own press.
    if (const BoardStage *stage = m_host->boardStage()) if (const auto press = stage->pressAt(position); !press || press->line == 0) return false;
    // The display shows the Board from the view's offset; a T-joint gives
    // the deeper nest's line (dividerAt looks at the deepest first).
    const QPointF onBoard = position + QPointF(board->view.offset(), 0.0);
    const QList<Board::Divider> lines = Board::Layout::heldAt(boardLines(*board, board->view, board->layout), onBoard, BoardLineReach);
    if (lines.isEmpty()) return false;
    BoardRail rail{key, lines, {}, {}, board->layout.windows(), {}};
    for (const Board::Divider &line : lines) {
        rail.startedAt.append(line.at);
        qInfo() << "Kadunce" << Revision << "Board on" << key << "holds the"
                << (line.isEdge() ? "edge of the one there" : line.axis == Board::Axis::Across ? "line between columns" : "line between rows") << "at" << line.at;
    }
    m_boardRail = rail;
    return true;
}

void DesktopStageController::boardUpdateRail(QPointF position)
{
    auto board = m_boardRail ? m_boards.find(m_boardRail->key) : m_boards.end();
    auto session = m_boardRail ? m_sessions.find(m_boardRail->key) : m_sessions.end();
    if (board == m_boards.end() || session == m_sessions.end()) {
        m_boardRail.reset();
        return;
    }
    const QPointF onBoard = position + QPointF(board->view.offset(), 0.0);
    Board::Layout preview = board->layout;
    for (Board::Divider &line : m_boardRail->lines)
        line.at = preview.drag(line, line.axis == Board::Axis::Across ? onBoard.x() : onBoard.y());
    // A line between rows stands level with one in another column once near
    // it, and comes free dragged further.
    if (m_boardRail->lines.size() == 1 && m_boardRail->lines.first().axis == Board::Axis::Down && !m_boardRail->lines.first().isEdge()) {
        Board::Divider &line = m_boardRail->lines.first();
        std::optional<double> level;
        for (const Board::Divider &other : preview.dividers()) {
            const double away = std::abs(other.at - line.at);
            if (other.axis != line.axis || other.nest == line.nest || away > RowSnapReach) continue;
            if (!level || away < std::abs(*level - line.at)) level = other.at;
        }
        if (level) line.at = preview.drag(line, *level);
    }
    // Said once the hand is well past the stop, and until it is back at it.
    const double past = m_boardRail->stopping.isEmpty() ? 8.0 : 2.0;
    m_boardRail->stopping.clear();
    for (const Board::Divider &line : std::as_const(m_boardRail->lines)) {
        m_boardRail->across = line.axis == Board::Axis::Across;
        m_boardRail->stopping = preview.stopping(line, m_boardRail->across ? onBoard.x() : onBoard.y(), past);
        if (!m_boardRail->stopping.isEmpty()) break;
    }
    m_boardRail->preview = std::move(preview);
    KWin::effects->addRepaintFull();
}

DesktopStageController::LineStop DesktopStageController::boardLineStop() const
{
    LineStop stop;
    const auto board = m_boardRail && !m_boardRail->stopping.isEmpty() ? m_boards.constFind(m_boardRail->key) : m_boards.cend();
    if (board == m_boards.cend()) return stop;
    for (const Board::WindowId id : m_boardRail->stopping)
        if (KWin::EffectWindow *window = board->windowOf(id)) stop.windows.append(boardWidest(*board, window, m_boardRail->across));
    stop.output = stop.windows.isEmpty() ? nullptr : outputForKey(m_boardRail->key);
    stop.across = m_boardRail->across;
    return stop;
}

QList<DesktopStageController::GrabRail> DesktopStageController::boardGrabRails(const QString &key) const
{
    QList<GrabRail> plates, pills;
    const auto board = m_boards.constFind(key);
    KWin::LogicalOutput *output = outputForKey(key);
    if (board == m_boards.cend() || !output || board->spread || board->filled || m_restoring) return pills;
    const bool held = m_boardRail && m_boardRail->key == key;
    const Board::Layout &layout = held && m_boardRail->preview ? *m_boardRail->preview : board->layout;
    const QRectF display = boardRect(output->geometry());
    Board::View view = board->view;
    if (held) view.settle(layout);
    const QList<Board::Divider> lines = boardLines(*board, view, layout);
    QList<QRectF> places;
    for (const Board::WindowId id : layout.windows()) places.append(layout.rectOf(layout.placeOf(id)));
    const auto shown = [&](const Board::Divider &line) { return line.line.translated(-view.offset(), 0.0); };
    for (const Board::Divider &line : lines) {
        const bool vertical = line.axis == Board::Axis::Across;
        const QRectF at = shown(line);
        if (line.isEdge()) {
            // In the room outside it, midway, once it has some there.
            const QRectF outside = line.hit.translated(-view.offset(), 0.0).intersected(display);
            const bool holds = held && std::any_of(m_boardRail->lines.cbegin(), m_boardRail->lines.cend(),
                [&](const Board::Divider &each) { return each.nest == line.nest && each.after == line.after; });
            const double length = holds && m_boardRail->lines.size() == 1 ? 48.0 : 42.0;
            const QSizeF size = vertical ? QSizeF(4.0, length) : QSizeF(length, 4.0);
            const QPointF centre = at.center();
            if (!outside.isEmpty() && display.adjusted(1.0, 1.0, -1.0, -1.0).contains(centre))
                pills.append({key, -1, vertical, QRectF(centre - QPointF(size.width(), size.height()) / 2.0, size), outside});
            continue;
        }
        const QRectF hit = (vertical ? at.adjusted(-BoardLineReach, 0, BoardLineReach, 0) : at.adjusted(0, -BoardLineReach, 0, BoardLineReach)).intersected(display);
        if (hit.isEmpty()) continue;
        const bool holds = held && std::any_of(m_boardRail->lines.cbegin(), m_boardRail->lines.cend(),
            [&](const Board::Divider &each) { return each.nest == line.nest && each.after == line.after; });
        const double length = holds && m_boardRail->lines.size() == 1 ? 48.0 : 42.0;
        const QSizeF size = vertical ? QSizeF(4.0, length) : QSizeF(length, 4.0);
        // A mark for each two windows either side of it, midway along what
        // they share of the line and the screen shows.
        for (const QRectF &a : std::as_const(places)) for (const QRectF &b : std::as_const(places)) {
            if (std::abs((vertical ? a.right() : a.bottom()) - line.at) > 1.5
                || std::abs((vertical ? b.left() : b.top()) - line.at) > 1.5) continue;
            const double from = std::max({vertical ? a.top() : a.left(), vertical ? b.top() : b.left(), vertical ? line.line.top() : line.line.left()});
            const double to = std::min({vertical ? a.bottom() : a.right(), vertical ? b.bottom() : b.right(), vertical ? line.line.bottom() : line.line.right()});
            const double left = std::max(from - view.offset(), display.left()), right = std::min(to - view.offset(), display.right());
            const QPointF centre = vertical ? QPointF(at.x(), (from + to) / 2.0) : QPointF((left + right) / 2.0, at.y());
            if ((vertical ? to - from : right - left) <= size.width() + size.height() || !display.contains(centre)) continue;
            pills.append({key, -1, vertical, QRectF(centre - QPointF(size.width(), size.height()) / 2.0, size), hit});
        }
    }
    // A single line held leaves the meeting, so the plate waits for it.
    if (held && m_boardRail->lines.size() == 1) return pills;
    for (const Board::Divider &column : lines) {
        if (column.axis != Board::Axis::Across || column.isEdge()) continue;
        for (const Board::Divider &row : lines) {
            if (row.axis != Board::Axis::Down || row.isEdge()) continue;
            const QRectF down = shown(column);
            const QRectF across = shown(row);
            const QPointF centre(down.x(), across.y());
            const bool meet = std::min(std::abs(across.left() - centre.x()), std::abs(across.right() - centre.x())) < 1.5
                && centre.y() > down.top() - 1.0 && centre.y() < down.bottom() + 1.0;
            const QRectF plate(centre - QPointF(MiddleGrabRadius, MiddleGrabRadius), QSizeF(2 * MiddleGrabRadius, 2 * MiddleGrabRadius));
            if (!meet || !display.contains(centre)
                || std::any_of(plates.cbegin(), plates.cend(), [&](const GrabRail &other) { return (other.pill.center() - centre).manhattanLength() < 2.0; })) continue;
            plates.append({key, -1, true, plate, plate.intersected(display), true});
        }
    }
    return plates + pills;
}

QList<QRectF> DesktopStageController::boardRailPreview() const
{
    QList<QRectF> boxes;
    const auto board = m_boardRail && m_boardRail->preview ? m_boards.constFind(m_boardRail->key) : m_boards.cend();
    KWin::LogicalOutput *output = board != m_boards.cend() ? outputForKey(m_boardRail->key) : nullptr;
    if (!output || board->spread || board->filled) return boxes;
    const QRectF display = boardRect(output->geometry());
    // The line moves those out of view with it, so the view moves to stay on
    // the same books.
    Board::View view = board->view;
    view.settle(*m_boardRail->preview);
    for (const Board::Shown &shown : view.drawn(*m_boardRail->preview))
        if (shown.tier != Board::Tier::Parked && shown.screen.intersects(display)) boxes.append(shown.screen);
    return boxes;
}

void DesktopStageController::clickRail()
{
    const std::optional<BoardRail> rail = m_boardRail;
    finishRail(false);
    if (!rail || rail->lines.size() != 1 || !rail->lines.first().isEdge() || rail->lines.first().axis != Board::Axis::Across) return;
    const auto board = m_boards.constFind(rail->key);
    if (board == m_boards.cend()) return;
    const QRectF area = board->layout.area();
    if (board->layout.rectOf(rail->lines.first().nest).width() < area.width() - 1.0) return;
    const bool right = rail->lines.first().edge() == Board::Side::Right;
    (void)boardPage(QPointF(right ? area.right() - 1.0 : area.left() + 1.0, area.center().y()), right ? 1 : -1);
}

void DesktopStageController::boardFinishRail(bool commit)
{
    if (!m_boardRail) return;
    const BoardRail rail = *m_boardRail;
    m_boardRail.reset();
    KWin::effects->addRepaintFull();
    auto board = m_boards.find(rail.key);
    auto session = m_sessions.find(rail.key);
    if (board == m_boards.end() || session == m_sessions.end()) return;
    for (qsizetype i = 0; i < rail.lines.size(); ++i)
        qInfo() << "Kadunce" << Revision << "Board on" << rail.key << (commit ? "lets go of its line at" : "leaves its line at")
                << (commit ? rail.lines.at(i).at : rail.startedAt.at(i)) << "from" << rail.startedAt.at(i);
    if (!commit || !rail.preview) return;
    QHash<Board::WindowId, QSizeF> sized;
    for (const Board::Slot &slot : board->layout.placed()) sized.insert(slot.window, slot.rect.size());
    for (const Board::Divider &line : rail.lines) (void)board->layout.drag(line, line.at);
    for (const Board::Slot &slot : board->layout.placed())
        if (m_host->boardStage() && sized.value(slot.window) != slot.rect.size()) m_host->boardStage()->placedByHand(board->windows.value(slot.window));
    // Each window then travels to its new size as a layout's panes do,
    // cropped by its place and never stretched.
    const QList<QPointer<KWin::EffectWindow>> windows = session->windows;
    QList<QRectF> from;
    for (const auto &window : windows) from.append(window ? QRectF(window->frameGeometry()) : QRectF());
    (void)applyBoard(session.value(), false, nullptr, true);
    const QPointer<KWin::LogicalOutput> output = outputForKey(rail.key);
    const BoardStage *stage = m_host->boardStage();
    if (!output || !stage) return;
    QList<QPointer<KWin::EffectWindow>> moved;
    QList<QRectF> starts, ends;
    for (qsizetype i = 0; i < windows.size(); ++i) {
        const auto &window = windows.at(i);
        if (!window || window->isDeleted() || !window->window() || !stage->standsLive(window)) continue;
        const QRectF to(window->window()->moveResizeGeometry());
        if (to == from.at(i) || !QRectF(output->geometry()).contains(from.at(i))) continue;
        moved.append(window);
        starts.append(from.at(i));
        ends.append(to);
    }
    if (!moved.isEmpty()) m_host->animateBentoLayout(output, moved, starts, ends);
}

bool DesktopStageController::keepsOneSize(const KWin::EffectWindow *window)
{
    const KWin::Window *client = window ? window->window() : nullptr;
    if (!client) return false;
    const QSizeF most = client->maxSize(), least = client->minSize();
    return most.width() > 0.0 && most.height() > 0.0 && most.width() <= least.width() + 1.0 && most.height() <= least.height() + 1.0;
}

QList<Board::Divider> DesktopStageController::boardLines(const BoardOnDisplay &board, const Board::View &view, const Board::Layout &layout) const
{
    QList<Board::Divider> lines = view.lines(layout);
    lines.removeIf([&](const Board::Divider &line) {
        const auto *place = line.isEdge() ? layout.node(line.nest) : nullptr;
        const auto *window = place ? board.windowOf(place->window) : nullptr;
        return window && (keepsOneSize(window) || (m_host->boardStage() && m_host->boardStage()->sizesItself(window)));
    });
    return lines;
}

int DesktopStageController::boardLineAt(QPointF position, bool edges) const
{
    const auto board = m_boards.constFind(boardKeyAt(position));
    if (board == m_boards.cend() || board->spread || board->filled) return 0;
    int held = 0;
    QList<Board::Divider> lines = boardLines(*board, board->view, board->layout);
    if (edges) lines.removeIf([](const Board::Divider &line) { return !line.isEdge(); });
    for (const Board::Divider &line : Board::Layout::heldAt(lines, position + QPointF(board->view.offset(), 0.0), BoardLineReach))
        held |= line.axis == Board::Axis::Across ? 1 : 2;
    return held;
}

QRectF DesktopStageController::boardStanding(const QRectF &place, const KWin::EffectWindow *window) const
{
    const KWin::Window *client = window ? window->window() : nullptr;
    if (!client || place.isEmpty()) return place;
    const QSizeF size = place.size().expandedTo(client->minSize());
    QSizeF most = size.boundedTo(largestFrame(client));
    const BoardStage *stage = m_host->boardStage();
    if (const auto own = stage ? stage->ownSize(window) : std::nullopt) most = most.boundedTo(own->expandedTo(client->minSize()));
    if (most.width() > size.width() - 1.0 && most.height() > size.height() - 1.0) return place;
    const QSizeF taken(place.width() * most.width() / size.width(), place.height() * most.height() / size.height());
    // On whole pixels, where its window stands: half of one blurs it.
    const QPointF corner = place.center() - QPointF(taken.width(), taken.height()) / 2.0;
    return QRectF(QPointF(std::round(corner.x()), std::round(corner.y())), taken);
}

void DesktopStageController::boardMeasure(Board::Layout &layout, KWin::LogicalOutput *output)
{
    // Windows stand half a gap inside their places, so the Board reaches half
    // a gap past the area its display's cards keep to, and every gap, the
    // outermost too, is the one the cards have.
    const double gap = bentoPaneGap();
    layout.setGap(gap);
    if (const BoardStage *stage = m_host->boardStage()) layout.setOpens(stage->opensOn(output));
    layout.setSizesAlone(!output->isInternal());
    if (layout.books()) layout.setBooks(Board::Books::measure(boardRect(output->geometry()).size(), gap));
    layout.setArea(boardRect(stageArea(output)).adjusted(-gap / 2.0, -gap / 2.0, gap / 2.0, gap / 2.0));
}

bool DesktopStageController::applyBoard(Session &session, bool activate, KWin::EffectWindow *focus, bool geometryNow)
{
    const QString key = session.outputName;
    auto board = m_boards.find(key);
    QPointer<KWin::LogicalOutput> output = outputForKey(key);
    BoardStage *stage = m_host->boardStage();
    if (board == m_boards.end() || !output || !stage) return false;
    const QRectF area = boardRect(stageArea(output));
    boardMeasure(board->layout, output);
    boardForgetAway();
    (void)boardKeeps(session, "applySession");
    for (auto &stack : board->behind)
        stack.removeIf([&](const auto &member) { return !member || !session.windows.contains(member) || m_boardLeaving.contains(member); });
    board->behind.removeIf([](const auto &stack) { return stack.value().isEmpty(); });
    KWin::EffectWindow *active = KWin::effects->activeWindow();
    // One that fills the screen does until another window here is used.
    if (board->spread || (active && active != board->filled && session.windows.contains(active))
        || (activate && focus && focus != board->filled) || !session.windows.contains(board->filled)) board->filled.clear();
    Board::WindowId arrived = Board::NoWindow;
    Board::WindowId landedBy = Board::NoWindow; // whom it was let go beside
    // Windows the session holds that the Board has no place for arrive, the
    // place of the window in use split for them; places whose windows left go.
    for (const auto &window : std::as_const(session.windows)) {
        boardComeHome(*board, key, window);
        const Board::WindowId id = boardId(window);
        // One that left another Board has come; one still held here is leaving.
        if (!board->windows.contains(id)) m_boardLeaving.removeAll(window);
        if (board->waits(window) || m_boardLeaving.contains(window) || board->inHandOnly(id) || boardTakesFollower(*board, session, window)) continue;
        const QSizeF minimum = boardNeed(*board, window);
        if (board->layout.contains(id)) {
            // An app that now needs more, or whose place now gives less, is
            // given what it needs.
            board->layout.update(id, window->caption(), minimum);
            board->layout.makeRoomFor(id);
            continue;
        }
        const Board::Arrival coming{id, minimum, boardAppOf(window), window->caption(), boardSelfOf(window)};
        if (boardBackBehind(*board, window, coming)) continue;
        // Asked to open beside the card in front, it does where both fit.
        const auto beside = m_boardAddresses.contains(window) ? std::nullopt : stage->takeBeside(window);
        const Board::WindowId front = beside ? boardPlaceOf(beside->front) : Board::NoWindow;
        const Board::WindowId inUse = board->layout.contains(front) ? front : board->gathering && arrived != Board::NoWindow ? arrived
            : board->gathering ? m_boardIds.value(active != window ? active : nullptr, Board::NoWindow) : boardBeside(*board, window);
        const std::optional<Board::Books> before = board->layout.books() ? std::optional(*board->layout.books()) : std::nullopt;
        if (beside) board->layout.setOpens(beside->opens);
        if (beside && board->kept) board->kept->setOpens(beside->opens);
        const bool reclaimed = boardPlace(*board, coming, inUse);
        if (beside) board->layout.setOpens(stage->opensOn(output));
        if (beside && board->kept) board->kept->setOpens(stage->opensOn(output));
        board->windows.insert(id, window);
        arrived = id;
        // Carried here by hand, it goes where the place map said.
        const auto landing = stage->takeLanding(window);
        stage->forgetOpenedFrom(window);
        // Where every view is whole that is its only place: not first the one
        // it was minimized from.
        const bool home = landing && landing->kind == BoardAim::Kind::Home;
        if (before && landing && !home && landing->kind != BoardAim::Kind::None) m_boardAddresses.remove(window);
        else (void)boardReturn(*board, window, coming, before);
        stage->noteNeed(window, minimum);
        if (landing) {
            landedBy = landing->target;
            stage->placedByHand(board->windows.value(landing->kind == BoardAim::Kind::Stack ? landing->target : id));
            if (landing->kind == BoardAim::Kind::Stack) (void)boardJoinFrom(*board, before, coming, landing->target, landing->rung.value_or(0));
            else if (landing->kind == BoardAim::Kind::Whole)
                boardFill(window);
            else if (home || landing->kind == BoardAim::Kind::First) {} // Where it stood, or alone.
            else if (before)
                (void)board->layout.landFrom(*before, coming, [&](Board::Layout &layout) { return boardLand(layout, id, *landing); });
            else if (landing->kind == BoardAim::Kind::Edge)
                (void)board->layout.move(id, board->layout.root(), landing->side);
            else if (landing->kind != BoardAim::Kind::None && board->layout.contains(landing->target))
                (void)board->layout.moveBeside(id, landing->target,
                    landing->kind == BoardAim::Kind::Beside ? landing->side : Board::Side::Right);
            // As wide as the wheel made it in the hand.
            if (landing->wide > 0.0 && landing->kind != BoardAim::Kind::Stack && landing->kind != BoardAim::Kind::Whole)
                (void)board->layout.widen(id, landing->wide);
        }
        else boardBackInFront(*board, window, id, reclaimed);
        if (!landing || home) boardStandTogether(*board, window, id);
        if (reclaimed || !board->opened.isValid()) {
            board->opened.start();
            if (board->kept || !board->stacksKept.isEmpty()) stage->forgetPlacesIn(BoardKeepsPlacesMs + 100);
        }
        qInfo() << "Kadunce" << Revision << "Board on" << key << (reclaimed ? "gives back its saved place to" : "places")
                << logNameOf(window) << "at" << board->layout.rectOf(board->layout.placeOf(id)) << "minimum" << minimum;
    }
    const Board::WindowId beside = board->spread ? board->spread->beside(board->row()) : Board::NoWindow;
    // Those in a place and those waiting behind one.
    const QList<Board::WindowId> held = board->windows.keys();
    for (const Board::WindowId id : held) {
        const auto window = board->windows.value(id);
        if (window && session.windows.contains(window)) continue;
        if (!boardSendAway(*board, key, id, false)) (void)boardTakeOut(*board, id);
        // One handed to another display is drawn there, not here, and one
        // another Board has already taken is that Board's.
        if (window && boardHolding(window).isEmpty()) {
            m_boardIds.remove(window);
            stage->forget(window);
        }
    }
    boardTrimKept(*board);
    // A line held between places that are no longer the same is let go of.
    if (m_boardRail && m_boardRail->key == key && m_boardRail->windows != board->layout.windows()) m_boardRail.reset();
    // The view keeps within the Board, and an arrival is brought on screen.
    KWin::EffectWindow *used = KWin::effects->activeWindow();
    if (KWin::EffectWindow *front = used ? boardFrontOf(used) : nullptr) used = front;
    board->view.settle(board->layout, board->layout.contains(landedBy) ? landedBy : m_boardIds.value(used, Board::NoWindow));
    boardShelve(*board, key);
    if (board->spread && !board->hand) board->spread->follow(board->row(), beside);
    if (arrived != Board::NoWindow && board->view.reveal(board->layout, arrived))
        qInfo() << "Kadunce" << Revision << "Board on" << key << "pages to its arrival at offset" << board->view.offset();
    if (geometryNow) {
        saveBoard(key);
        // Panels that come or go after this lay it out again (followWorkArea).
        session.laidArea = stageArea(output);
    }
    const QRectF display = boardRect(output->geometry());
    // Where no side of this display is clear of the others, one that waits
    // stands on the display, under the windows in use.
    const auto parked = [&](QSizeF size) {
        if (const auto frame = parkedFrame(output, size, area.top())) return *frame;
        qWarning() << "Kadunce" << Revision << "Board on" << key << "has another display on every side: a window waits on it";
        return QRectF(display.topLeft(), size);
    };
    for (const RestoreSnapshot &saved : std::as_const(session.snapshots)) stage->learnOwnSize(saved.window, saved);
    // The place of a window that stands smaller in it, for those behind it.
    QHash<const KWin::EffectWindow *, QSizeF> rooms;
    QList<BoardDrawn> drawn;
    session.rects.assign(std::size_t(session.windows.size()), BentoRect{});
    QList<QPointer<KWin::EffectWindow>> live;
    QPointer<KWin::EffectWindow> firstLive;
    for (const Board::Shown &shown : board->view.drawn(board->layout)) {
        const QPointer<KWin::EffectWindow> window = board->windows.value(shown.window);
        if (!window || window->isDeleted() || !window->window()) continue;
        BoardDrawn next;
        next.window = window;
        next.tier = shown.tier;
        next.spread = board->spread.has_value();
        if (window == board->filled) {
            next.tier = Board::Tier::Live;
            next.fills = true;
            next.screen = shown.screen;
            next.frame = QRectF(window->frameGeometry());
            drawn.append(next);
            continue;
        }
        const QRectF screen = boardStanding(shown.screen, window);
        if (screen != shown.screen) rooms.insert(window, shown.size);
        QSizeF size(std::floor(shown.size.width() * screen.width() / shown.screen.width() + 0.01),
                    std::floor(shown.size.height() * screen.height() / shown.screen.height() + 0.01));
        // A window only partly in view is a picture: its frame stays on its
        // own display, and only the part in view is drawn. One too big for the
        // whole display is in view from its corner.
        const QRectF within(screen.topLeft(), screen.size().boundedTo(area.size()));
        if (next.tier == Board::Tier::Live && !display.contains(within.adjusted(1, 1, -1, -1)))
            next.tier = Board::Tier::Picture;
        // Drawn where its place is, off the display too, so it slides in from
        // its own side; Spread draws every place.
        next.screen = board->onScreen(screen.translated(board->view.offset(), 0.0));
        if (next.tier != Board::Tier::Live && (size.width() > display.width() || size.height() > display.height())) {
            // A frame larger than the display keeps its place's shape at the
            // display's size, and never less than its minimum.
            const double fit = std::min(display.width() / size.width(), display.height() / size.height());
            size = QSizeF(std::floor(size.width() * fit), std::floor(size.height() * fit))
                       .expandedTo(window->window()->minSize());
        }
        if (next.tier == Board::Tier::Parked) {
            // Asked once for its place's size, so Spread shows it as it will
            // be; an application that answers with another keeps its own.
            const QSizeF kept = QRectF(window->window()->moveResizeGeometry()).size();
            next.frame = parked(kept.isEmpty() || !stage->asked(window, size) ? size : kept);
        } else if (next.tier == Board::Tier::Live) {
            next.frame = QRectF(QPointF(std::round(screen.x()), std::round(screen.y())), size);
            // Typed into by the keys on screen, it ends a gutter above them,
            // or stands higher where it cannot be that short.
            if (const auto keys = board->spread || stage->sizesItself(window) ? std::nullopt : stage->keysTopFor(output, window)) {
                const double foot = *keys - board->layout.gap();
                if (next.frame.bottom() > foot) {
                    const double height = std::max({foot - next.frame.top(), window->window()->minSize().height(), Board::Layout::LeastRow});
                    next.frame = QRectF(next.frame.left(), std::max(area.top(), foot - height), next.frame.width(), std::min(height, next.frame.height()));
                    next.screen = next.frame;
                    next.shortForKeys = true;
                }
            }
            live.append(window);
            if (!firstLive) firstLive = window;
        } else {
            // Kept at its usable size at its place's corner, within the display.
            QPointF at(std::round(screen.x()), std::round(screen.y()));
            at.setX(std::max(display.left(), std::min(at.x(), display.right() - size.width())));
            at.setY(std::max(display.top(), std::min(at.y(), display.bottom() - size.height())));
            next.frame = QRectF(at, size);
            if (geometryNow) qInfo() << "Kadunce" << Revision << "Board on" << key << "shows" << logNameOf(window)
                    << (next.tier == Board::Tier::Icon ? "as its icon" : "as a picture") << "in" << screen
                    << "minimum" << window->window()->minSize() << "scale"
                    << (size.width() > 0.0 ? screen.width() / size.width() : 0.0);
        }
        const int index = session.windows.indexOf(window);
        if (index >= 0 && area.width() > 0.0 && area.height() > 0.0)
            session.rects[std::size_t(index)] = BentoRect{(next.frame.x() - area.x()) / area.width(),
                (next.frame.y() - area.y()) / area.height(), next.frame.width() / area.width(),
                next.frame.height() / area.height()};
        drawn.append(next);
    }
    // Those behind a Stack's front wait off every display at its size.
    for (auto stack = board->behind.cbegin(); stack != board->behind.cend(); ++stack) {
        const auto front = std::find_if(drawn.cbegin(), drawn.cend(), [&](const BoardDrawn &next) { return next.window == board->windows.value(stack.key()); });
        if (front == drawn.cend()) continue;
        const BoardDrawn place = *front;
        for (const auto &member : stack.value()) {
            if (!member || member->isDeleted() || !member->window()) continue;
            BoardDrawn next;
            next.window = member;
            next.tier = Board::Tier::Parked;
            next.behind = true;
            next.screen = place.screen;
            const QSizeF size = boardStanding(QRectF(QPointF(), rooms.value(place.window, place.frame.size())), member).size().expandedTo(member->window()->minSize());
            const QSizeF kept = QRectF(member->window()->moveResizeGeometry()).size();
            next.frame = parked(kept.isEmpty() || !stage->asked(member, size) ? size : kept);
            drawn.append(next);
        }
    }
    if (board->spread) boardFan(*board, drawn);
    stage->show(key, drawn, !geometryNow);
    session.applying = true;
    const auto done = qScopeGuard([&] {
        auto current = m_sessions.find(key);
        if (current != m_sessions.end()) current->applying = false;
    });
    for (const BoardDrawn &next : std::as_const(drawn)) {
        const QPointer<KWin::EffectWindow> window = next.window;
        if (!window || window->isDeleted() || !window->window()) continue;
        // Asked into its place again, one on its way to another display
        // would never leave.
        if (stage->leaving(window)) continue;
        const QRectF frame(window->frameGeometry());
        if (next.fills || (frame == next.frame && QRectF(window->window()->moveResizeGeometry()) == next.frame)) continue;
        // While the view slides, only a window coming out of its park is
        // moved; the rest are moved once it stops.
        const auto screens = KWin::effects->screens();
        const bool wasParked = std::none_of(screens.cbegin(), screens.cend(), [&](const KWin::LogicalOutput *other) {
            return other && QRectF(other->geometry()).adjusted(-1000, -1000, 1000, 1000).intersects(frame); });
        if (!geometryNow && !(wasParked && next.tier != Board::Tier::Parked)) continue;
        QPointer<KWin::Window> client = window->window();
        const auto valid = [&] {
            return window && !window->isDeleted() && client && window->window() == client && output
                && !window->isUserMove() && !window->isUserResize();
        };
        if (next.tier == Board::Tier::Parked) {
            // KWin brings a window it resizes off every display back into
            // view once the client draws the new size; it is parked again then.
            stage->ask(window, next.frame.size());
            if (valid()) client->moveResize(KWin::RectF(next.frame));
            // It leaves now, whether or not its client draws the size.
            if (valid()) client->move(next.frame.topLeft());
            continue;
        }
        if (!applyNativePlacement(client.data(), output.data(), KWin::RectF(next.frame), valid)) continue;
        // KWin moves a window it has also asked for another size only once the
        // client draws one, and one that keeps a size of its own may draw
        // none: its place is taken now, and the size may follow. One still
        // drawn where it was takes its clicks there until it goes.
        if (!stage->staysPut(window)) client->move(next.frame.topLeft());
    }
    // Live windows stand over pictures and icons, which are larger than they look.
    // Not at every step under a finger, nor over one that fills the screen.
    if (!m_boardUnderFinger && !board->filled && live.size() != drawn.size())
        for (const auto &window : std::as_const(live))
            if (window && window->window()) KWin::workspace()->raiseWindow(window->window());
    // One in use that floats over the Board stays over it.
    if (KWin::EffectWindow *over = KWin::effects->activeWindow(); over && over->window() && over->isNormalWindow() && over->screen() == output && boardHolding(over).isEmpty())
        KWin::workspace()->raiseWindow(over->window());
    if (board->filled && board->filled == KWin::effects->activeWindow() && board->filled->window()) KWin::workspace()->raiseWindow(board->filled->window());
    // One in hand stays in use, and over the rest, while the Board pages
    // under it; boardPutBack sees to the focus once it is let go.
    const bool inHand = active && stage->carries(active);
    if (inHand && active->window()) KWin::workspace()->raiseWindow(active->window());
    const bool activeParked = active && !inHand && !board->spread && stage->parked(active);
    KWin::EffectWindow *wanted = activate && focus && live.contains(focus) ? focus
        : activeParked ? firstLive.data() : nullptr;
    if (wanted && wanted->window()) {
        KWin::workspace()->raiseWindow(wanted->window());
        // Its dialog in use keeps the keys, unless it waits.
        const bool byDialog = active && active != wanted && stage->leadOf(active) == wanted && active->window() && !active->window()->isHidden();
        if (!byDialog) focusShownWindow(wanted->window());
    }
    if (boardSpread(key)) boardPlaceAll(key, true);
    return true;
}

QString DesktopStageController::boardKeyAt(QPointF at) const
{
    for (auto it = m_boards.cbegin(); it != m_boards.cend(); ++it) {
        const KWin::LogicalOutput *output = outputForKey(it.key());
        if (output && boardRect(output->geometry()).contains(at)) return it.key();
    }
    return QString();
}

bool DesktopStageController::boardPage(QPointF at, int direction, bool asked)
{
    const QString key = boardKeyAt(at);
    auto board = m_boards.find(key);
    auto session = m_sessions.find(key);
    if (board == m_boards.end()) return false;
    if (board->spread) return boardTurnSpread(key, direction) || true;
    if (board->filled) {
        // The Board shows again first; the next turn pages it.
        board->filled.clear();
        if (session != m_sessions.end()) (void)applyBoard(session.value(), false, nullptr);
        return true;
    }
    const double was = board->view.offset();
    const bool moved = direction > 0 ? board->view.next(board->layout) : board->view.previous(board->layout);
    qInfo() << "Kadunce" << Revision << "Board on" << key << (direction > 0 ? "next" : "previous") << "screenful:"
            << (moved ? "pages from" : "stays at") << was << (moved ? "to" : "") << (moved ? board->view.offset() : was);
    if (moved && session != m_sessions.end()) {
        if (asked) ++board->paged;
        KWin::EffectWindow *next = boardTakesOver(*board);
        (void)applyBoard(session.value(), next != nullptr, next, false);
    }
    return true;
}

bool DesktopStageController::boardUsesViews(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    return board != m_boards.cend() && !board->spread && !board->filled;
}

void DesktopStageController::boardTurned(const QString &key)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end()) return;
    ++board->paged;
}

bool DesktopStageController::boardCanPage(QPointF at, int direction) const
{
    const auto board = m_boards.constFind(boardKeyAt(at));
    if (board == m_boards.cend()) return false;
    if (board->filled) return true;
    Board::View view = board->view;
    return direction > 0 ? view.next(board->layout) : view.previous(board->layout);
}

int DesktopStageController::boardGutterSide(QPointF at) const
{
    const QString key = boardKeyAt(at);
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend() || board->spread) return 0;
    const QRectF area = board->layout.area();
    if (at.y() < area.top() || at.y() > area.bottom()) return 0;
    const auto all = board->layout.rects();
    double left = std::numeric_limits<double>::max();
    double right = std::numeric_limits<double>::lowest();
    for (Board::NodeId column : board->layout.columns()) {
        const QRectF place = all.value(column);
        if (!board->view.fullyShown(board->layout, place)) continue;
        const QRectF onScreen = board->view.toScreen(place);
        left = std::min(left, onScreen.left());
        right = std::max(right, onScreen.right());
    }
    if (left > right) return 0;
    return at.x() < left ? -1 : at.x() > right ? 1 : 0;
}

void DesktopStageController::boardReveal(KWin::EffectWindow *window, bool handedBack)
{
    if (!window) return;
    const auto id = m_boardIds.constFind(window);
    if (id == m_boardIds.cend()) return;
    for (auto board = m_boards.begin(); board != m_boards.end(); ++board) {
        if (!board->windows.contains(*id)) continue;
        if (KWin::EffectWindow *front = boardFrontOf(window)) {
            // One waiting behind a Stack's front, called, comes forward. KWin
            // choosing it by itself gives the front the keys instead.
            if (handedBack) QTimer::singleShot(0, m_host->boardStage(), [front = QPointer<KWin::EffectWindow>(front)] {
                if (front && !front->isDeleted()) KWin::effects->activateWindow(front);
            });
            else (void)boardCallForward(window);
            if (handedBack || !board->spread) return;
        }
        if (board->spread) {
            if (handedBack) return;
            // Chosen from the dock or Alt+Tab, it is what Spread closes on.
            // Told apart next turn, once a window closing has said so.
            QTimer::singleShot(0, &m_settleTimer, [this, key = board.key(), chosen = QPointer<KWin::EffectWindow>(window)] {
                const auto now = m_boards.constFind(key);
                if (!chosen || now == m_boards.cend() || !now->spread || now->pulled < 1.0 || chosen == now->inUse
                    || (now->lost.isValid() && now->lost.elapsed() < 600) || m_host->boardStage()->leadOf(KWin::effects->activeWindow()) != chosen) return;
                qInfo() << "Kadunce" << Revision << "Board on" << key << "leaves Spread for" << logNameOf(chosen) << "called";
                (void)boardCloseSpread(key, chosen);
            });
            return;
        }
        const bool uncovers = board->filled && board->filled != window;
        const bool pages = board->view.reveal(board->layout, *id);
        if (!pages && !uncovers) return;
        if (pages)
            qInfo() << "Kadunce" << Revision << "Board on" << board.key() << "pages to" << logNameOf(window)
                    << "in use, offset" << board->view.offset();
        auto session = m_sessions.find(board.key());
        if (session != m_sessions.end()) (void)applyBoard(session.value(), false, nullptr, !pages);
        return;
    }
}

void DesktopStageController::boardRemember(const QString &key, KWin::EffectWindow *window)
{
    auto board = m_boards.find(key);
    const auto id = m_boardIds.constFind(window);
    if (board == m_boards.end() || id == m_boardIds.cend()) return;
    KWin::EffectWindow *front = boardFrontOf(window);
    const QList<KWin::EffectWindow *> behind = boardBehind(window);
    if (front || !behind.isEmpty()) {
        m_boardAddresses.insert(window, BoardAddress{boardId(front ? front : behind.first()), Board::Side::Right, 0.5, true});
        return;
    }
    if (boardPutAway(*board, key, window, *id)) return;
    const Board::Layout &layout = board->layout;
    const Board::NodeId place = layout.placeOf(*id);
    if (place == Board::NoNode || !layout.node(place)) return;
    const Board::NodeId parent = layout.node(place)->parent;
    // The neighbour it was split from shares its nest; the window stood on
    // the far side of it from where the neighbour lies.
    struct Look { Board::Side toward; Board::Side standing; };
    for (const Look look : {Look{Board::Side::Left, Board::Side::Right}, Look{Board::Side::Right, Board::Side::Left},
                            Look{Board::Side::Above, Board::Side::Below}, Look{Board::Side::Below, Board::Side::Above}}) {
        const Board::WindowId other = layout.neighbour(*id, look.toward);
        const Board::NodeId otherPlace = layout.placeOf(other);
        if (other == Board::NoWindow || !layout.node(otherPlace) || layout.node(otherPlace)->parent != parent) continue;
        const QRectF mine = layout.rectOf(place);
        const QRectF theirs = layout.rectOf(otherPlace);
        const bool across = Board::axisOf(look.toward) == Board::Axis::Across;
        const double a = across ? mine.width() : mine.height();
        const double b = across ? theirs.width() : theirs.height();
        BoardAddress address{other, look.standing, a + b > 0.0 ? a / (a + b) : 0.5};
        m_boardAddresses.insert(window, address);
        qInfo() << "Kadunce" << Revision << "Board on" << key << "keeps the address of" << logNameOf(window) << ":"
                << int(address.side) << "of" << logNameOf(board->windows.value(other)) << "share" << address.share;
        return;
    }
    m_boardAddresses.remove(window);
}

bool DesktopStageController::boardReturn(BoardOnDisplay &board, KWin::EffectWindow *window, const Board::Arrival &coming,
                                         const std::optional<Board::Books> &before)
{
    const Board::WindowId id = coming.window;
    const auto found = m_boardAddresses.constFind(window);
    if (found == m_boardAddresses.cend()) return false;
    const BoardAddress address = *found;
    m_boardAddresses.erase(found);
    Board::Layout &layout = board.layout;
    if (address.stacked) {
        KWin::EffectWindow *mate = board.windows.value(address.beside);
        KWin::EffectWindow *front = mate ? boardFrontOf(mate) : nullptr;
        return mate && boardJoinFrom(board, before, coming, boardId(front ? front : mate));
    }
    const Board::NodeId beside = layout.placeOf(address.beside);
    if (beside == Board::NoNode || !layout.move(id, beside, address.side)) return false;
    // Its old share of the two, by the line between them.
    const Board::NodeId place = layout.placeOf(id);
    const Board::NodeId other = layout.placeOf(address.beside);
    const Board::NodeId parent = layout.node(place) ? layout.node(place)->parent : Board::NoNode;
    for (const Board::Divider &divider : layout.dividers()) {
        const Board::Node *nest = layout.node(divider.nest);
        if (divider.nest != parent || !nest) continue;
        const Board::NodeId first = nest->children.value(divider.after);
        const Board::NodeId second = nest->children.value(divider.after + 1);
        if (!((first == place && second == other) || (first == other && second == place))) continue;
        const QRectF a = layout.rectOf(first);
        const QRectF b = layout.rectOf(second);
        const bool across = divider.axis == Board::Axis::Across;
        const double start = across ? a.left() : a.top();
        const double total = across ? b.right() - a.left() : b.bottom() - a.top();
        const double firstShare = first == place ? address.share : 1.0 - address.share;
        (void)layout.drag(divider, start + firstShare * total);
        break;
    }
    qInfo() << "Kadunce" << Revision << "Board returns" << logNameOf(window) << "to its address beside"
            << logNameOf(board.windows.value(address.beside)) << "share" << address.share;
    return true;
}

DesktopStageController::BoardAim DesktopStageController::boardAim(const QString &key, KWin::EffectWindow *carried,
                                                                 QPointF at, const BoardAim &previous,
                                                                 QSizeF need) const
{
    BoardAim aim;
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend()) return aim;
    const Board::WindowId own = m_boardIds.value(carried, Board::NoWindow);
    const Board::Arrival coming{own != Board::NoWindow ? own : std::numeric_limits<Board::WindowId>::max(),
        carried ? boardNeed(*board, carried) : need, QString(), QString()};
    if (board->hand && board->spread) return boardAimInHand(*board, coming, at, previous);
    if (board->windows.isEmpty()) return boardAimFirst(*board, coming);
    if (board->layout.books()) {
        aim = boardAimBooks(*board, coming, at, previous);
        const BoardStage *stage = m_host->boardStage();
        const auto *output = outputForKey(key);
        return aim.kind == BoardAim::Kind::None && stage && output && QRectF(output->geometry()).contains(at) ? boardAimSized(*board, own, stage->carryWide()) : aim;
    }
    // Measured where things are drawn, so a place in Spread is named by the
    // same bars, as wide under the hand, as one at its own size.
    const Board::Layout &layout = board->layout;
    const QRectF whole = board->onScreen(layout.rectOf(layout.root()));
    const QRectF area = layout.area();
    // The display's top edge, a panel there included, gives it the whole
    // screen, where its application can take that.
    if (const auto *output = outputForKey(key); output && !board->spread && QRectF(output->geometry()).contains(at)
        && at.y() < area.top() && (!carried || !carried->window() || carried->window()->isMaximizable())) {
        aim.kind = BoardAim::Kind::Whole;
        aim.card = aim.named = area;
        return aim;
    }
    // The display's margin round the Board counts as its edge.
    constexpr double Margin = 24.0;
    if (!area.adjusted(-Margin, -Margin, Margin, Margin).contains(at)) return aim;
    const QPointF p(std::clamp(at.x(), area.left(), area.right()), std::clamp(at.y(), area.top(), area.bottom()));
    // The Board's own outer band: a column or row of its own at that edge.
    // Pulled back, all the room beyond an end is that end, and none is above
    // or below: a row under a whole long Board is nobody's wish.
    constexpr double Band = 28.0;
    const bool spread = board->spread.has_value();
    const QRectF shown = whole.intersected(area);
    // A row under or over them all is named from outside the Board, and only
    // while the display shows such a row whole; over them all is the top
    // edge's, but for an application that cannot fill the screen.
    const bool across = !spread && whole.width() <= area.width() + 1.0;
    struct Edge { Board::Side side; bool within; QRectF band; };
    const Edge edges[4] = {
        {Board::Side::Left, p.x() < whole.left() + (spread ? 0.0 : Band), QRectF(whole.left(), shown.top(), Band, shown.height())},
        {Board::Side::Right, p.x() > whole.right() - (spread ? 0.0 : Band), QRectF(whole.right() - Band, shown.top(), Band, shown.height())},
        {Board::Side::Above, across && at.y() < area.top(), QRectF(shown.left(), whole.top(), shown.width(), Band)},
        {Board::Side::Below, across && at.y() > area.bottom(), QRectF(shown.left(), whole.bottom() - Band, shown.width(), Band)}};
    for (const Edge &edge : edges) {
        if (!edge.within) continue;
        if (!layout.offers(coming, layout.root(), edge.side)) return aim;
        aim.kind = BoardAim::Kind::Edge;
        aim.side = edge.side;
        aim.card = shown;
        aim.named = edge.band.intersected(shown);
        return aim;
    }
    for (const Board::Slot &slot : layout.placed()) {
        const QRectF f = board->onScreen(slot.rect);
        if (!f.contains(p)) continue;
        const BentoRect pane{f.x(), f.y(), f.width(), f.height()};
        const auto place = panePlaceAt(pane, p.x(), p.y(), previous.target == slot.window ? previous.place : std::nullopt);
        if (!place || slot.window == own) return aim;
        // A side whose column cannot give every app the size it needs is not offered.
        const auto offers = [&](Board::Side side) { return layout.offers(coming, slot.place, side); };
        if ((*place == PanePlace::Left && !offers(Board::Side::Left)) || (*place == PanePlace::Right && !offers(Board::Side::Right))
            || (*place == PanePlace::Top && !offers(Board::Side::Above)) || (*place == PanePlace::Bottom && !offers(Board::Side::Below)))
            return aim;
        aim.target = slot.window;
        aim.place = place;
        aim.card = f;
        const double share = PanePlaceMiddleShare;
        const QRectF middle(f.center().x() - f.width() * share / 2, f.center().y() - f.height() * share / 2,
                            f.width() * share, f.height() * share);
        // The same bars as Connected's place map: inset from each edge.
        const double inset = 14.0, thick = 8.0;
        aim.kind = BoardAim::Kind::Beside;
        switch (*place) {
        case PanePlace::Middle: aim.kind = BoardAim::Kind::Swap; aim.named = aim.card; break;
        case PanePlace::Left: aim.side = Board::Side::Left;
            aim.named = QRectF(f.left() + inset, middle.top(), thick, middle.height()); break;
        case PanePlace::Right: aim.side = Board::Side::Right;
            aim.named = QRectF(f.right() - inset - thick, middle.top(), thick, middle.height()); break;
        case PanePlace::Top: aim.side = Board::Side::Above;
            aim.named = QRectF(middle.left(), f.top() + inset, middle.width(), thick); break;
        case PanePlace::Bottom: aim.side = Board::Side::Below;
            aim.named = QRectF(middle.left(), f.bottom() - inset - thick, middle.width(), thick); break;
        }
        if (aim.kind == BoardAim::Kind::Beside) boardAimLands(*board, coming, aim);
        return aim;
    }
    return aim;
}

void DesktopStageController::boardAimLands(const BoardOnDisplay &board, const Board::Arrival &coming, BoardAim &aim)
{
    // Beside a card too narrow to share, it opens a column at its own width
    // rather than half that card, and the view slides to show it. Pulled back
    // in Spread the row stays as it is, and the card makes the room.
    if (board.spread || (aim.side != Board::Side::Left && aim.side != Board::Side::Right)) return;
    Board::Layout after = board.layout;
    if (!after.contains(coming.window)) (void)after.add(coming);
    if (!after.moveBeside(coming.window, aim.target, aim.side)) return;
    const QRectF was = board.layout.rectOf(board.layout.placeOf(aim.target));
    const QRectF now = after.rectOf(after.placeOf(aim.target));
    const QRectF own = after.rectOf(after.placeOf(coming.window));
    if (now.width() < was.width() - 1.0 || own.height() < after.area().height() - after.gap() - 1.0) return;
    Board::View view = board.view;
    (void)view.reveal(after, coming.window);
    for (const Board::Slot &slot : after.placed()) {
        if (slot.window == coming.window) {
            aim.lands = view.toScreen(slot.rect);
            continue;
        }
        const QRectF card = board.onScreen(board.layout.rectOf(board.layout.placeOf(slot.window)));
        aim.steps.append({card, board.windows.value(slot.window), card.translated(view.toScreen(slot.rect).left() - card.left(), 0.0)});
    }
}

QList<QRectF> DesktopStageController::boardCards(const QString &key, const KWin::EffectWindow *except) const
{
    QList<QRectF> cards;
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend()) return cards;
    const Board::WindowId skip = m_boardIds.value(except, Board::NoWindow);
    for (const Board::Slot &slot : board->layout.placed())
        if (slot.window != skip) cards.append(board->onScreen(slot.rect));
    return cards;
}

bool DesktopStageController::boardSetBeside(KWin::EffectWindow *window, KWin::EffectWindow *source, Board::Side side)
{
    const QString key = boardHolding(window);
    if (key.isEmpty() || key != boardHolding(source)) return false;
    KWin::EffectWindow *front = boardFrontOf(source);
    BoardAim aim;
    aim.kind = BoardAim::Kind::Beside;
    aim.target = boardId(front ? front : source);
    aim.side = side;
    return boardDrop(key, window, aim);
}

bool DesktopStageController::boardDrop(const QString &key, KWin::EffectWindow *carried, const BoardAim &aim)
{
    auto board = m_boards.find(key);
    auto session = m_sessions.find(key);
    const auto id = m_boardIds.constFind(carried);
    if (board == m_boards.end() || session == m_sessions.end() || id == m_boardIds.cend()) return false;
    Board::Layout &layout = board->layout;
    if (aim.kind == BoardAim::Kind::Whole) {
        // By the keys, while it is held out of its Stack: it has no place yet.
        if (board->inHandOnly(*id)) return false;
        // It keeps its place on the Board, brought on screen under it.
        if (board->filled == carried) return applyBoard(session.value(), true, carried);
        (void)board->view.reveal(layout, *id);
        const bool shown = applyBoard(session.value(), true, carried);
        boardFill(carried);
        return shown;
    }
    boardUnfill(key, carried);
    // By what it needs now, as the map offered it.
    layout.update(*id, carried->caption(), boardNeed(*board, carried));
    static const char *const sides[] = {"left", "right", "top", "bottom"};
    const char *side = sides[int(aim.side)];
    // One in the hand out of its Stack comes here as any arrival does.
    const auto land = [&] {
        if (layout.contains(*id) || !layout.books()) return boardLand(layout, *id, aim);
        const Board::Layout was = layout;
        const Board::Arrival coming{*id, boardNeed(*board, carried), boardAppOf(carried), carried->caption(), boardSelfOf(carried)};
        (void)layout.add(coming, aim.target);
        const bool lands = layout.landFrom(*was.books(), coming, [&](Board::Layout &to) { return boardLand(to, *id, aim); });
        if (!lands) layout = was;
        return lands;
    };
    bool done = false;
    switch (aim.kind) {
    case BoardAim::Kind::None:
    case BoardAim::Kind::Home:
    case BoardAim::Kind::First:
    case BoardAim::Kind::Desktop:
    case BoardAim::Kind::Whole: break;
    case BoardAim::Kind::Beside:
        done = land();
        qInfo() << "Kadunce" << Revision << "Board on" << key << "sets" << logNameOf(carried) << "at the" << side << "of"
                << logNameOf(board->windows.value(aim.target)) << (done ? "" : ": refused");
        break;
    case BoardAim::Kind::Swap:
        done = layout.swap(*id, aim.target);
        qInfo() << "Kadunce" << Revision << "Board on" << key << "swaps" << logNameOf(carried) << "with"
                << logNameOf(board->windows.value(aim.target)) << "by carrying it there" << (done ? "" : ": refused");
        break;
    case BoardAim::Kind::Stack: return boardStack(carried, board->windows.value(aim.target), aim.rung.value_or(0));
    case BoardAim::Kind::Edge:
        done = layout.books() ? land() : layout.move(*id, layout.root(), aim.side);
        qInfo() << "Kadunce" << Revision << "Board on" << key << "sets" << logNameOf(carried) << "along the Board's" << side
                << "edge" << (done ? "" : ": refused");
        break;
    case BoardAim::Kind::Alone:
        done = land();
        qInfo() << "Kadunce" << Revision << "Board on" << key << "gives" << logNameOf(carried) << "a view of its own"
                << (done ? "" : ": refused");
        break;
    case BoardAim::Kind::Stand:
        done = boardLand(layout, *id, aim);
        qInfo() << "Kadunce" << Revision << "Board on" << key << "stands" << logNameOf(carried) << "in its view at" << aim.stand.x << aim.stand.y
                << "sized" << aim.stand.size << (done ? "" : ": refused");
        break;
    }
    if (!done) return false;
    if (aim.wide > 0.0 && aim.kind != BoardAim::Kind::Swap) (void)layout.widen(*id, aim.wide);
    if (board->spread) {
        // Rearranged in Spread, the Board stays pulled back.
        board->spread->selected = *id;
        boardShelve(*board, key);
        board->spread->settle(board->row());
        if (layout.books()) (void)board->spread->reveal(board->row(), *id);
        return applyBoard(session.value(), false, nullptr);
    }
    // Of two that trade places the other goes where this one was, so the view
    // stays; beside a card, it stays with that one, as the place map showed.
    if (aim.kind == BoardAim::Kind::Swap || aim.kind == BoardAim::Kind::Stand) (void)board->view.reveal(layout, *id);
    else (void)board->view.land(layout, aim.target, *id);
    return applyBoard(session.value(), true, carried);
}

bool DesktopStageController::boardHoldsActive(const KWin::EffectWindow *active) const
{
    return active && m_boardIds.contains(active);
}

bool DesktopStageController::boardSwapActive(KWin::EffectWindow *active, Board::Side side)
{
    if (!active || !m_boardIds.contains(active)) return false;
    const Board::WindowId id = m_boardIds.value(active);
    for (auto board = m_boards.begin(); board != m_boards.end(); ++board) {
        if (!board->windows.contains(id)) continue;
        const char *name = side == Board::Side::Right ? "right" : "left";
        const Board::WindowId other = board->layout.neighbour(id, side);
        if (other == Board::NoWindow) {
            // At the Board's end it goes on to the display on that side.
            const QRectF own = boardRect(outputForKey(board.key())->geometry());
            for (KWin::LogicalOutput *beyond : KWin::effects->screens()) {
                const QRectF next = boardRect(beyond->geometry());
                const bool beside = next.top() < own.bottom() && next.bottom() > own.top()
                    && std::abs(side == Board::Side::Right ? next.left() - own.right() : next.right() - own.left()) < 2.0;
                if (!beside) continue;
                qInfo() << "Kadunce" << Revision << "Board on" << board.key() << "sends" << logNameOf(active)
                        << "past its" << name << "end to" << beyond->name();
                m_host->boardStage()->sendAway(active, beyond);
                return true;
            }
        }
        if (other == Board::NoWindow || !board->layout.swap(id, other)) {
            qInfo() << "Kadunce" << Revision << "Board on" << board.key() << ":" << logNameOf(active)
                    << "has no neighbour on its" << name << "; nothing swaps";
            return true;
        }
        qInfo() << "Kadunce" << Revision << "Board on" << board.key() << "swaps" << logNameOf(active) << "with"
                << logNameOf(board->windows.value(other)) << "on its" << name;
        const QString key = board.key();
        const bool spread = board->spread.has_value();
        if (!spread) (void)board->view.reveal(board->layout, id);
        auto session = m_sessions.find(key);
        if (session != m_sessions.end()) (void)applyBoard(session.value(), !spread, active);
        // In Spread the row goes along with it.
        if (const auto now = m_boards.find(key); spread && now != m_boards.end() && now->spread && now->spread->reveal(now->row(), id))
            boardPlaceAll(key, true);
        return true;
    }
    return false;
}

bool DesktopStageController::boardStep(BoardStep step, QPointF at)
{
    switch (step) {
    case BoardStep::Back: return boardPage(at, -1);
    case BoardStep::Out: return boardPage(at, 1);
    case BoardStep::In:
    case BoardStep::Alone: {
        KWin::EffectWindow *active = KWin::effects->activeWindow();
        if (!active || !m_boardIds.contains(active)) return false;
        boardReveal(active);
        return true;
    }
    }
    return false;
}

void DesktopStageController::boardSettle(const QString &outputName)
{
    auto session = m_sessions.find(outputName);
    if (session == m_sessions.end() || !isBoardSession(*session)) return;
    (void)applyBoard(session.value(), false, nullptr, true);
}

int DesktopStageController::boardGather(const QString &outputName, const QList<KWin::EffectWindow *> &windows,
                                        KWin::EffectWindow *inUse, const std::function<bool(KWin::EffectWindow *)> &release)
{
    if (m_restoring || (m_sessions.contains(outputName) && !m_boards.contains(outputName))) return 0;
    // Each window's record is read while its owner still keeps it.
    QList<RestoreSnapshot> records;
    for (KWin::EffectWindow *window : windows) records.append(makeSnapshot(window));
    QList<RestoreSnapshot> taken;
    for (const RestoreSnapshot &record : std::as_const(records))
        if (record.valid && record.window && record.window.data() != inUse && release(record.window)) taken.append(record);
    // The window in use is given up last, once nothing is left to step in
    // front of it, and keeps its place in the order.
    const auto last = std::find_if(records.cbegin(), records.cend(), [&](const auto &record) { return inUse && record.window == inUse; });
    if (last != records.cend() && last->valid && release(inUse)) taken.append(*last);
    if (taken.isEmpty()) return 0;
    BoardOnDisplay &board = openBoard(outputName);
    Session &session = m_sessions[outputName];
    session.outputName = outputName;
    for (const RestoreSnapshot &record : std::as_const(records)) {
        const auto same = [&](const auto &saved) { return saved.window == record.window; };
        if (std::none_of(taken.cbegin(), taken.cend(), same)
            || std::any_of(session.snapshots.cbegin(), session.snapshots.cend(), same)) continue;
        session.snapshots.append(record);
    }
    for (const RestoreSnapshot &record : std::as_const(taken)) boardStandDown(record.window);
    // As an app that opens does, a window new to the Board closes Spread.
    board.spread.reset();
    board.gathering = true;
    (void)applyBoard(session, inUse != nullptr, inUse);
    const auto done = m_boards.find(outputName);
    if (done != m_boards.end()) {
        done->gathering = false;
        const Board::WindowId id = inUse ? m_boardIds.value(inUse, Board::NoWindow) : Board::NoWindow;
        const auto held = m_sessions.find(outputName);
        if (id != Board::NoWindow && held != m_sessions.end() && done->view.reveal(done->layout, id))
            (void)applyBoard(held.value(), true, inUse);
    }
    return int(taken.size());
}

void DesktopStageController::boardEmptied(const QString &key)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end()) return;
    for (auto window = board->windows.cbegin(); window != board->windows.cend(); ++window) {
        board->layout.remove(window.key());
        if (!*window) continue;
        m_boardIds.remove(*window);
        if (BoardStage *stage = m_host->boardStage()) stage->forget(*window);
    }
    board->windows.clear();
    board->behind.clear();
    board->filled.clear();
    qInfo() << "Kadunce" << Revision << "Board on" << key << "holds nothing now";
    saveBoard(key);
}

void DesktopStageController::boardDiscard(const QString &key)
{
    const auto found = m_boards.find(key);
    if (found == m_boards.end()) return;
    const auto windows = found->windows;
    m_boards.erase(found);
    for (const auto &window : windows) {
        if (!window) continue;
        m_boardIds.remove(window);
        if (BoardStage *stage = m_host->boardStage()) stage->forget(window);
    }
}

void DesktopStageController::boardFill(KWin::EffectWindow *window)
{
    BoardStage *stage = m_host->boardStage();
    if (!stage || !window) return;
    // Next turn, once it stands on this display and in use.
    QTimer::singleShot(0, &m_settleTimer, [this, guarded = QPointer<KWin::EffectWindow>(window)] {
        KWin::Window *client = guarded && !guarded->isDeleted() ? guarded->window() : nullptr;
        if (!client || boardHolding(guarded).isEmpty() || !client->isMaximizable()) return;
        qInfo() << "Kadunce" << Revision << "Board gives" << logNameOf(guarded) << "the whole screen";
        // Known to fill it from now on: its place is not asked of it again
        // while its application is still answering.
        if (auto board = m_boards.find(boardHolding(guarded)); board != m_boards.end()) board->filled = guarded;
        client->maximize(KWin::MaximizeFull);
    });
}

bool DesktopStageController::boardFills(const KWin::EffectWindow *window) const
{
    const auto board = m_boards.constFind(boardHolding(window));
    return window && board != m_boards.cend() && board->filled == window;
}

void DesktopStageController::boardUnfill(const QString &key, KWin::EffectWindow *window)
{
    const auto board = m_boards.find(key);
    if (board == m_boards.end() || !window || board->filled != window || !window->window()) return;
    board->filled.clear();
    window->window()->maximize(KWin::MaximizeRestore);
}

void DesktopStageController::boardFillChanged(KWin::EffectWindow *window)
{
    const KWin::Window *client = window && !window->isDeleted() ? window->window() : nullptr;
    const Board::WindowId id = m_boardIds.value(window, Board::NoWindow);
    if (!client || id == Board::NoWindow) return;
    for (auto board = m_boards.begin(); board != m_boards.end(); ++board) {
        if (!board->windows.contains(id)) continue;
        const auto session = m_sessions.find(board.key());
        const bool fills = client->isRequestedFullScreen() || client->requestedMaximizeMode() == KWin::MaximizeFull;
        if (session == m_sessions.end() || session->applying || (!fills && board->filled != window)) return;
        BoardStage *stage = m_host->boardStage();
        const auto opened = std::find_if(m_boardOpened.cbegin(), m_boardOpened.cend(), [&](const auto &fresh) { return fresh.first == window; });
        if (fills && stage && board->filled != window && !client->isRequestedFullScreen() && !stage->sizesItself(window)
            && opened != m_boardOpened.cend() && !opened->second.hasExpired(BoardOpeningMs)) {
            for (RestoreSnapshot &saved : session->snapshots)
                if (saved.window == window) saved.maximizeMode = client->requestedMaximizeMode();
            qInfo() << "Kadunce" << Revision << "Board keeps" << logNameOf(window) << "in its place: it opened in its saved state";
            QTimer::singleShot(0, &m_settleTimer, [this, key = board.key(), guarded = QPointer<KWin::EffectWindow>(window)] {
                boardStandDown(guarded);
                boardSettle(key);
            });
            return;
        }
        qInfo() << "Kadunce" << Revision << "Board on" << board.key() << ":" << logNameOf(window)
                << (fills ? "fills the screen over the Board" : "goes back to its place");
        board->filled = fills ? window : nullptr;
        // Told next turn, outside KWin's own change to the window.
        if (stage) QTimer::singleShot(0, &m_settleTimer, [this, key = board.key()] { boardSettle(key); });
        return;
    }
}

void DesktopStageController::boardSwitched(const QString &outputName, bool on)
{
    KWin::LogicalOutput *output = outputForKey(outputName);
    if (on) {
        // A layout there gives its windows up first; the windows already on
        // the display come onto the Board next turn (BoardGather.cpp).
        if (output && !m_sessions.contains(outputName)) (void)openBoard(outputName);
        return;
    }
    if (!m_boards.contains(outputName)) return;
    // The lid opening as the last monitor goes switches it off before it is told gone.
    if (!output) boardUnplug(outputName);
    for (auto stack = m_boards[outputName].behind.cbegin(); stack != m_boards[outputName].behind.cend(); ++stack) {
        QList<QPointer<KWin::EffectWindow>> whole = stack.value();
        whole.prepend(m_boards[outputName].windows.value(stack.key()));
        m_boardStacksLeft.append(whole);
    }
    boardDiscard(outputName);
    if (m_sessions.contains(outputName)) restoreSession(outputName);
}
}
