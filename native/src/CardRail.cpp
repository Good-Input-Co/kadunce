/* SPDX-License-Identifier: GPL-2.0-or-later */
// The rail of a display that holds cards: its row, as the dock's rail shows a
// Board. Every entry is a screen wide, a Single pair or a layout parted where
// its panes are, and the part in view is the card or the layout shown. A
// display whose Board is on answers with its Board instead.

#include "BoardStage.h"
#include "EffectInternal.h"

#include <effect/effecthandler.h>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>

#include <algorithm>
#include <cmath>

namespace Kadunce
{
namespace
{
// Turns of a wheel over the rail step one entry at a time.
constexpr int RailPageMs = 250;
// Panes starting this near each other stand in one column.
constexpr double SameColumn = 24.0;
}

BoardStage::CardRail BoardStage::cardRailHere(KWin::LogicalOutput *output) const
{
    // Read with the display's own stage in scope (eachCardDisplay).
    CardRail rail;
    const CardStageController &stage = *m_effect->m_cardStage;
    rail.screen = std::round(QRectF(output->geometry()).width());
    rail.spread = stage.isActive() && stage.presentation() == CardPresentation::Spread;
    QList<QPointer<KWin::EffectWindow>> cards = stage.isActive() ? stage.liveCards() : QList<QPointer<KWin::EffectWindow>>{};
    QList<KWin::EffectWindow *> panes;
    // Shown, a layout stands in the row where Spread would put it.
    if (!stage.isActive() || stage.presentsBento()) panes = m_effect->m_desktopStage->panesOn(output);
    std::sort(panes.begin(), panes.end(), [](auto *a, auto *b) { return a->frameGeometry().x() < b->frameGeometry().x(); });
    SpreadModel row = stage.model();
    int layoutEntry = -1;
    if (!panes.isEmpty()) {
        QList<QPointer<KWin::EffectWindow>> lead{panes.first()};
        if (cards.isEmpty()) {
            layoutEntry = 0;
        } else if (const auto planned = stage.rowWith(lead)) {
            row = planned->first;
            cards = planned->second;
            layoutEntry = row.entryIndexForId(int(cards.indexOf(lead.first())) + 1);
        }
    }
    const auto layoutColumns = [&](int entry) {
        // Side by side parts it; panes over each other share a column.
        const QRectF area(output->geometry());
        QList<double> starts;
        QList<KWin::EffectWindow *> leads;
        for (auto *pane : std::as_const(panes)) {
            const QRectF frame(pane->frameGeometry());
            const double x = frame.x() - area.x();
            if (!starts.isEmpty() && x - starts.last() < SameColumn) continue;
            // The middle of the gap parts it from the one before.
            starts.append(starts.isEmpty() ? 0.0 : std::round((x + QRectF(leads.last()->frameGeometry()).right() - area.x()) / 2.0));
            leads.append(pane);
        }
        for (int i = 0; i < starts.size(); ++i)
            rail.columns.append({entry, entry * rail.screen + starts[i],
                                 (i + 1 < starts.size() ? starts[i + 1] : rail.screen) - starts[i], leads[i]});
    };
    if (cards.isEmpty()) {
        if (layoutEntry == 0) layoutColumns(0);
        rail.entries = layoutEntry + 1;
        rail.at = 0;
        return rail;
    }
    rail.entries = row.count();
    rail.at = layoutEntry >= 0 ? layoutEntry : row.selectedIndex();
    for (int entry = 0; entry < rail.entries; ++entry) {
        if (entry == layoutEntry) {
            layoutColumns(entry);
            continue;
        }
        const auto faces = row.entryFacesForId(row.idAtOffset(entry - row.selectedIndex()));
        double x = entry * rail.screen;
        for (std::size_t i = 0; i < faces.size(); ++i) {
            KWin::EffectWindow *face = cards.value(faces[i] - 1).data();
            const auto share = faces.size() > 1 ? stage.halfShare(face) : std::nullopt;
            const double width = i + 1 == faces.size() ? (entry + 1) * rail.screen - x
                : std::round(rail.screen * (share ? share->width : 1.0 / double(faces.size())));
            rail.columns.append({entry, x, width, face});
            x += width;
        }
    }
    return rail;
}

std::optional<BoardStage::CardRail> BoardStage::cardRail(const QString &output) const
{
    std::optional<CardRail> found;
    if (!m_effect->m_desktopStage || !m_effect->m_cardStage || m_effect->m_releasing) return found;
    m_effect->eachCardDisplay([&](KWin::LogicalOutput *display) {
        if (display->name() != output || m_onNow.contains(output)) return;
        CardRail rail = cardRailHere(display);
        if (!rail.columns.isEmpty()) found = std::move(rail);
    });
    return found;
}

QString BoardStage::railName(KWin::EffectWindow *window) const
{
    // An application that names itself nowhere would be called by its
    // window's title, which can hold private words: it has no name here.
    const KWin::Window *client = window && !window->isDeleted() ? window->window() : nullptr;
    if (!client || (client->resourceClass().trimmed().isEmpty()
        && window->windowClass().section(QLatin1Char(' '), -1).trimmed().isEmpty()))
        return QString();
    return m_effect->applicationDisplayName(window);
}

QString BoardStage::cardRailState(const QString &output) const
{
    if (!switchedOn()) return QString();
    const auto rail = cardRail(output);
    if (!rail) return QString();
    QJsonArray columns, names;
    for (const auto &column : rail->columns) {
        columns.append(QJsonArray{column.x, column.width});
        names.append(railName(column.window));
    }
    return QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("columns"), columns}, {QStringLiteral("names"), names},
        {QStringLiteral("width"), rail->entries * rail->screen}, {QStringLiteral("view"), rail->screen},
        {QStringLiteral("offset"), rail->at * rail->screen}, {QStringLiteral("spread"), rail->spread},
        {QStringLiteral("steps"), true}})
        .toJson(QJsonDocument::Compact));
}

