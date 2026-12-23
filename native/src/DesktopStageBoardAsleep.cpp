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
    QList<std::pair<qsizetype, QJsonObject>> asleep;
    for (KWin::EffectWindow *window : stage->asleepOn(output)) {
        const auto away = m_boardAway.constFind(window);
        if (away == m_boardAway.cend() || away->window != window || !books->isAway(away->id)) continue;
        // The run on each side of the place it left, by a window of it.
        const qsizetype at = books->returnsAt(away->id);
        const auto standing = [&](qsizetype run) {
            for (auto one = board.windows.cbegin(); run >= 0 && one != board.windows.cend(); ++one)
                if (board.layout.viewOf(one.key()) == run) return boardSelfOf(one.value());
            return QString();
        };
        asleep.append({books->rankAway(away->id), QJsonObject{{QStringLiteral("self"), boardSelfOf(window)},
            {QStringLiteral("after"), standing(at - 1)}, {QStringLiteral("before"), standing(at)}}});
    }
    std::stable_sort(asleep.begin(), asleep.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    for (const auto &one : std::as_const(asleep)) saved.append(one.second);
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
        const auto runOf = [&](const char *side) -> qsizetype {
            const QString mark = was.value(QLatin1String(side)).toString();
            for (auto one = board.windows.cbegin(); !mark.isEmpty() && one != board.windows.cend(); ++one)
                if (boardSelfOf(one.value()) == mark) return board.layout.viewOf(one.key());
            return -1;
        };
        const qsizetype after = runOf("after"), before = runOf("before");
        if (after < 0 && before < 0) {
            waiting.append(value);
            continue;
        }
        // It stands there a moment, and is put away as if minimized now.
        const Board::WindowId id = m_nextBoardWindow++;
        board.layout.lay(id, after >= 0 ? after + 1 : before, 1.0);
        board.layout.putAway(id);
        m_boardAway.insert(*window, BoardAway{*window, id, key});
        qInfo() << "Kadunce" << Revision << "Board on" << key << "knows the place" << logNameOf(*window) << "is minimized from";
    }
    board.asleepKept = waiting;
}

void DesktopStageController::boardShelve(BoardOnDisplay &board, const QString &key)
{
    board.shelf.reset();
    board.asleep.clear();
    boardAsleepRead(board, key);
    const KWin::LogicalOutput *output = outputForKey(key);
    const BoardStage *stage = m_host->boardStage();
    const Board::Books *books = board.layout.books();
    if (!board.spread || !books || !output || !stage) return;
    struct Sleeper {
        Board::WindowId id = Board::NoWindow;
        qsizetype at = 0;
        qsizetype rank = 0;
    };
    QList<Sleeper> sleepers;
    const QSizeF view = board.layout.area().size();
    for (KWin::EffectWindow *window : stage->asleepOn(output)) {
        if (m_boardIds.contains(window) || view.isEmpty()) continue;
        // It is known here by the id it comes back with.
        BoardAway &away = m_boardAway[window];
        if (away.window != window || away.id == Board::NoWindow) away = BoardAway{window, m_nextBoardWindow++, key};
        Sleeper one{away.id, books->returnsAt(away.id)};
        one.rank = books->rankAway(away.id);
        if (const auto address = m_boardAddresses.constFind(window); address != m_boardAddresses.cend()) {
            // Out of a Stack, beside whoever is left of it.
            KWin::EffectWindow *mate = board.windows.value(address->beside);
            KWin::EffectWindow *front = mate ? boardFrontOf(mate) : nullptr;
            if (const qsizetype run = board.layout.viewOf(m_boardIds.value(front ? front : mate, Board::NoWindow)); run >= 0) one.at = run + 1;
        }
        board.asleep.insert(one.id, window);
        sleepers.append(one);
    }
    if (sleepers.isEmpty()) return;
    std::stable_sort(sleepers.begin(), sleepers.end(), [](const Sleeper &a, const Sleeper &b) { return std::pair(a.at, a.rank) < std::pair(b.at, b.rank); });
    board.shelf = board.layout;
    // From the last, so that each finds the runs before it where they were.
    // A view each, as any other, so the row's edges stay where they are.
    for (auto one = sleepers.crbegin(); one != sleepers.crend(); ++one) board.shelf->lay(one->id, one->at, 1.0);
}
}
