/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// Spread on a display whose Board switch is on: the Board itself pulled back
// (BoardSpread.h), every window at its place and shape. Only where windows
// are drawn changes; their frames stay as the display's screenful has them,
// so opening, sliding and zooming ask nothing of any app.
#include "DesktopStageInternal.h"

#include "BoardStage.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace Kadunce
{
const Board::Spread *DesktopStageController::boardSpread(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    return board != m_boards.cend() && board->spread ? &*board->spread : nullptr;
}

bool DesktopStageController::boardEmpty(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    return board == m_boards.cend() || (board->windows.isEmpty() && board->asleep.isEmpty());
}

void DesktopStageController::boardPlaceAll(const QString &key, bool travel)
{
    const auto held = m_boards.find(key);
    BoardStage *stage = m_host->boardStage();
    if (held == m_boards.end() || !stage) return;
    boardShelve(*held, key);
    boardKeepHand(*held);
    if (!held->hand) held->rungs.reset();
    const Board::WindowId inHand = held->hand ? held->hand->id : Board::NoWindow;
    const BoardOnDisplay lifted = held->hand ? boardAsShown(*held) : BoardOnDisplay{};
    const BoardOnDisplay *board = held->hand ? &lifted : &*held;
    QList<BoardDrawn> drawn;
    const bool shelved = board->spread && board->shelf;
    const auto stood = shelved && board->pulled < 1.0 ? board->layout.placed() : QList<Board::Slot>();
    QList<BoardDrawn> asleep;
    for (const Board::Slot &slot : board->row().placed()) {
        if (slot.window == inHand) continue;
        BoardDrawn next;
        next.window = board->windowOf(slot.window);
        next.spread = board->spread.has_value();
        if (!next.window) continue;
        if (!board->windows.contains(slot.window)) {
            next.screen = board->spread->cardAt(board->row(), slot.rect);
            asleep.append(next);
            continue;
        }
        // On its way into Spread it comes from where it stands on the Board.
        const auto from = std::find_if(stood.cbegin(), stood.cend(), [&](const Board::Slot &was) { return was.window == slot.window; });
        next.screen = board->onScreen(boardStanding(slot.rect, next.window),
                                      from == stood.cend() ? QPointF() : from->rect.topLeft() - slot.rect.topLeft());
        drawn.append(next);
    }
    boardFan(*board, drawn);
    if (board->spread) {
        const QList<KWin::EffectWindow *> order = KWin::effects->stackingOrder();
        for (auto stack = board->behind.cbegin(); stack != board->behind.cend(); ++stack) {
            // KWin draws them as they are stacked.
            QList<QPointer<KWin::EffectWindow>> cards = boardBars(*board, stack.key()).cards;
            cards.removeAll(nullptr);
            qsizetype above = order.size();
            const bool right = std::all_of(cards.cbegin(), cards.cend(), [&](const auto &card) {
                const qsizetype at = order.indexOf(card.data());
                return at < std::exchange(above, at);
            });
            if (!right) boardRaiseAll(cards);
        }
    }
    stage->keepAsleep(key, asleep, board->pulled);
    stage->place(drawn + asleep, travel);
}

void DesktopStageController::boardRaise(KWin::EffectWindow *front) const
{
    if (!front || !front->window()) return;
    QList<QPointer<KWin::EffectWindow>> cards{front};
    for (KWin::EffectWindow *member : boardBehind(front)) cards.append(member);
    boardRaiseAll(cards);
}

bool DesktopStageController::boardOpenSpread(const QString &key, double pulled)
{
    KWin::LogicalOutput *output = outputForKey(key);
    BoardStage *stage = m_host->boardStage();
    if (!output || !stage || !stage->isOn(output) || m_boardRail) return false;
    BoardOnDisplay &board = openBoard(key);
    boardMeasure(board.layout, output);
    const bool opening = !board.spread;
    if (opening) {
        // A dialog in use stands for its application.
        KWin::EffectWindow *active = stage->leadOf(KWin::effects->activeWindow());
        // A finger that began on the desktop beside a card gave the desktop
        // the keys. The card in view last used is in use here all the same.
        KWin::EffectWindow *here = stage->inViewOn(key);
        if (BoardStage::nothingInUse()) active = here;
        Board::Spread spread;
        spread.selected = active ? m_boardIds.value(active, Board::NoWindow) : Board::NoWindow;
        board.spread = spread;
        boardShelve(board, key);
        // Around what the display shows, wherever that stands among windows
        // minimized off the Board.
        double middle = board.view.shown(board.layout).center().x();
        for (const Board::Slot &slot : board.layout.placed()) {
            if (!board.shelf || slot.rect.right() < middle - board.layout.gap()) continue;
            middle += board.row().rectOf(board.row().placeOf(slot.window)).left() - board.layout.rectOf(slot.place).left();
            break;
        }
        spread.open(board.row(), middle);
        const QList<Board::WindowId> all = board.row().windows();
        if (!all.contains(spread.selected) && here) spread.selected = m_boardIds.value(here, Board::NoWindow);
        if (!all.contains(spread.selected)) spread.selected = all.isEmpty() ? Board::NoWindow : all.first();
        board.spread = spread;
        board.inUse = active;
        qInfo() << "Kadunce" << Revision << "Board on" << key << "is pulled back to" << spread.scale() << "for Spread with"
                << all.size() << "windows";
    }
    board.pulled = std::clamp(pulled, 0.0, 1.0);
    boardPlaceAll(key, pulled >= 1.0);
    return true;
}

bool DesktopStageController::boardCloseSpread(const QString &key, KWin::EffectWindow *chosen)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end() || !board->spread) return false;
    // One minimized is woken once Spread has closed, and takes its place back.
    const QPointer<KWin::EffectWindow> wakes = chosen && board->asleep.values().contains(chosen) ? chosen : nullptr;
    if (wakes) chosen = nullptr;
    // A card still in the hand is back in the Stack it was taken from.
    if (board->hand && board->hand->taken) boardReturnCard(key);
    if (board->taken && !board->inHandOnly(board->taken->id)) board->taken.reset();
    // Closed where it was, the one in use as it opened is in use again, unless
    // something else is by then.
    if (!chosen && !wakes && board->inUse)
        QTimer::singleShot(0, m_host->boardStage(), [this, key, was = board->inUse] {
            const auto now = m_boards.constFind(key);
            if (was && !was->isDeleted() && !was->isMinimized() && was->isOnCurrentDesktop() && now != m_boards.cend()
                && !now->spread && BoardStage::nothingInUse()) KWin::effects->activateWindow(was);
        });
    board->spread.reset();
    board->hand.reset();
    board->held.reset();
    board->rungs.reset();
    board->shelf.reset();
    board->asleep.clear();
    board->pulled = 1.0;
    if (boardFrontOf(chosen)) return boardCallForward(chosen);
    const Board::WindowId id = chosen ? m_boardIds.value(chosen, Board::NoWindow) : Board::NoWindow;
    if (id != Board::NoWindow) (void)board->view.reveal(board->layout, id);
    qInfo() << "Kadunce" << Revision << "Board on" << key << "closes Spread"
            << (chosen ? QStringLiteral("on %1").arg(logNameOf(chosen)) : QStringLiteral("where it was"));
    auto session = m_sessions.find(key);
    if (session != m_sessions.end()) (void)applyBoard(session.value(), id != Board::NoWindow, chosen, false);
    else boardPlaceAll(key, false);
    if (wakes && !wakes->isDeleted()) {
        qInfo() << "Kadunce" << Revision << "Board on" << key << "wakes" << logNameOf(wakes);
        KWin::effects->activateWindow(wakes);
    }
    return true;
}

