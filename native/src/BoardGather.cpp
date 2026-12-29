/* SPDX-License-Identifier: GPL-2.0-or-later */
// A display whose Board switch is on holds every window on its Board. What it
// held as cards, as a layout or as neither when the switch was turned on, and
// any card that reaches it later, is gathered onto the Board in the order it
// stood, the window in use staying in use. Switched off, the Board's windows
// become the display's cards again.

#include "BoardStage.h"
#include "EffectInternal.h"

#include <core/output.h>
#include <effect/effecthandler.h>
#include <input.h>
#include <window.h>

namespace Kadunce
{
namespace
{
// A display busy with a carry, Table or Search is asked again, for this long.
constexpr int GatherAgainMs = 250;
constexpr int GatherTries = 40;
}

void BoardStage::gatherSoon()
{
    if (m_onNow.isEmpty() || m_gatherDue || m_gathering) return;
    m_gatherDue = true;
    QTimer::singleShot(0, this, [this] {
        m_gatherDue = false;
        m_gatherTries = GatherTries;
        gather();
    });
}

void BoardStage::gather()
{
    Effect &effect = *m_effect;
    if (effect.m_releasing || !effect.m_desktopStage || !effect.m_currentSession || m_gathering) return;
    const QScopedValueRollback<bool> gathering(m_gathering, true);
    // Held again, by the hand or by a place, one is loose no more.
    m_loose.removeIf([&](const Loose &loose) { return !loose.window || !effect.m_desktopStage->boardHolding(loose.window).isEmpty(); });
    const bool busy = m_carry || effect.m_carriedWindow || effect.m_nativeCarry || effect.m_launcherGuestLaunchPending
        || effect.m_table.isOpen();
    const bool pressed = (KWin::input() && (KWin::input()->qtButtonStates() & Qt::LeftButton))
        || (effect.m_touchWitness && !effect.m_touchWitness->contacts().isEmpty());
    bool waiting = false;
    bool changed = false;
    for (KWin::LogicalOutput *output : KWin::effects->screens()) {
        if (!isOn(output)) continue;
        Effect::SessionScope scope(&effect, effect.m_currentSession, effect.stageKeyFor(output));
        DesktopStageController &layouts = *effect.m_desktopStage;
        const bool layout = layouts.hasSessionOnOutput(output->name()) && !layouts.boardLaidOut(output->name());
        const auto here = [&](KWin::EffectWindow *window) {
            return window && !window->isDeleted() && window->window() && !window->isMinimized()
                && window->window()->moveResizeOutput() == output && window->isOnCurrentDesktop()
                && !window->isUserMove() && !window->isUserResize() && window->window()->readyForPainting()
                && effect.isManagedWindowForDesktopStage(window);
        };
        const auto cardsHere = [&] {
            QList<KWin::EffectWindow *> cards;
            for (const auto &card : effect.m_cardStage->liveCards())
                if (here(card)) cards.append(card);
            return cards;
        };
        // One still opening is taken in as it is ready, which is also where a
        // tab pulled out of its window is given to the hand: gathered first,
        // it would have a place at the Board's end, and the view would go there.
        // A slow one is waited for longer while a button or a finger is down.
        const auto opening = [&](KWin::EffectWindow *window) {
            const qint64 opensWithinMs = pressed ? Effect::OpenedStill : 1000;
            return effect.m_touchCarry.window == window
                || std::any_of(effect.m_opening.cbegin(), effect.m_opening.cend(), [&](const auto &fresh) {
                       return fresh.window == window && fresh.since.elapsed() < opensWithinMs;
                   });
        };
        const auto looseHere = [&] {
            QList<KWin::EffectWindow *> loose;
            for (KWin::EffectWindow *window : KWin::effects->stackingOrder())
                if (here(window) && !effect.sessionHolding(window) && effect.isCardWindow(window)
                    && !Effect::isDependentWindow(window) && !staysLoose(window)) {
                    if (opening(window)) waiting = true;
                    else loose.append(window);
                }
            return loose;
        };
        if (!layout && cardsHere().isEmpty() && looseHere().isEmpty()) continue;
        if (busy || effect.m_cardStage->launcherGuestActive()) {
            waiting = true;
            continue;
        }
        // A layout becomes its cards first, by the way a layout always does,
        // so its panes come with their own records and their order.
        KWin::EffectWindow *active = KWin::effects->activeWindow();
        // One in use on another display stays the one in use.
        const QPointer<KWin::EffectWindow> elsewhere = active && active->screen() != output ? active : nullptr;
        if (!here(active)) active = nullptr;
        if (layout && !effect.retireLayoutIntoSpreadGroup(output)) layouts.boardClearLayout(output->name());
        if (!active && effect.m_cardStage->isActive() && here(effect.m_cardStage->selectedWindow()))
            active = effect.m_cardStage->selectedWindow();
        const QList<KWin::EffectWindow *> cards = cardsHere();
        // A Stack among them is one place, its front card's.
        for (KWin::EffectWindow *card : cards) {
            const QList<KWin::EffectWindow *> deck = effect.m_cardStage->stackFrontToBack(card);
            if (deck.size() > 1 && deck.first() == card) layouts.boardFollow(card, deck.mid(1));
        }
        // One sent here from another workspace too, once it is among them.
        if (const auto *desktop = KWin::effects->currentDesktop())
            for (const auto &deck : effect.m_pendingDecks.value(desktop->id())) {
                QList<KWin::EffectWindow *> behind;
                for (const auto &window : deck.mid(1))
                    if (window && !window->isDeleted()) behind.append(window);
                if (deck.first() && here(deck.first()) && !behind.isEmpty()) layouts.boardFollow(deck.first(), behind);
            }
        const auto release = [&effect](KWin::EffectWindow *window) {
            return effect.m_cardStage->liveCardIndex(window) < 0 || effect.m_cardStage->releaseCardToStage(window);
        };
        QList<KWin::EffectWindow *> all = cards;
        for (KWin::EffectWindow *window : looseHere())
            if (!all.contains(window)) all.append(window);
        const int taken = layouts.boardGather(output->name(), all, active, release);
        // One that started behind the Board only to take in what arrived holds
        // nothing now, and left on would answer for the display's presses.
        effect.m_cardStage->stopBehindLayoutIfEmpty();
        qInfo() << "Kadunce" << Revision << "Board on" << output->name() << "gathers" << taken << "of" << all.size()
                << "windows already there," << cards.size() << "of them cards";
        if (taken) {
            changed = true;
            effect.restackCarriedDecks();
            if (elsewhere && !elsewhere->isDeleted() && KWin::effects->activeWindow() != elsewhere)
                KWin::effects->activateWindow(elsewhere);
        }
        if (taken < all.size()) waiting = true;
    }
    if (changed) {
        effect.observeCardOwnership();
        Q_EMIT effect.workspaceContextChanged();
    }
    if (waiting && --m_gatherTries > 0) QTimer::singleShot(GatherAgainMs, this, &BoardStage::gather);
}

void BoardStage::forgetPlacesIn(int ms)
{
    // Exact: a coarse timer may be a second early, and nothing asks again.
    QTimer::singleShot(ms, Qt::PreciseTimer, this, [this] {
        if (m_effect->m_releasing) return;
        m_effect->forEachSession([this] {
            for (const QString &display : std::as_const(m_onNow))
                (void)m_effect->m_desktopStage->boardForgetLate(display, m_effect->m_scopedSession == m_effect->m_currentSession);
        });
    });
}

void BoardStage::giveBackToCards()
{
    QTimer::singleShot(0, this, [this] {
        if (m_effect->m_releasing) return;
        (void)m_effect->holdDisplaysInCards(nullptr);
        // Its Stacks are Stacks of cards.
        m_effect->forEachSession([this] {
            for (const auto &whole : m_effect->m_desktopStage->takeBoardStacks()) {
                KWin::EffectWindow *front = whole.first();
                if (!front || front->isDeleted()) continue;
                QList<KWin::EffectWindow *> behind;
                for (const auto &member : whole.mid(1))
                    if (member) behind.append(member);
                Effect::SessionScope scope(m_effect, m_effect->m_scopedSession, m_effect->stageKeyOf(front));
                m_effect->rejoinStack(front, behind);
            }
        });
    });
}
}
