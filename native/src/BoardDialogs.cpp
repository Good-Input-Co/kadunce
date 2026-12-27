/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// Dialogs of the windows on a Board (CARD-LIFECYCLE.md § Eligible windows): each
// goes where its application's card goes, waits hidden while that card is out
// of view, and is drawn on it in Spread and on its way. A card out of view is
// parked beyond every display, so a dialog's place is kept as a place on the
// card, not on the screen.
#include "BoardStage.h"
#include "EffectInternal.h"

#include <core/output.h>
#include <effect/effecthandler.h>
#include <window.h>

namespace Kadunce
{
namespace
{
// The middle of a dialog as a share of its card. One wider or taller than the
// card has no place on it that way but its middle.
QPointF placeOn(const QRectF &card, const QRectF &dialog)
{
    return QPointF(dialog.width() >= card.width() ? 0.5 : (dialog.center().x() - card.x()) / card.width(),
                   dialog.height() >= card.height() ? 0.5 : (dialog.center().y() - card.y()) / card.height());
}
}

KWin::EffectWindow *BoardStage::leadOf(KWin::EffectWindow *window) const
{
    return Effect::isDependentWindow(window) ? Effect::dependentLead(window) : window;
}

bool BoardStage::nothingInUse()
{
    return Effect::nothingInUse();
}

void BoardStage::usedByDialog(KWin::EffectWindow *lead)
{
    if (!m_drawn.contains(lead)) return;
    m_effect->m_activationOrder.insert(windowIdentity(lead), ++m_effect->m_activationSequence);
    if (lead == m_lastUsed) return;
    m_usedBefore = m_lastUsed;
    m_lastUsed = lead;
}

std::optional<BoardStage::Lead> BoardStage::leadStands(const KWin::EffectWindow *lead) const
{
    const auto found = m_drawn.constFind(lead);
    if (found == m_drawn.cend() || found->asleep) return std::nullopt;
    if (!lead->isOnCurrentDesktop() || carries(lead)) return Lead::Comes;
    if (found->spread || found->behind || found->tier != Board::Tier::Live) return Lead::Away;
    return travelling(*found) ? Lead::Comes : Lead::Stands;
}

bool BoardStage::drawsOnCard(const KWin::EffectWindow *dialog) const
{
    return Effect::isDependentWindow(dialog) && drawnElsewhere(Effect::dependentLead(dialog));
}

bool BoardStage::dialogStrays(KWin::EffectWindow *dialog, const KWin::EffectWindow *lead)
{
    const auto stands = leadStands(lead);
    if (!stands || *stands == Lead::Away || carries(lead) || !lead->isOnCurrentDesktop()
        || dialog->isUserMove() || dialog->isUserResize()) return false;
    const QRectF card(lead->frameGeometry());
    if (card.isEmpty()) return false;
    const bool waits = m_effect->m_heldDependents.contains(dialog);
    auto known = m_dialogPlaces.find(dialog);
    // One that opened out of view was never seen on its card.
    if (known == m_dialogPlaces.end()) known = m_dialogPlaces.insert(dialog, waits ? DialogPlace{} : DialogPlace{card, {}});
    // KWin puts a dialog back where it stood before the keys as they go. A card
    // still short for them then would have it lower than the person left it.
    const Drawn &drawn = *m_drawn.constFind(lead);
    if (drawn.fills ? card.height() < m_effect->workAreaForCardStage(lead->screen()).height() - 1.0 : drawn.shortForKeys)
        known->shortCard = card;
    if (known->card != card) return true;
    if (!waits && known->shortCard != card) known->at = placeOn(card, QRectF(dialog->frameGeometry()));
    return false;
}

void BoardStage::bringDialog(KWin::EffectWindow *dialog, const KWin::EffectWindow *lead)
{
    if (!dialog->window() || !dialogStrays(dialog, lead)) return;
    DialogPlace &place = m_dialogPlaces[dialog];
    const QRectF card(lead->frameGeometry());
    const QSizeF size = QRectF(dialog->frameGeometry()).size();
    place.card = card;
    dialog->window()->move(Effect::onLeadDisplay(lead->frameGeometry(), size,
        QPointF(std::round(card.x() + place.at.x() * card.width() - size.width() / 2.0),
                std::round(card.y() + place.at.y() * card.height() - size.height() / 2.0))));
}

bool BoardStage::paintDialogs(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
                              KWin::EffectWindow *lead, QPointF corner, double scale, double opacity, const KWin::Region &clip)
{
    if (m_effect->m_dependents.isEmpty() || !drawnElsewhere(lead)) return true;
    const QSizeF card = QRectF(lead->frameGeometry()).size();
    for (KWin::EffectWindow *dialog : KWin::effects->stackingOrder()) {
        if (!m_effect->m_dependents.contains(dialog) || dialog->isDeleted() || !dialog->window() || dialog->isMinimized()
            || Effect::dependentLead(dialog) != lead) continue;
        if (dialog->window()->isHidden() && !m_effect->m_drawnDialogs.contains(dialog)) continue;
        const QRectF frame(dialog->frameGeometry());
        const QPointF at = m_dialogPlaces.value(dialog).at;
        const QPointF to = corner + QPointF(at.x() * card.width() - frame.width() / 2.0, at.y() * card.height() - frame.height() / 2.0) * scale;
        KWin::WindowPaintData data;
        data.setOpacity(opacity);
        data.setXScale(scale);
        data.setYScale(scale);
        data.setXTranslation(to.x() - frame.x());
        data.setYTranslation(to.y() - frame.y());
        if (!painted([&] {
                return KWin::effects->paintWindow(renderTarget, viewport, dialog,
                    KWin::Effect::PAINT_WINDOW_TRANSFORMED | KWin::Effect::PAINT_WINDOW_TRANSLUCENT, clip, data);
            })) return false;
    }
    return true;
}

KWin::EffectWindow *BoardStage::inViewOn(const QString &output) const
{
    KWin::EffectWindow *latest = nullptr;
    for (const Drawn &drawn : m_drawn) {
        KWin::EffectWindow *window = drawn.window;
        if (!window || window->isDeleted() || drawn.output != output || drawn.asleep || drawn.spread || drawn.behind
            || drawn.tier != Board::Tier::Live || window->isMinimized() || !window->isOnCurrentDesktop()) continue;
        if (!latest || m_effect->lastUsedForDesktopStage(window) > m_effect->lastUsedForDesktopStage(latest)) latest = window;
    }
    return latest;
}

KWin::EffectWindow *BoardStage::besideWaiting(const KWin::EffectWindow *lead) const
{
    const auto found = m_drawn.constFind(lead);
    const QString output = found != m_drawn.cend() ? found->output : isOn(lead->screen()) ? lead->screen()->name() : QString();
    return output.isEmpty() ? nullptr : inViewOn(output);
}

void BoardStage::keysAfterMinimizing(const QString &output)
{
    // Next turn, once KWin has chosen for itself. What waits out of view is
    // nothing to type into, so it often finds none, or the desktop itself.
    QTimer::singleShot(0, this, [this, output] {
        KWin::EffectWindow *active = Effect::nothingInUse() ? nullptr : KWin::effects->activeWindow();
        KWin::EffectWindow *next = inViewOn(output);
        // Another display's desktop a person went to keeps them.
        if (m_desktopTaken && m_desktopTaken == KWin::effects->activeWindow() && m_desktopTaken->screen()
            && m_desktopTaken->screen()->name() != output) return;
        if (!next || active == next || (active && !m_effect->isApplicationWindow(active))) return;
        // One standing there already will do, as will one floating over it.
        if (active && active->screen() && active->screen()->name() == output && !parked(active)) return;
        qInfo() << "Kadunce" << Revision << "Board on" << output << "gives the keys to" << logNameOf(next) << "after a window was minimized";
        KWin::effects->activateWindow(next);
    });
}
}
