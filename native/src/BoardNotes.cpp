/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// Stuck notes in a Board display's Spread, by the rules of a row of cards
// (StuckNotes.h): drawn on the cards they are stuck to, tapped to open that
// card with the note ready to type, and held to carry one to another card.
#include "BoardCarry.h"
#include "BoardInput.h"
#include "BoardStage.h"

#include "DesktopStageController.h"
#include "EffectInternal.h"

#include <core/output.h>
#include <effect/effecthandler.h>

namespace Kadunce
{
QList<NotesCard> BoardStage::notesCards() const
{
    QList<NotesCard> cards;
    if (!m_effect->m_desktopStage) return cards;
    // Nearest the eye first, as they are stacked.
    const auto order = KWin::effects->stackingOrder();
    for (auto each = order.crbegin(); each != order.crend(); ++each) {
        const auto drawn = m_drawn.constFind(*each);
        if (drawn == m_drawn.cend() || (*each)->isDeleted()) continue;
        const auto stay = m_notesStay.constFind(drawn->output);
        if ((stay == m_notesStay.cend() || !stay->cards.contains(*each))
            && (!drawn->spread || !facesUp(*drawn) || !m_effect->m_desktopStage->boardSpread(drawn->output))) continue;
        // One in the hand takes its notes along, over all the others.
        const bool held = carries(*each);
        const QRectF box = held ? carriedBox() : drawnNow(*drawn);
        // Under a Stack's title bar only the card itself takes notes.
        const auto bar = barred(*drawn, box);
        const QRectF card = bar ? box.adjusted(0.0, bar->bar.height(), 0.0, 0.0) : box;
        cards.insert(held ? 0 : cards.size(), {(*each)->internalId(), card, QRectF((*each)->frameGeometry()).size(), bar ? bar->picture : box});
    }
    return cards;
}

KWin::EffectWindow *BoardStage::notesCardWindow(const QUuid &id) const
{
    for (const Drawn &drawn : m_drawn)
        if (drawn.window && !drawn.window->isDeleted() && drawn.window->internalId() == id) return drawn.window.data();
    return nullptr;
}

bool BoardStage::notesAside() const
{
    return spreadOpenAnywhere() || !m_notesStay.isEmpty();
}

void BoardStage::keepNotes(const QString &output)
{
    const QUuid asked = std::exchange(m_notesAsked, QUuid());
    m_notesStay.remove(output);
    if (!m_effect->m_stuckNotesWatcher || !m_effect->m_stuckNotesWatcher->present()) return;
    NotesStay stay;
    for (const Drawn &drawn : std::as_const(m_drawn)) {
        KWin::EffectWindow *window = drawn.window;
        if (!window || drawn.output != output || !standsLive(window)) continue;
        const auto *entry = m_effect->m_stuckNotes.entryFor(window->internalId());
        if (entry && (entry->shown || window->internalId() == asked)) stay.cards.append(window);
    }
    if (stay.cards.isEmpty()) return;
    stay.since.start();
    m_notesStay.insert(output, stay);
    m_frames.start();
}

bool BoardStage::notesStir()
{
    if (m_notesStay.isEmpty()) return false;
    const auto stands = [this](const KWin::EffectWindow *card) {
        const QRectF display = card->screen() ? QRectF(card->screen()->geometry()) : QRectF();
        for (const KWin::EffectWindow *window : KWin::effects->stackingOrder())
            if (window && !window->isDeleted() && window->window() && window->window()->readyForPainting() && m_effect->isNotesSurface(window)
                && notesSurfaceStandsOn(QRectF(window->frameGeometry()), QRectF(card->frameGeometry()), display)) return true;
        return false;
    };
    m_notesStay.removeIf([&](auto stay) {
        const bool late = stay->since.elapsed() > Effect::NotesHandoverLimitMs;
        stay->cards.removeIf([&](const auto &card) {
            if (late || !card || card->isDeleted() || !standsLive(card) || !m_effect->m_stuckNotes.entryFor(card->internalId())) return true;
            return !travelling(m_drawn[card]) && stands(card);
        });
        return stay->cards.isEmpty();
    });
    if (!m_notesStay.isEmpty()) return true;
    // Gooseberry's own show from here on.
    KWin::effects->addRepaintFull();
    return false;
}

void BoardStage::wireNotes()
{
    BoardSpreadInput &spread = m_input->spread;
    spread.notePress = [this](QPointF at) {
        if (!m_effect->m_stuckNotesWatcher || m_effect->m_stuckNotes.isEmpty() || !m_effect->m_stuckNotes.press(at, notesCards())) return false;
        KWin::effects->addRepaintFull();
        return true;
    };
    spread.noteHold = [this] {
        if (m_effect->m_stuckNotes.hold()) KWin::effects->addRepaintFull();
    };
    spread.noteMove = [this](QPointF at) {
        m_effect->m_stuckNotes.move(at);
        if (m_effect->m_stuckNotes.carrying()) KWin::effects->addRepaintFull();
    };
    spread.noteLet = [this](QPointF at, bool still) { noteLetGo(at, still); };
    spread.noteCancel = [this] {
        m_effect->m_stuckNotes.cancel();
        KWin::effects->addRepaintFull();
    };
}

void BoardStage::noteLetGo(QPointF at, bool still)
{
    const auto request = m_effect->m_stuckNotes.release(at, still, notesCards());
    KWin::effects->addRepaintFull();
    KWin::EffectWindow *window = request ? notesCardWindow(request->window) : nullptr;
    auto *watcher = m_effect->m_stuckNotesWatcher;
    if (!window || !watcher) return;
    // Gooseberry acts and says so; what Spread draws follows its word.
    using Kind = StuckNotesSpread::Request::Kind;
    const QString id = window->internalId().toString(), app = applicationIdentity(window);
    if (request->kind == Kind::Stick) {
        watcher->stickTo(request->noteId, id, window->caption(), app);
        return;
    }
    m_notesAsked = window->internalId();
    if (request->kind == Kind::Write) watcher->write(request->noteId, id, window->caption(), app);
    else watcher->show(id, window->caption(), app);
    // Then its card opens, as from a tap anywhere else on it, on the next
    // turn, never inside the input filter's own callback.
    QTimer::singleShot(0, this, [this, card = QPointer<KWin::EffectWindow>(window)] {
        const auto drawn = card ? m_drawn.constFind(card.data()) : m_drawn.cend();
        if (drawn != m_drawn.cend() && m_effect->m_desktopStage)
            (void)m_effect->m_desktopStage->boardCloseSpread(QString(drawn->output), card);
    });
}

void BoardStage::drawNotes(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
                           const KWin::Region &deviceRegion, KWin::LogicalOutput *screen)
{
    if ((!spreadOpenOn(screen) && !m_notesStay.contains(screen->name())) || m_effect->m_stuckNotes.isEmpty()) return;
    const QList<NotesCard> cards = notesCards();
    const auto carried = m_effect->m_stuckNotes.carriedNote();
    // No note of the row shows through a card in the hand.
    const QUuid inHand = m_carry && !m_carry->asked && m_carry->window ? m_carry->window->internalId() : QUuid();
    const QRectF held = m_carry && m_carry->window && screen->name() == m_carry->output ? carriedBox() : QRectF();
    QList<QRectF> drawn;
    for (auto card = cards.crbegin(); card != cards.crend(); ++card)
        if (const auto *entry = card->rect.intersects(QRectF(screen->geometry())) ? m_effect->m_stuckNotes.entryFor(card->id) : nullptr)
            m_effect->m_noteStackRenderer.renderCard(renderTarget, viewport, *card, *entry, carried ? carried->id : QString(),
                card->id == inHand ? QRectF() : held, drawn);
    if (!carried || !QRectF(screen->geometry()).intersects(m_effect->m_stuckNotes.carriedRect())) return;
    const QUuid onto = m_effect->m_stuckNotes.dropTarget(cards);
    for (const NotesCard &card : cards)
        if (card.id == onto && m_effect->m_destinationShader)
            m_effect->drawDestinationOutline(renderTarget, viewport, deviceRegion, screen, card.rect);
    m_effect->m_noteStackRenderer.renderNote(renderTarget, viewport, m_effect->m_stuckNotes.carriedRect(), *carried, 1.0);
}
}
