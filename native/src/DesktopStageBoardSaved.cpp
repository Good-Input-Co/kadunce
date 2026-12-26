/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// A Board as a saved layout keeps it: read as the runs of books it is, the
// ones out of view too, and stood again in them.
#include "DesktopStageInternal.h"
#include "LogName.h"
#include "SavedLayout.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QDebug>
#include <QJsonDocument>

namespace Kadunce
{
void DesktopStageController::clearSavedTitles()
{
    KConfigGroup saved = KSharedConfig::openConfig(QStringLiteral("kaduncerc"))->group(QStringLiteral("BoardSaved"));
    int cleared = 0;
    for (const QString &key : saved.keyList()) {
        const QByteArray text = saved.readEntry(key, QByteArray());
        if (!text.contains("\"title\"")) continue;
        const QJsonObject marked = withoutTitles(QJsonDocument::fromJson(text).object()).toObject();
        if (marked.isEmpty()) saved.deleteEntry(key);
        else saved.writeEntry(key, QJsonDocument(marked).toJson(QJsonDocument::Compact));
        ++cleared;
    }
    if (cleared == 0) return;
    saved.sync();
    qInfo() << "Kadunce" << Revision << "keeps no window titles; cleared those saved with" << cleared << "Boards";
}

QList<DesktopStageController::BoardSavedPlace> DesktopStageController::boardSaved(const QString &key) const
{
    QList<BoardSavedPlace> places;
    const auto board = m_boards.constFind(key);
    const Board::Books *books = board == m_boards.cend() ? nullptr : board->layout.books();
    if (!books) return places;
    // Its room reaches half a gap past the one its windows have.
    const double half = board->layout.gap() / 2.0;
    const QRectF room = board->layout.area().adjusted(half, half, -half, -half);
    if (room.isEmpty()) return places;
    int run = 0;
    for (const Board::BookView &view : books->views()) {
        for (const Board::Book &book : view.books) {
            for (const Board::Row &row : book.rows) {
                KWin::EffectWindow *front = board->windows.value(row.window);
                if (!front || front->isDeleted()) continue;
                const QRectF at = board->layout.rectOf(board->layout.placeOf(row.window))
                                      .adjusted(half, half, -half, -half).translated(-board->view.offset(), 0.0);
                places.append({QList<KWin::EffectWindow *>{front} + boardBehind(front), run,
                               {(at.x() - room.x()) / room.width(), (at.y() - room.y()) / room.height(),
                                at.width() / room.width(), at.height() / room.height()}});
            }
        }
        ++run;
    }
    return places;
}

bool DesktopStageController::boardBusy(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    return m_boardRail || m_interactionWindow || m_railDrag || (board != m_boards.cend() && (board->spread || board->hand));
}

bool DesktopStageController::boardStandAs(const QString &key, const QList<BoardSavedPlace> &places)
{
    // Never under a hand; it is asked again.
    if (m_boardRail || m_restoring || m_interactionWindow || m_railDrag) return false;
    const auto held = [&](KWin::EffectWindow *window) { return window && boardHolding(window) == key; };
    const auto ready = [&] {
        const auto board = m_boards.constFind(key);
        const auto session = m_sessions.constFind(key);
        return board != m_boards.cend() && session != m_sessions.cend() && !session->applying && board->layout.books()
            && !board->spread && !board->hand;
    };
    if (!ready()) return false;
    for (const BoardSavedPlace &place : places)
        if (!std::all_of(place.windows.cbegin(), place.windows.cend(), held)) return false;
    // Stacks first: each forms from its last card to its front, as cards are
    // laid on one another, and is one place from then on.
    for (const BoardSavedPlace &place : places) {
        if (place.windows.size() < 2) continue;
        KWin::EffectWindow *front = place.windows.first();
        if (QList<KWin::EffectWindow *>{front} + boardBehind(front) == place.windows) continue;
        for (qsizetype i = place.windows.size() - 2; i >= 0; --i) {
            KWin::EffectWindow *above = place.windows.at(i), *under = place.windows.at(i + 1);
            if (boardFrontOf(above)) (void)boardOrderStack(boardFrontOf(above), place.windows);
            else if (!boardBehind(above).contains(under)) (void)boardStack(above, under);
        }
        if (boardBehind(front).size() != place.windows.size() - 1) return false;
    }
    if (!ready()) return false;
    auto board = m_boards.find(key);
    QList<SavedLayouts::BoardPlace> kept;
    for (const BoardSavedPlace &place : places)
        kept.append({boardId(place.windows.first()), place.run, {place.shape.x, place.shape.y, place.shape.width, place.shape.height}});
    const auto [columns, runs] = SavedLayouts::boardColumns(kept, board->layout.books()->most(),
                                                            board->layout.books()->opens() == Board::Books::Opens::Alone);
    if (!board->layout.standAs(columns, runs)) return true;
    qInfo() << "Kadunce" << Revision << "Board on" << key << "stands" << places.size() << "places in" << runs.size()
            << "runs as a saved layout has them";
    return applyBoard(m_sessions.find(key).value(), false, nullptr);
}
}
