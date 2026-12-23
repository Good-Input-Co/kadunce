/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// Windows minimized off a Board, in its Spread: each stands among the rest
// where it would come back, on a copy of the Board only Spread shows. The
// Board itself keeps no room for them.
#include "DesktopStageInternal.h"

#include "BoardStage.h"

namespace Kadunce
{
QJsonArray DesktopStageController::boardAsleepSaved(const BoardOnDisplay &board, const QString &key) const
{
    QJsonArray saved = board.asleepKept;
    const Board::Books *books = board.layout.books();
    const BoardStage *stage = m_host->boardStage();
    const KWin::LogicalOutput *output = outputForKey(key);
    if (!books || !stage || !output) return saved;
    QList<std::pair<KWin::EffectWindow *, Board::WindowId>> asleep;
    Board::Layout shown = board.layout;
    QList<Board::Books::Sleeper> sleepers;
    for (KWin::EffectWindow *window : stage->asleepOn(output)) {
        const auto away = m_boardAway.constFind(window);
        if (away == m_boardAway.cend() || away->window != window || !books->isAway(away->id)) continue;
        asleep.append({window, away->id});
        sleepers.append(Board::Books::Sleeper{away->id});
    }
    std::stable_sort(asleep.begin(), asleep.end(), [&](const auto &a, const auto &b) { return books->rankAway(a.second) < books->rankAway(b.second); });
    shown.layAsleep(sleepers);
    const QList<Board::BookView> &runs = shown.books()->views();
    for (const auto &[window, id] : std::as_const(asleep)) {
        const auto at = shown.books()->find(id);
        if (!at) continue;
        // The nearest on each side of it, and which of them it shares a run with.
        QJsonObject one{{QStringLiteral("self"), boardSelfOf(window)}};
        for (const int way : {-1, 1}) {
            const QString side = way < 0 ? QStringLiteral("after") : QStringLiteral("before");
            Board::WindowId near = Board::NoWindow;
            for (qsizetype v = at->view, b = at->book + way; v >= 0 && v < runs.size() && near == Board::NoWindow;) {
                if (b < 0 || b >= runs[v].books.size()) {
                    v += way;
                    b = way > 0 || v < 0 ? 0 : runs[v].books.size() - 1;
                    continue;
                }
                if (!runs[v].books[b].asleep) near = runs[v].books[b].rows.first().window;
                if (near != Board::NoWindow && v == at->view && !one.contains(QStringLiteral("with"))) one.insert(QStringLiteral("with"), side);
                b += way;
            }
            one.insert(side, near == Board::NoWindow ? QString() : boardSelfOf(board.windows.value(near)));
        }
        saved.append(one);
    }
    return saved;
}

void DesktopStageController::boardAsleepRead(BoardOnDisplay &board, const QString &key)
{
    const BoardStage *stage = m_host->boardStage();
    const KWin::LogicalOutput *output = outputForKey(key);
    if (board.asleepKept.isEmpty() || !board.layout.books() || !stage || !output) return;
    const QList<KWin::EffectWindow *> asleep = stage->asleepOn(output);
    QJsonArray waiting;
    for (const QJsonValue &value : std::exchange(board.asleepKept, {})) {
        const QJsonObject was = value.toObject();
        const QString self = was.value(QStringLiteral("self")).toString();
        const auto window = std::find_if(asleep.cbegin(), asleep.cend(), [&](const auto *one) { return boardSelfOf(one) == self; });
        // Woken or closed meanwhile, or known by a place it has left since.
        if (window == asleep.cend() || m_boardIds.contains(*window) || board.layout.books()->isAway(m_boardAway.value(*window).id)) continue;
        const auto nearOf = [&](const QString &side) {
            const QString mark = was.value(side).toString();
            for (auto one = board.windows.cbegin(); !mark.isEmpty() && one != board.windows.cend(); ++one)
                if (boardSelfOf(one.value()) == mark) return one.key();
            return Board::NoWindow;
        };
        const qsizetype after = board.layout.viewOf(nearOf(QStringLiteral("after")));
        const qsizetype before = board.layout.viewOf(nearOf(QStringLiteral("before")));
        if (after < 0 && before < 0) {
            waiting.append(value);
            continue;
        }
        // It stands there a moment, and is put away as if minimized now.
        const Board::WindowId id = m_nextBoardWindow++;
        // Beside one it shared a view with, unless that would change the rest.
        const QString with = was.value(QStringLiteral("with")).toString();
        const Board::WindowId mate = with.isEmpty() ? Board::NoWindow : nearOf(with);
        Board::Layout shared = board.layout;
        shared.lay(id, after >= 0 ? after + 1 : before, 1.0);
        Board::Layout apart = shared;
        if (mate != Board::NoWindow) (void)shared.moveBeside(id, mate, with == QLatin1String("after") ? Board::Side::Right : Board::Side::Left);
        shared.putAway(id);
        apart.putAway(id);
        const auto stands = [&](Board::WindowId one) {
            return shared.rectOf(shared.placeOf(one)) == board.layout.rectOf(board.layout.placeOf(one));
        };
        const QList<Board::WindowId> all = board.layout.windows();
        board.layout = std::all_of(all.cbegin(), all.cend(), stands) ? shared : apart;
        m_boardAway.insert(*window, BoardAway{*window, id, key});
        qInfo() << "Kadunce" << Revision << "Board on" << key << "knows the place" << logNameOf(*window) << "is minimized from";
    }
    board.asleepKept = waiting;
}

void DesktopStageController::boardShelve(BoardOnDisplay &board, const QString &key)
{
    board.shelf.reset();
    board.asleep.clear();
    board.sleepers.clear();
    boardAsleepRead(board, key);
    const KWin::LogicalOutput *output = outputForKey(key);
    const BoardStage *stage = m_host->boardStage();
    const Board::Books *books = board.layout.books();
    if (!board.spread || !books || !output || !stage) return;
    const QSizeF view = board.layout.area().size();
    for (KWin::EffectWindow *window : stage->asleepOn(output)) {
        if (m_boardIds.contains(window) || view.isEmpty()) continue;
        // It is known here by the id it comes back with.
        BoardAway &away = m_boardAway[window];
        if (away.window != window || away.id == Board::NoWindow) away = BoardAway{window, m_nextBoardWindow++, key};
        Board::Books::Sleeper one{away.id};
        if (const auto address = m_boardAddresses.constFind(window); address != m_boardAddresses.cend()) {
            // Out of a Stack, beside whoever is left of it.
            KWin::EffectWindow *mate = board.windows.value(address->beside);
            KWin::EffectWindow *front = mate ? boardFrontOf(mate) : nullptr;
            one.beside = m_boardIds.value(front ? front : mate, Board::NoWindow);
        }
        board.asleep.insert(one.window, window);
        board.sleepers.append(one);
    }
    if (board.sleepers.isEmpty()) return;
    board.shelf = board.layout;
    board.shelf->layAsleep(board.sleepers);
}
}