bool DesktopStageController::boardSlideSpread(const QString &key, double distance, bool travel)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end() || !board->spread) return false;
    const double was = board->spread->centre();
    (void)board->spread->slide(board->row(), distance);
    if (travel && !board->hand) {
        board->spread->rest(board->row());
        if (std::abs(board->spread->centre() - was) > 0.01) board->spread->chooseMiddle(board->row());
    }
    if (std::abs(board->spread->centre() - was) <= 0.01) return false;
    boardPlaceAll(key, travel);
    return true;
}

double DesktopStageController::boardToRest(const QString &key, double ahead) const
{
    const auto board = m_boards.constFind(key);
    return board == m_boards.cend() || !board->spread || board->hand ? 0.0 : board->spread->toRest(board->row(), ahead);
}

bool DesktopStageController::boardTurnSpread(const QString &key, int direction)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end() || !board->spread || !board->spread->turn(board->row(), direction)) return false;
    boardPlaceAll(key, true);
    return true;
}

bool DesktopStageController::boardZoomSpread(const QString &key, double factor, QPointF about, bool travel)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end() || !board->spread || !board->spread->zoom(board->row(), factor, about)) return false;
    if (travel && !board->hand) board->spread->rest(board->row());
    boardPlaceAll(key, travel);
    return true;
}

bool DesktopStageController::boardStepSpread(const QString &key, Board::Side side)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end() || !board->spread) return false;
    const bool stepped = board->spread->step(board->row(), side);
    boardPlaceAll(key, true);
    return stepped;
}

