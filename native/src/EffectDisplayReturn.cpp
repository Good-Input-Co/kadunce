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
    // Another may be about to join; alone after that, it stands in.
    constexpr int SettledMs = 1500;
    if (!output->isInternal())
        QTimer::singleShot(SettledMs, this, [this, name = output->name()] { standInFor(name); });
}

void Effect::standInFor(const QString &joined)
{
    // A different monitor, as at work and at home, gets what waits for the one
    // that is not here. With two others here nothing says which is meant.
    KWin::LogicalOutput *to = screenNamed(joined);
    const auto screens = KWin::effects->screens();
    if (!to || m_releasing || m_displayJoined || screens.size() > 2) return;
    if (!m_board || !m_board->everywhere()) return;
    DisplayJoin join{QString(), joined, true, false, true};
    for (const KWin::LogicalOutput *other : screens) if (other != to) join.from = other->name();
    const bool waiting = std::any_of(m_sessions.cbegin(), m_sessions.cend(), [this](const auto &entry) {
        const auto &unplugged = entry.second->layouts->boardUnplugged();
        return std::any_of(unplugged.keyValueBegin(), unplugged.keyValueEnd(), [this](const auto &display) {
            return !display.second.isEmpty() && display.first != m_ownDisplay && !screenNamed(display.first); });
    });
    if (!waiting) return;
    qInfo() << "Kadunce" << Revision << joined << "stands in for a display that is not here";
    if (join.from.isEmpty()) {
        // Alone with the lid shut it has them already: they stay on it.
        for (const auto &entry : m_sessions) (void)lentBackTo(entry.second.get(), join, QString());
        noteLent(joined);
        return;
    }
    if (!m_board->isOn(to) || !m_board->isOn(screenNamed(join.from))) return;
    m_displayJoined = join;
    moveCardsToJoinedDisplay();
}

QHash<KWin::EffectWindow *, QString> Effect::lentBackTo(DesktopSession *session, const DisplayJoin &join, const QString &leftWith)
{
    // The windows of this session to go on the display that joined, and where
    // each stands now. What another display was lent comes back unless used.
    QHash<KWin::EffectWindow *, QString> going;
    const auto unplugged = session->layouts->boardUnplugged();
    const auto waits = [&](KWin::EffectWindow *window) {
        return std::any_of(unplugged.keyValueBegin(), unplugged.keyValueEnd(), [&](const auto &display) {
            return !screenNamed(display.first) && display.second.contains(window); });
    };
    m_lent.removeIf([&](const LentTo &lent) {
        if (!lent.window || lent.window->isDeleted()) return true;
        if (lent.home != join.to && (leftWith.isEmpty() || lent.home != leftWith)) return false;
        const QString at = session->layouts->boardHolding(lent.window);
        if (at.isEmpty()) return false;
        const bool unused = at == lent.on && lent.activated == m_activationOrder.value(windowIdentity(lent.window))
            && (lent.window != KWin::effects->activeWindow() || lent.inputs == m_inputs);
        if (at == join.to) return true;
        if (!waits(lent.window) && !unused) return false;
        going.insert(lent.window, at);
        session->layouts->boardReturnsTo(QString(), lent.window);
        return true;
    });
    if (!join.standsIn) return going;
    for (auto display = unplugged.cbegin(); display != unplugged.cend(); ++display) {
        if (display.key() == m_ownDisplay || screenNamed(display.key())) continue;
        for (const auto &window : display.value()) {
            if (!window || window->isDeleted() || (window->window() && window->window()->isInteractiveMove())) continue;
            session->layouts->boardReturnsTo(QString(), window);
            const auto known = std::find_if(m_lent.begin(), m_lent.end(), [&](const LentTo &lent) { return lent.window == window; });
            if (known == m_lent.end()) m_lent.append({window, display.key(), join.to});
            else known->on = join.to;
            if (const QString at = session->layouts->boardHolding(window); !at.isEmpty() && at != join.to) going.insert(window, at);
        }
    }
    return going;
}

void Effect::noteLent(const QString &on)
{
    for (LentTo &lent : m_lent) {
        if (!lent.window || lent.on != on) continue;
        lent.activated = m_activationOrder.value(windowIdentity(lent.window));
        lent.inputs = m_inputs;
    }
}

bool Effect::isLent(const KWin::EffectWindow *window) const
{
    return std::any_of(m_lent.cbegin(), m_lent.cend(), [window](const LentTo &lent) { return lent.window == window; });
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

bool Effect::cardDisplayPresents(KWin::EffectWindow *window) const
{
    // What the card display shows: its layout's panes while it presents the
    // layout, the Active card alone among the cards, and anything it does not
    // own as it stands.
    if (!window || !m_cardStage->isActive()) return true;
    if (m_desktopStage->managesWindow(window)) return m_cardStage->presentsBento();
    if (m_cardStage->liveCardIndex(window) >= 0)
        return m_cardStage->presentation() == CardPresentation::Active
            && m_cardStage->selectedWindow() == window;
    return true;
}

} // namespace Kadunce
