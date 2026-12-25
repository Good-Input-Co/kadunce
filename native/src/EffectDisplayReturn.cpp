/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// A display that comes: whether it was plugged in or came back, and the card
// each display shows once its own are there again.
#include "EffectInternal.h"
#include "LeftPlaces.h"

namespace Kadunce
{

KWin::LogicalOutput *Effect::dockDisplayBesides(const KWin::LogicalOutput *joined) const
{
    // The display a dock stands along the bottom of: the Shuffle Dock, or
    // Plasma's own bottom panel. Without one, the primary display.
    for (KWin::EffectWindow *window : KWin::effects->stackingOrder()) {
        if (!window || window->isDeleted() || !window->isDock()) continue;
        KWin::LogicalOutput *output = window->screen();
        if (!output || output == joined || !isCardDisplay(output)) continue;
        const QRectF frame(window->frameGeometry());
        const QRectF area(output->geometry());
        // A floating panel stands a little above the edge.
        if (frame.y() > area.center().y() && frame.y() + frame.height() >= area.y() + area.height() - 32)
            return output;
    }
    KWin::LogicalOutput *primary = primaryOutput();
    return primary != joined ? primary : nullptr;
}

void Effect::noteDisplayJoined(KWin::LogicalOutput *output)
{
    // Read as KWin announces the display, before the dock has moved for it.
    if (!output || !m_cardsOnEveryDisplay || m_releasing) return;
    KWin::LogicalOutput *dock = dockDisplayBesides(output);
    if (!dock) return;
    // A display back within moments, as one is through sleep or a loose
    // cable, was not plugged in by the person: its cards come back as KWin
    // puts their windows back, and the rest stay where they are.
    constexpr qint64 ShortAbsence = 10000;
    // KWin knows a monitor again on another socket, where it has another name.
    const QString leftWith = m_leftPlaces ? m_leftPlaces->nameItLeftWith(output->uuid()) : QString();
    const auto left = m_displayLeft.constFind(leftWith.isEmpty() ? output->name() : leftWith);
    const bool returned = left != m_displayLeft.cend() && left->isValid() && left->elapsed() < ShortAbsence;
    // One that wakes late as the session starts was not plugged in either: it
    // takes the windows it had at sign-out, and the rest keep their display.
    const bool signIn = !returned && steadyMs() - m_sessionStartedMs < ComesBackMs && m_memory.hasOffer()
        && std::any_of(m_memory.offered->windows.cbegin(), m_memory.offered->windows.cend(),
                       [&](const auto &was) { return displayRememberedAs(was.output) == output; });
    // Nor was the device's own display, there again as the lid opens.
    const bool lid = !returned && !signIn && output->isInternal();
    if (!returned) m_inUseAsItLeft.clear();
    m_displayJoined = DisplayJoin{dock->name(), output->name(), returned || signIn || lid, signIn};
    qInfo() << "Kadunce" << Revision << output->name()
            << (returned ? "came back" : signIn ? "woke as the session started" : lid ? "opened with the lid" : "was plugged in")
            << "beside the dock on" << dock->name();
}

QList<QPointer<KWin::EffectWindow>> Effect::cardsShownNow() const
{
    // What the displays that stay show, before a gone display's cards come.
    QList<QPointer<KWin::EffectWindow>> shown;
    if (!m_currentSession) return shown;
    for (const auto &display : m_currentSession->displays) {
        const CardStageController *stage = display.second->cards.get();
        if (isCardDisplay(screenNamed(display.first)) && stage->isActive() && stage->presentation() == CardPresentation::Active)
            shown.append(stage->activeCardIdentity());
    }
    return shown;
}

void Effect::showCardsAgain(const QList<QPointer<KWin::EffectWindow>> &shown)
{
    // KWin can give the keys to a card as it is handed over, which would put
    // it in front of the one shown where it goes to wait.
    for (const auto &card : shown) {
        const auto key = card && !card->isDeleted() && m_currentSession ? m_currentSession->keyHolding(card) : std::nullopt;
        if (!key) continue;
        SessionScope there(this, m_currentSession, *key);
        if (m_cardStage->presentation() == CardPresentation::Active && m_cardStage->activeCardIdentity() != card)
            (void)m_cardStage->presentCardActive(card, true);
    }
}

void Effect::showLastUsedCard(DesktopSession *session, const QString &key, const KWin::EffectWindow *inUse)
{
    SessionScope there(this, session, key);
    if (!m_cardStage->isActive() || m_cardStage->presentation() != CardPresentation::Desktop) return;
    KWin::EffectWindow *last = nullptr;
    quint64 latest = 0;
    for (const auto &card : m_cardStage->liveCards()) {
        if (!card || card->isDeleted() || card->isMinimized()) continue;
        const quint64 used = m_activationOrder.value(windowIdentity(card));
        if (last && card != inUse && (last == inUse || used <= latest)) continue;
        last = card;
        latest = used;
    }
    // The keys stay with the app in use, whichever display it is on.
    if (last) (void)m_cardStage->presentCardActive(last, last == inUse);
}

} // namespace Kadunce