KWin::EffectWindow *DesktopStageController::boardSpreadCloses(const QString &key)
{
    KWin::EffectWindow *chosen = boardSpreadSelected(key);
    if (chosen) m_boards[key].spread->byKeys = true;
    return chosen;
}

KWin::EffectWindow *DesktopStageController::boardSpreadWindowAt(const QString &key, QPointF at, bool behindToo) const
{
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend() || !board->spread) return nullptr;
    // On the title bar of a card behind a Stack's front, that card.
    if (behindToo)
        if (const auto bar = boardBarAt(key, at)) return bar->card;
    return board->windowOf(board->spread->at(board->row(), at));
}

KWin::EffectWindow *DesktopStageController::boardSpreadSelected(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend() || !board->spread) return nullptr;
    return board->windowOf(board->spread->selected);
}

QList<KWin::EffectWindow *> DesktopStageController::boardSpreadRow(const QString &key) const
{
    QList<KWin::EffectWindow *> row;
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend() || !board->spread) return row;
    for (const Board::WindowId id : board->row().windows())
        if (KWin::EffectWindow *window = board->windowOf(id); window && !window->isDeleted()) row.append(window);
    return row;
}

QString DesktopStageController::boardRailState(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend() || boardEmpty(key) || board->filled) return QString();
    const Board::Layout &layout = board->row();
    const QRectF area = layout.area();
    double from = board->view.offset();
    double view = area.width();
    if (board->spread) {
        from = board->spread->toBoard(layout, area.topLeft()).x() - area.left();
        view = area.width() / board->spread->scale();
    }
    QJsonArray columns, names, books, runs;
    const BoardStage *stage = m_host->boardStage();
    const auto all = layout.rects();
    for (Board::NodeId column : layout.columns()) {
        const QRectF place = all.value(column);
        columns.append(QJsonArray{std::round(place.left() - area.left()), std::round(place.width())});
        const auto front = board->windowOf(boardColumnWindow(*board, place));
        names.append(stage ? stage->railName(front) : QString());
        // Every card of it, from the top; a Stack's as they come to its front.
        QList<Board::Slot> held;
        for (const Board::Slot &slot : layout.placed())
            if (place.contains(slot.rect.center())) held.append(slot);
        std::sort(held.begin(), held.end(), [](const Board::Slot &one, const Board::Slot &other) { return one.rect.top() < other.rect.top(); });
        QJsonArray cards;
        for (const Board::Slot &slot : std::as_const(held)) {
            QList<QPointer<KWin::EffectWindow>> stack = board->behind.value(slot.window);
            stack.prepend(board->windowOf(slot.window));
            for (const auto &card : std::as_const(stack)) cards.append(stage ? stage->railName(card) : QString());
        }
        books.append(cards);
    }
    // How many columns follow one another before the row starts anew: within
    // those the view turns by one.
    if (const Board::Books *books = layout.books())
        for (const Board::BookView &run : books->views()) runs.append(int(run.books.size()));
    return QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("columns"), columns}, {QStringLiteral("names"), names}, {QStringLiteral("books"), books}, {QStringLiteral("runs"), runs},
        {QStringLiteral("width"), std::round(layout.bounds().width())}, {QStringLiteral("view"), std::round(view)},
        {QStringLiteral("offset"), std::round(from)}, {QStringLiteral("spread"), board->spread.has_value()},
        {QStringLiteral("paged"), board->paged}})
        .toJson(QJsonDocument::Compact));
}

KWin::EffectWindow *DesktopStageController::boardTakesOver(const BoardOnDisplay &board) const
{
    const KWin::EffectWindow *active = KWin::effects->activeWindow();
    if (const BoardStage *stage = m_host->boardStage(); active && stage && stage->carries(active)) return nullptr;
    const Board::WindowId inUse = m_boardIds.value(active, Board::NoWindow);
    const auto whole = [&](Board::WindowId id) {
        return board.view.fullyShown(board.layout, board.layout.rectOf(board.layout.placeOf(id)));
    };
    if (!board.windows.contains(inUse) || whole(inUse)) return nullptr;
    const double middle = board.layout.area().center().x();
    double nearest = std::numeric_limits<double>::max();
    KWin::EffectWindow *next = nullptr;
    for (const Board::WindowId id : board.layout.windows()) {
        KWin::EffectWindow *window = board.windows.value(id).data();
        if (!window || !whole(id)) continue;
        const double away = std::abs(board.view.toScreen(board.layout.rectOf(board.layout.placeOf(id))).center().x() - middle);
        if (away >= nearest) continue;
        nearest = away;
        next = window;
    }
    return next;
}

