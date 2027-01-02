/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// A Board whose views are always whole (BoardBooks.h), on its display: the
// places it names under a carried window, and what it keeps of one minimized.
#include "DesktopStageInternal.h"

#include "BoardStage.h"
#include "PanePlaces.h"
#include "WheelWidth.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QTimer>
#include <array>

namespace Kadunce
{
// How near the display's side a hand is at that edge.
constexpr double SideBand = 28.0;

bool DesktopStageController::boardEverywhere() const
{
    const BoardStage *stage = m_host->boardStage();
    return stage && stage->everywhere();
}

bool DesktopStageController::boardWholeViews()
{
    const KSharedConfigPtr config = KSharedConfig::openConfig(QStringLiteral("kaduncerc"));
    return BoardStage::always(*config) || config->group(QStringLiteral("Board")).readEntry("WholeViews", true);
}

bool DesktopStageController::boardPutAway(BoardOnDisplay &board, const QString &key, KWin::EffectWindow *window, Board::WindowId id)
{
    if (!board.layout.books()) return false;
    m_boardAddresses.remove(window);
    if (!board.layout.contains(id)) return true;
    board.layout.putAway(id);
    m_boardAway.insert(window, BoardAway{window, id, key});
    qInfo() << "Kadunce" << Revision << "Board on" << key << "keeps the side and width of" << logNameOf(window);
    return true;
}

bool DesktopStageController::boardSendAway(BoardOnDisplay &board, const QString &key, Board::WindowId id, bool keeps)
{
    // A Stack goes whole and comes back as an arrival does.
    KWin::EffectWindow *window = board.windows.value(id);
    if (!boardEverywhere() || !board.layout.books() || !board.layout.contains(id) || board.behind.contains(id) || !window || window->isDeleted()
        || window->isMinimized() || !window->screen() || (!keeps && outputKey(window->screen()) == key) || !outputForKey(key)) return false;
    board.windows.remove(id);
    board.layout.putAway(id);
    m_boardHomes.insert({window, key}, BoardAway{window, id, key});
    qInfo() << "Kadunce" << Revision << "Board on" << key << "keeps the side and width of" << logNameOf(window)
            << "gone to" << (keeps ? QStringLiteral("another workspace") : outputKey(window->screen()));
    return true;
}

void DesktopStageController::boardComeHome(const BoardOnDisplay &board, const QString &key, KWin::EffectWindow *window)
{
    const auto home = m_boardHomes.constFind({window, key});
    if (home == m_boardHomes.cend() || home->window != window
        || board.windows.contains(m_boardIds.value(window, Board::NoWindow))) return;
    m_boardIds.insert(window, home->id);
    m_boardHomes.erase(home);
}

void DesktopStageController::boardHomeGoesTo(const QString &key, KWin::EffectWindow *member, KWin::EffectWindow *front)
{
    const auto home = m_boardHomes.constFind({member, key});
    if (member == front || home == m_boardHomes.cend() || m_boardHomes.contains({front, key})) return;
    const Board::WindowId id = home->id;
    m_boardHomes.erase(home);
    m_boardHomes.insert({front, key}, BoardAway{front, id, key});
}

void DesktopStageController::boardNeedGrew(KWin::EffectWindow *window)
{
    const KWin::Window *client = window && !window->isDeleted() ? window->window() : nullptr;
    const Board::WindowId id = m_boardIds.value(window, Board::NoWindow);
    if (!client || id == Board::NoWindow) return;
    for (auto board = m_boards.cbegin(); board != m_boards.cend(); ++board) {
        const Board::Node *place = board->windows.contains(id) ? board->layout.node(board->layout.placeOf(id)) : nullptr;
        if (!place) continue;
        const QSizeF least(client->minSize());
        if (!board->layout.books() || (least.width() <= place->minimum.width() && least.height() <= place->minimum.height())) return;
        qInfo() << "Kadunce" << Revision << "Board on" << board.key() << ":" << logNameOf(window) << "now needs" << least;
        if (m_host->boardStage()) QTimer::singleShot(0, &m_settleTimer, [this, key = board.key()] { boardSettle(key); });
        return;
    }
}

void DesktopStageController::boardForgetAway()
{
    const auto closed = [this](const auto &entry) {
        const BoardAway &away = entry.value();
        if (away.window && !away.window->isDeleted()) return false;
        if (auto board = m_boards.find(away.key); board != m_boards.end()) {
            board->layout.forgetAway(away.id);
            if (board->kept) board->kept->forgetAway(away.id);
        }
        return true;
    };
    m_boardAway.removeIf(closed);
    m_boardHomes.removeIf(closed);
}

bool DesktopStageController::boardLand(Board::Layout &layout, Board::WindowId id, const BoardAim &aim)
{
    switch (aim.kind) {
    case BoardAim::Kind::Beside: return layout.moveBeside(id, aim.target, aim.side);
    case BoardAim::Kind::Edge: return layout.moveToEdge(id, aim.target, aim.side);
    case BoardAim::Kind::Alone: return layout.moveAlone(id, aim.target, aim.side);
    case BoardAim::Kind::Stand: return layout.standAlone(id, aim.stand);
    default: return false;
    }
}

bool DesktopStageController::boardCanHold(const QString &key, const KWin::EffectWindow *window)
{
    // On a workspace not used yet the display has no Board so far. One is
    // measured as it is laid out, so one that holds nothing has not been yet,
    // or was before its display or a panel there changed.
    KWin::LogicalOutput *output = outputForKey(key);
    if (const BoardStage *stage = m_host->boardStage(); output && stage && stage->isOn(output)) (void)openBoard(key);
    const auto board = m_boards.find(key);
    if (output && board != m_boards.end() && board->windows.isEmpty())
        boardMeasure(board->layout, output);
    return !boardEverywhere() || board == m_boards.end() || !board->layout.books() || board->layout.books()->canHold(boardNeed(*board, window));
}

int DesktopStageController::boardBooksAt(QPointF at) const
{
    const auto board = m_boards.constFind(boardKeyAt(at));
    if (board == m_boards.cend() || !board->layout.books()) return 0;
    // In Spread those minimized stand in the row too.
    int books = board->spread ? int(board->sleepers.size()) : 0;
    for (const auto &view : board->layout.books()->views()) books += int(view.books.size());
    return books;
}

DesktopStageController::BoardAim DesktopStageController::boardAimBooks(const BoardOnDisplay &board, const Board::Arrival &coming,
                                                                       QPointF at, const BoardAim &previous) const
{
    BoardAim aim;
    const Board::Layout &layout = board.layout;
    const QRectF area = layout.area();
    const BoardStage *stage = m_host->boardStage();
    const double wide = aim.wide = stage ? stage->carryWide() : 0.0;
    // The display's margin round the Board counts as its edge.
    constexpr double Margin = 40.0;
    constexpr double Band = SideBand;
    if (!area.adjusted(-Margin, -Margin, Margin, Margin).contains(at)) return aim;
    const QPointF p(std::clamp(at.x(), area.left(), area.right()), std::clamp(at.y(), area.top(), area.bottom()));
    // An app too big for this display is not offered a place on it.
    if (boardEverywhere() && !layout.contains(coming.window) && !layout.books()->canHold(coming.minimum)) return aim;
    const bool spread = board.spread.has_value();
    // Whom an edge is an edge of: the outermost in view, or pulled back, of
    // the whole Board.
    Board::WindowId first = Board::NoWindow, last = Board::NoWindow;
    QRectF whole;
    for (const Board::Slot &slot : layout.placed()) {
        const bool shows = spread || board.view.fullyShown(layout, slot.rect);
        if (shows) whole |= board.onScreen(slot.rect);
        if (!shows || slot.window == coming.window) continue;
        if (first == Board::NoWindow) first = slot.window;
        last = slot.window;
    }
    // The only one in view: a side edge pairs it with the view beside its own.
    const bool lone = first == Board::NoWindow;
    if (lone && !spread && layout.books()->sizesAlone() && layout.contains(coming.window) && layout.sharesView(coming.window) == Board::NoWindow
        && board.view.fullyShown(layout, layout.rectOf(layout.placeOf(coming.window))) && !keepsOneSize(board.windowOf(coming.window)))
        return at.y() < area.top() && at.x() >= area.left() + SideBand && at.x() <= area.right() - SideBand ? aim : boardAimStands(board, coming, p, wide);
    if (lone && (!boardEverywhere() || spread || !layout.contains(coming.window))) return aim;
    const double left = spread ? whole.left() : area.left() + Band;
    const double right = spread ? whole.right() : area.right() - Band;
    const bool above = !spread && at.y() < area.top();
    // At a side edge, or at that side of a window in a view that holds no more:
    // the view's own edge is lit.
    const auto edge = [&](Board::WindowId target, Board::Side side) {
        BoardAim found;
        found.kind = BoardAim::Kind::Edge;
        found.wide = wide;
        found.target = target;
        found.side = side;
        const auto place = layout.books()->find(target);
        for (const Board::Slot &slot : layout.placed())
            if (place && layout.viewOf(slot.window) == place->view) found.card |= board.onScreen(slot.rect);
        found.card = lone ? area : found.card.intersected(area);
        found.named = side == Board::Side::Left ? QRectF(found.card.left(), found.card.top(), Band, found.card.height())
                                                : QRectF(found.card.right() - Band, found.card.top(), Band, found.card.height());
        return boardAimLandsBooks(board, coming, found) ? found : BoardAim{};
    };
    if (lone) {
        if (above || (p.x() >= left && p.x() <= right)) return aim;
        const Board::Side side = p.x() < left ? Board::Side::Left : Board::Side::Right;
        const qsizetype own = layout.viewOf(coming.window);
        // At the right edge it stands right of the view before it, else right
        // of the one after; at the left the other way round. Only where the
        // two then share a view.
        for (const qsizetype beside : side == Board::Side::Right ? std::array{own - 1, own + 1} : std::array{own + 1, own - 1}) {
            // The one next to it: the last of those before it, or the first of
            // those after.
            Board::WindowId target = Board::NoWindow;
            for (const Board::Slot &slot : layout.placed())
                if (slot.window != coming.window && layout.viewOf(slot.window) == beside && (beside < own || target == Board::NoWindow)) target = slot.window;
            if (target == Board::NoWindow) continue;
            const BoardAim pair = edge(target, side);
            if (!pair.lands.isEmpty()) return pair;
        }
        return aim;
    }
    if (above) {
        aim.kind = BoardAim::Kind::Alone;
        aim.side = Board::Side::Right;
        aim.target = last;
        aim.card = whole.intersected(area);
        const double inset = layout.gap() / 2.0;
        aim.named = area.adjusted(inset, inset, -inset, -inset);
        if (!boardAimLandsBooks(board, coming, aim)) return {};
        if (wide > 0.0) aim.named.adjust(area.width() * (1.0 - wide) / 2.0, 0.0, -area.width() * (1.0 - wide) / 2.0, 0.0);
        return aim;
    }
    if (p.x() < left) return edge(first, Board::Side::Left);
    if (p.x() > right) return edge(last, Board::Side::Right);
    for (const Board::Slot &slot : layout.placed()) {
        const QRectF f = board.onScreen(slot.rect);
        if (!f.contains(p)) continue;
        const auto place = panePlaceAt(BentoRect{f.x(), f.y(), f.width(), f.height()}, p.x(), p.y(),
                                       previous.target == slot.window ? previous.place : std::nullopt);
        if (!place || slot.window == coming.window) return aim;
        aim.target = slot.window;
        aim.place = place;
        aim.card = aim.named = f;
        aim.kind = *place == PanePlace::Middle ? BoardAim::Kind::Swap : BoardAim::Kind::Beside;
        aim.side = *place == PanePlace::Left ? Board::Side::Left : *place == PanePlace::Top ? Board::Side::Above
            : *place == PanePlace::Bottom ? Board::Side::Below : Board::Side::Right;
        if (aim.kind == BoardAim::Kind::Swap || boardAimLandsBooks(board, coming, aim)) return aim;
        // Too low above or below, it goes beside, on the nearer side.
        if (aim.side == Board::Side::Above || aim.side == Board::Side::Below) {
            aim.side = p.x() < f.center().x() ? Board::Side::Left : Board::Side::Right;
            if (boardAimLandsBooks(board, coming, aim)) return aim;
        }
        // A view with no room for another book gives it a view of its own on
        // that side.
        BoardAim own = edge(slot.window, aim.side);
        if (own.kind != BoardAim::Kind::None) own.place = place;
        return own;
    }
    // In the room beside one that stands alone in its view, that side of it.
    if (!spread && first == last && layout.contains(first) && layout.sharesView(first) == Board::NoWindow)
        return edge(first, p.x() < board.onScreen(layout.rectOf(layout.placeOf(first))).center().x() ? Board::Side::Left : Board::Side::Right);
    return aim;
}

std::optional<DesktopStageController::BoardWidth> DesktopStageController::boardWidthOf(const QString &key, const KWin::EffectWindow *window) const
{
    const auto board = m_boards.constFind(key);
    Board::WindowId id = m_boardIds.value(window, Board::NoWindow);
    // Out of its Stack in the hand, it is as wide as the place it left.
    if (board != m_boards.cend() && board->inHandOnly(id)) id = board->taken->onto;
    if (board == m_boards.cend() || board->spread || board->filled || !board->layout.books() || !board->layout.books()->canWiden(id)) return std::nullopt;
    const double across = board->layout.area().width();
    const bool alone = board->layout.sharesView(id) == Board::NoWindow;
    if (alone && keepsOneSize(window)) return std::nullopt;
    BoardWidth width;
    width.across = across;
    width.gap = board->layout.gap();
    width.share = board->layout.rectOf(board->layout.placeOf(id)).width() / across;
    width.least = std::min(1.0, (boardNeed(*board, window).width() + width.gap) / across);
    width.most = board->layout.books()->isLone(board->layout.viewOf(id)) ? 1.0 : 1.0 - WheelWidthLeast;
    return width;
}

std::optional<DesktopStageController::BoardWidth> DesktopStageController::boardGuestWidth(const QString &key, KWin::EffectWindow *window, const BoardAim &aim) const
{
    using Kind = BoardAim::Kind;
    const auto board = m_boards.constFind(key);
    if (!window || board == m_boards.cend() || board->spread || board->filled || !board->layout.books()) return std::nullopt;
    const bool alone = aim.kind == Kind::First || aim.kind == Kind::Alone;
    if (alone ? !board->layout.books()->sizesAlone() || keepsOneSize(window) : aim.kind != Kind::Beside && aim.kind != Kind::Edge && aim.kind != Kind::Home) return std::nullopt;
    const double across = board->layout.area().width();
    if (across <= 0.0) return std::nullopt;
    BoardWidth width;
    width.across = across;
    width.gap = board->layout.gap();
    const QRectF &stands = aim.lands.isEmpty() ? aim.named : aim.lands;
    width.share = alone || !aim.lands.isEmpty() ? std::min(1.0, (stands.width() + width.gap) / across) : 0.5;
    width.least = std::min(1.0, (boardNeed(*board, window).width() + width.gap) / across);
    width.most = alone ? 1.0 : 1.0 - WheelWidthLeast;
    return width;
}

bool DesktopStageController::boardWiden(const QString &key, const KWin::EffectWindow *window, double share)
{
    const auto board = m_boards.find(key);
    return board != m_boards.end() && board->layout.widen(m_boardIds.value(window, Board::NoWindow), share);
}

DesktopStageController::BoardAim DesktopStageController::boardAimStands(const BoardOnDisplay &board, const Board::Arrival &coming,
                                                                        QPointF at, double wide)
{
    // At a side edge it takes that half, and near the end of that edge that
    // quarter. From either, let go in the open beside it, it fills the view.
    constexpr double Corner = 0.12;
    const QRectF area = board.layout.area();
    const bool left = at.x() < area.left() + SideBand, right = at.x() > area.right() - SideBand;
    const Board::Stand now = board.layout.books()->stand(board.layout.viewOf(coming.window));
    const bool aside = now.x != 0.5 && now.size.width() < 1.0;
    BoardAim aim;
    if (left || right) {
        const bool top = at.y() < area.top() + Corner * area.height(), bottom = at.y() > area.bottom() - Corner * area.height();
        aim.stand = Board::Stand{QSizeF(0.5, top || bottom ? 0.5 : 1.0), right ? 1.0 : 0.0, top ? 0.0 : bottom ? 1.0 : 0.5};
        aim.side = right ? Board::Side::Right : Board::Side::Left;
    } else if (!aside || wide > 0.0 || board.onScreen(board.layout.rectOf(board.layout.placeOf(coming.window))).contains(at)) {
        return {};
    }
    Board::Layout after = board.layout;
    after.update(coming.window, QString(), coming.minimum);
    if (!after.standAlone(coming.window, aim.stand)) return {};
    if (wide > 0.0) (void)after.widen(coming.window, wide);
    aim.wide = wide;
    aim.kind = BoardAim::Kind::Stand;
    aim.target = coming.window;
    for (const Board::Slot &slot : after.placed())
        if (slot.window == coming.window) aim.card = aim.named = aim.lands = board.onScreen(slot.rect);
    return aim;
}

bool DesktopStageController::boardStepAlone(KWin::EffectWindow *window, Board::Side side)
{
    const QString key = boardHolding(window);
    const auto board = m_boards.find(key);
    const auto session = m_sessions.find(key);
    if (board == m_boards.end() || session == m_sessions.end() || board->spread || board->filled || keepsOneSize(window)
        || !board->layout.books() || !board->layout.books()->sizesAlone()) return false;
    const Board::WindowId id = m_boardIds.value(window, Board::NoWindow);
    board->layout.update(id, window->caption(), boardNeed(*board, window));
    // With all of its view already, up is no further: not the bare screen.
    if (!board->layout.stepAlone(id, side)) return side == Board::Side::Above && board->layout.sharesView(id) == Board::NoWindow;
    qInfo() << "Kadunce" << Revision << "Board on" << key << "takes" << logNameOf(window) << "a step in its view, to"
            << board->layout.rectOf(board->layout.placeOf(id));
    (void)board->view.reveal(board->layout, id);
    return applyBoard(session.value(), true, window);
}

bool DesktopStageController::boardAimLandsBooks(const BoardOnDisplay &board, const Board::Arrival &coming, BoardAim &aim)
{
    // What the Board would be, tried on a copy: whether the drop is taken, and
    // while the same view would show it, where everything in it would stand.
    Board::Layout after = board.layout;
    const Board::Books before = *after.books();
    (void)after.add(coming, aim.target);
    after.update(coming.window, QString(), coming.minimum);
    if (!after.landFrom(before, coming, [&](Board::Layout &layout) { return boardLand(layout, coming.window, aim); })) return false;
    if (aim.wide > 0.0 && aim.kind != BoardAim::Kind::Swap) (void)after.widen(coming.window, aim.wide);
    if (aim.kind != BoardAim::Kind::Alone) boardAimShows(board, after, coming.window, aim);
    return true;
}

DesktopStageController::BoardAim DesktopStageController::boardAimFirst(const BoardOnDisplay &board, const Board::Arrival &coming) const
{
    // It goes there wherever on the display it is let go.
    BoardAim aim;
    Board::Layout after = board.layout;
    if (after.area().isEmpty() || (boardEverywhere() && after.books() && !after.books()->canHold(coming.minimum))) return aim;
    (void)after.add(coming, Board::NoWindow);
    const BoardStage *stage = m_host->boardStage();
    if (const double wide = stage ? stage->carryWide() : 0.0; wide > 0.0 && after.widen(coming.window, wide)) aim.wide = wide;
    aim.kind = BoardAim::Kind::First;
    aim.card = aim.named = board.onScreen(after.rectOf(after.placeOf(coming.window)));
    return aim;
}

DesktopStageController::BoardAim DesktopStageController::boardAimSized(const BoardOnDisplay &board, Board::WindowId window, double wide)
{
    BoardAim aim;
    Board::Layout after = board.layout;
    if (wide <= 0.0 || board.spread || !after.contains(window) || !after.widen(window, wide)) return aim;
    const Board::WindowId mate = board.layout.sharesView(window);
    aim.wide = wide;
    aim.target = mate != Board::NoWindow ? mate : window;
    boardAimShows(board, after, window, aim);
    if (aim.lands.isEmpty()) return {};
    aim.kind = BoardAim::Kind::Home;
    aim.card = aim.named = aim.lands;
    return aim;
}

DesktopStageController::BoardAim DesktopStageController::boardAimHome(const QString &key, const KWin::EffectWindow *window) const
{
    BoardAim aim;
    const auto board = m_boards.constFind(key);
    const auto home = m_boardHomes.constFind({window, key});
    if (board == m_boards.cend() || home == m_boardHomes.cend() || home->window != window || board->spread
        || !board->layout.books() || !board->layout.books()->isAway(home->id)) return aim;
    Board::Layout after = board->layout;
    (void)after.add({home->id, boardNeed(*board, window), QString(), QString()}, Board::NoWindow);
    const BoardStage *stage = m_host->boardStage();
    const double asked = stage ? stage->carryWide() : 0.0;
    const double wide = asked > 0.0 && after.widen(home->id, asked) ? asked : 0.0;
    for (const Board::Slot &slot : board->layout.placed()) {
        if (!board->view.fullyShown(board->layout, slot.rect) || after.viewOf(slot.window) != after.viewOf(home->id)) continue;
        BoardAim beside;
        beside.target = slot.window;
        beside.card = board->onScreen(slot.rect);
        beside.side = after.rectOf(after.placeOf(home->id)).left() < after.rectOf(after.placeOf(slot.window)).left()
            ? Board::Side::Left : Board::Side::Right;
        boardAimShows(*board, after, home->id, beside);
        if (beside.lands.isEmpty()) continue;
        beside.kind = BoardAim::Kind::Home;
        beside.wide = wide;
        return beside;
    }
    return aim;
}

void DesktopStageController::boardAimShows(const BoardOnDisplay &board, const Board::Layout &after, Board::WindowId window, BoardAim &aim)
{
    Board::View then = board.view;
    if (board.spread) then.settle(after, aim.target);
    else (void)then.land(after, aim.target, window);
    const auto inView = [&](const Board::Layout &layout, Board::WindowId id) {
        return board.spread || (&layout == &after ? then : board.view).fullyShown(layout, layout.rectOf(layout.placeOf(id)));
    };
    const auto onScreen = [&](const QRectF &rect) { return board.spread ? board.onScreen(rect) : then.toScreen(rect); };
    const bool sameRow = std::abs(after.bounds().width() - board.layout.bounds().width()) < 1.0;
    if (board.spread ? !sameRow : !inView(after, window) || !inView(after, aim.target)) return;
    for (const Board::Slot &slot : after.placed()) {
        if (slot.window == window) {
            aim.lands = onScreen(slot.rect);
        } else if (inView(board.layout, slot.window)) {
            const QRectF card = board.onScreen(board.layout.rectOf(board.layout.placeOf(slot.window)));
            const double inset = after.gap() / 2.0;
            const QRectF to = onScreen(slot.rect.adjusted(-inset, -inset, inset, inset));
            aim.steps.append({card, board.windows.value(slot.window), to});
        }
    }
    // Over or under a card, that card stays under the hand, whatever the row
    // closes up to once it is let go.
    if (board.spread || (aim.side != Board::Side::Above && aim.side != Board::Side::Below)) return;
    const QRectF area = after.area();
    const double by = std::clamp(board.onScreen(board.layout.rectOf(board.layout.placeOf(aim.target))).left()
                                     - then.toScreen(after.rectOf(after.placeOf(aim.target))).left(),
                                 std::min(0.0, area.left() - aim.lands.left()), std::max(0.0, area.right() - aim.lands.right()));
    aim.lands.translate(by, 0.0);
    for (auto &step : aim.steps) step.to.translate(by, 0.0);
}
}