bool BoardStage::cardGoTo(const QString &output, int entry, KWin::EffectWindow *window)
{
    bool spread = false;
    m_effect->eachCardDisplay([&](KWin::LogicalOutput *display) {
        CardStageController &stage = *m_effect->m_cardStage;
        if (display->name() != output || !stage.isActive() || stage.presentation() != CardPresentation::Spread) return;
        // Spread stays open and its row comes to that entry.
        spread = true;
        if (stage.cardGrabActive() || stage.launcherGuestActive()) return;
        const int step = entry - stage.selectedEntryForInput();
        if (step != 0) stage.pageHorizontal(step);
    });
    if (spread) return true;
    if (!window || window->isDeleted()) return false;
    // On the next turn, as a window chosen in the dock comes into use.
    QTimer::singleShot(0, this, [window = QPointer<KWin::EffectWindow>(window)] {
        if (window && !window->isDeleted()) KWin::effects->activateWindow(window);
    });
    return true;
}

bool BoardStage::cardGoToColumn(const QString &output, int column)
{
    const auto rail = cardRail(output);
    if (!rail || column < 0 || column >= rail->columns.size()) return false;
    const auto &chosen = rail->columns.at(column);
    return cardGoTo(output, chosen.entry, chosen.window);
}

bool BoardStage::cardSlideTo(const QString &output, double offset, bool rest)
{
    // The row moves once the hand lets go, to the entry nearest it.
    const auto rail = cardRail(output);
    if (!rail) return false;
    const int entry = std::clamp(int(std::lround(offset / std::max(1.0, rail->screen))), 0, rail->entries - 1);
    return !rest || entry == rail->at || cardGoToEntry(output, *rail, entry);
}

bool BoardStage::cardPage(const QString &output, int direction)
{
    const auto rail = cardRail(output);
    if (!rail) return false;
    if (m_railPaged.isValid() && m_railPaged.elapsed() < RailPageMs) return true;
    const int entry = std::clamp(rail->at + (direction < 0 ? -1 : 1), 0, rail->entries - 1);
    if (entry == rail->at) return true;
    m_railPaged.start();
    return cardGoToEntry(output, *rail, entry);
}

bool BoardStage::cardGoToEntry(const QString &output, const CardRail &rail, int entry)
{
    const auto column = std::find_if(rail.columns.cbegin(), rail.columns.cend(),
                                     [entry](const auto &each) { return each.entry == entry; });
    return column != rail.columns.cend() && cardGoTo(output, entry, column->window);
}

void BoardStage::noteCardRow(const QString &row)
{
    if (row == m_cardRow) return;
    m_cardRow = row;
    noteRails();
}
}