void DesktopStageController::boardPutBack(const QString &key, KWin::EffectWindow *carried, double offset, bool cancelled)
{
    auto board = m_boards.find(key);
    auto session = m_sessions.find(key);
    if (board == m_boards.end() || session == m_sessions.end() || board->spread || board->filled) {
        if (board != m_boards.end() && board->spread) board->spread->follow(board->row());
        boardPlaceAll(key, true);
        return;
    }
    const Board::NodeId place = board->layout.placeOf(m_boardIds.value(carried, Board::NoWindow));
    // Another window used meanwhile, one that arrived say, keeps the view.
    if (carried != KWin::effects->activeWindow() || place == Board::NoNode) {
        KWin::EffectWindow *next = boardTakesOver(*board);
        (void)applyBoard(session.value(), next != nullptr, next, false);
        return;
    }
    if (cancelled || !board->view.fullyShown(board->layout, board->layout.rectOf(place))) {
        const double was = board->view.offset();
        board->view.setOffset(board->layout, offset);
        (void)board->view.reveal(board->layout, board->layout.rectOf(place));
        if (board->view.offset() != was)
            qInfo() << "Kadunce" << Revision << "Board on" << key << "goes back to where the carry began, offset" << board->view.offset();
    }
    (void)applyBoard(session.value(), true, carried, false);
}

double DesktopStageController::boardOffsetBeside(const QString &key, double offset, int side) const
{
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend()) return offset;
    Board::View view = board->view;
    view.setOffset(board->layout, offset);
    (void)(side > 0 ? view.next(board->layout) : view.previous(board->layout));
    return view.offset();
}

double DesktopStageController::boardOffset(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    return board == m_boards.cend() ? 0.0 : board->view.offset();
}

bool DesktopStageController::boardSlideTo(const QString &key, double offset, bool rest)
{
    auto board = m_boards.find(key);
    auto session = m_sessions.find(key);
    if (board == m_boards.end() || session == m_sessions.end() || !std::isfinite(offset)) return false;
    if (board->spread) {
        const double from = board->spread->toBoard(board->row(), board->layout.area().topLeft()).x() - board->layout.area().left();
        return boardSlideSpread(key, (from - offset) * board->spread->scale(), rest);
    }
    board->filled.clear();
    if (rest) {
        const QList<double> places = board->view.restingPlaces(board->layout);
        offset = *std::min_element(places.cbegin(), places.cend(),
            [offset](double a, double b) { return std::abs(a - offset) < std::abs(b - offset); });
    }
    board->view.setOffset(board->layout, offset);
    KWin::EffectWindow *next = rest ? boardTakesOver(*board) : nullptr;
    m_boardUnderFinger = !rest;
    const auto lifted = qScopeGuard([this] { m_boardUnderFinger = false; });
    if (!applyBoard(session.value(), next != nullptr, next, false)) return false;
    // Under a finger it is there already, with nothing left to travel.
    if (!rest) boardPlaceAll(key, false);
    return true;
}

Board::WindowId DesktopStageController::boardColumnWindow(const BoardOnDisplay &board, const QRectF &place) const
{
    const auto within = [&](Board::WindowId id) {
        return id != Board::NoWindow && board.windowOf(id)
            && place.contains(board.row().rectOf(board.row().placeOf(id)).center());
    };
    // The window in use, where it stands there, or the topmost.
    Board::WindowId chosen = m_boardIds.value(KWin::effects->activeWindow(), Board::NoWindow);
    if (within(chosen)) return chosen;
    chosen = Board::NoWindow;
    double top = std::numeric_limits<double>::max();
    for (const Board::WindowId id : board.row().windows()) {
        const double at = board.row().rectOf(board.row().placeOf(id)).top();
        if (!within(id) || at >= top) continue;
        top = at;
        chosen = id;
    }
    return chosen;
}

bool DesktopStageController::boardGoToColumn(const QString &key, int column)
{
    auto board = m_boards.find(key);
    auto session = m_sessions.find(key);
    if (board == m_boards.end() || session == m_sessions.end()) return false;
    const QList<Board::NodeId> columns = board->row().columns();
    if (column < 0 || column >= columns.size()) return false;
    const QRectF place = board->row().rects().value(columns.at(column));
    if (board->spread) {
        const Board::Layout &layout = board->row();
        const double middle = board->spread->toBoard(layout, layout.area().center()).x();
        return boardSlideSpread(key, (middle - place.center().x()) * board->spread->scale(), true);
    }
    const Board::WindowId chosen = boardColumnWindow(*board, place);
    if (chosen == Board::NoWindow) return false;
    (void)board->view.reveal(board->layout, place);
    return applyBoard(session.value(), true, board->windows.value(chosen), false);
}
}
