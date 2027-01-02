/* SPDX-License-Identifier: GPL-2.0-or-later */

// A card sent to the workspace or the display beside slides out by the side
// it went, and on another display in from the edge they share. What Table sends
// or stacks goes from here too.
#include "EffectInternal.h"
#include <cmath>

namespace Kadunce
{

void Effect::sendAway(KWin::EffectWindow *window, int step, KWin::LogicalOutput *to)
{
    if (!window || window->isDeleted() || !window->screen() || window->isMinimized() || motion(220) <= 1) return;
    m_sentAway.remove(window);
    SentAway away{KWin::EffectWindowVisibleRef(window, KWin::EffectWindow::PAINT_DISABLED_BY_DESKTOP),
                  window->screen(), to, QRectF(window->frameGeometry()), step, {}};
    away.timer.start();
    m_sentAway.insert(window, std::move(away));
    KWin::effects->addRepaintFull();
}

std::optional<QPointF> Effect::sentAwayShift(KWin::EffectWindow *window, KWin::LogicalOutput *painting) const
{
    // Where a card sent away is drawn on `painting`, against where it stands
    // now: on the display it left, from where it stood to just past the edge
    // toward where it went; on the display beside, in from the edge they
    // share to its place. 220 ms, OutCubic, each on the one clock.
    const auto it = m_sentAway.constFind(window);
    if (it == m_sentAway.constEnd() || !window || window->isDeleted() || !it->output) return std::nullopt;
    const int duration = motion(220);
    if (it->timer.elapsed() >= duration) return std::nullopt;
    const double t = QEasingCurve(QEasingCurve::OutCubic).valueForProgress(double(it->timer.elapsed()) / duration);
    const QRectF now(window->frameGeometry());
    if (painting && painting == it->output) {
        const QRectF screen(it->output->geometry());
        const double reach = it->step > 0 ? screen.right() - it->from.x() : -(it->from.right() - screen.x());
        return QPointF(it->from.x() - now.x() + reach * t, it->from.y() - now.y());
    }
    if (painting && painting == it->to) {
        const QRectF screen(it->to->geometry());
        const double reach = it->step > 0 ? -(now.right() - screen.x()) : screen.right() - now.x();
        return QPointF(reach * (1.0 - t), 0.0);
    }
    return QPointF(std::nan(""), 0.0);
}

void Effect::settleSentAway(KWin::ScreenPrePaintData &data)
{
    for (auto it = m_sentAway.begin(); it != m_sentAway.end();) {
        if (!sentAwayShift(it.key(), nullptr)) {
            KWin::effects->addRepaintFull();
            it = m_sentAway.erase(it);
            continue;
        }
        data.mask |= PAINT_SCREEN_WITH_TRANSFORMED_WINDOWS;
        m_continueRepaint = true;
        ++it;
    }
}

std::optional<bool> Effect::paintSentAway(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
    KWin::EffectWindow *window, int mask, const KWin::Region &deviceRegion, KWin::WindowPaintData &data)
{
    const auto shift = sentAwayShift(window, m_paintingOutput);
    if (!shift) return std::nullopt;
    if (!m_paintingOutput || std::isnan(shift->x())) return true;
    data.setXTranslation(data.xTranslation() + shift->x());
    data.setYTranslation(data.yTranslation() + shift->y());
    const auto clip = deviceRegion
        & KWin::Region(viewport.mapToDeviceCoordinatesAligned(KWin::RectF(m_paintingOutput->geometry())));
    return painted([&] { return KWin::effects->paintWindow(renderTarget, viewport, window,
        mask | PAINT_WINDOW_TRANSFORMED, clip, data); });
}

void Effect::showSentAhead(KWin::VirtualDesktop *current)
{
    // Entering a workspace a card was sent to shows it by the rule that holds
    // there, before the first frame: a layout takes it behind its panes, to
    // come in when called; cards make it the Active card; a display holding
    // nothing yet starts its cards with it (holdDisplaysInCards).
    const auto sent = current ? m_sentAhead.take(current->id()) : QList<QPointer<KWin::EffectWindow>>();
    for (const auto &card : sent) {
        if (!card || card->isDeleted() || card->isMinimized() || !card->isOnDesktop(current)) continue;
        KWin::LogicalOutput *output = card->screen();
        if (!output || !isCardDisplay(output)) continue;
        SessionScope here(this, m_currentSession, stageKeyFor(output));
        const char *rule = "as the display's first card";
        if (m_cardStage->presentsBento() && m_desktopStage->hasSessionOnOutput(output->name())) {
            // A layout takes it in as a window opening there does, never
            // moving it from a frame drawn on another workspace.
            if (m_cardStage->liveCardIndex(card) < 0) (void)m_cardStage->admitArrivalAsCard(card);
            noteOpened(card);
            const QPointer<KWin::EffectWindow> sent = card;
            rule = m_cardStage->liveCardIndex(card) >= 0 && m_desktopStage->admitCardToLiveBento(card,
                       [this, sent] { return sent && m_cardStage->releaseCardToLiveBento(sent); })
                ? "in the layout, coming in as a window opening there does"
                : "behind the layout, as a card the layout takes in when called";
        } else if (m_cardStage->presentsBento()) rule = "behind the layout, as a card the layout takes in when called";
        else if (m_cardStage->isActive()) {
            if (m_cardStage->liveCardIndex(card) < 0) (void)m_cardStage->admitArrivalAsCard(card);
            rule = m_cardStage->promoteToActive(card) ? "as the Active card" : "as a card it could not make Active";
        }
        qInfo().nospace() << "Kadunce " << Revision << " shows " << logNameOf(card) << ", sent here before, on "
                          << output->name() << " " << rule;
    }
}

bool Effect::stackTableCard(const TableAction &action)
{
    const auto valid = [this](int workspace, int card) {
        return workspace >= 0 && workspace < m_tableWorkspaces.size()
            && card >= 0 && card < m_tableWorkspaces[workspace].cards.size();
    };
    if (!valid(action.workspace, action.card) || !valid(action.destination, action.target)
        || (action.workspace == action.destination && action.card == action.target)) return false;
    const TableCard &from = m_tableWorkspaces[action.workspace].cards[action.card];
    const TableCard &onto = m_tableWorkspaces[action.destination].cards[action.target];
    KWin::VirtualDesktop *source = m_tableWorkspaces[action.workspace].desktop;
    KWin::VirtualDesktop *destination = m_tableWorkspaces[action.destination].desktop;
    if (!source || !destination) return false;
    // RESTACK: the card carried goes in front, every card of both Stacks kept, as in Spread.
    QList<QPointer<KWin::EffectWindow>> carried = from.windows;
    if (action.member >= 0 && action.member < carried.size() && carried.size() > 1)
        carried = {carried[action.member]};
    QList<QPointer<KWin::EffectWindow>> deck = carried;
    for (const auto &window : onto.windows)
        if (!deck.contains(window)) deck.append(window);
    deck.removeIf([](const auto &window) { return !window || window->isDeleted(); });
    if (deck.size() < 2 || carried.isEmpty() || !carried.first()) return false;
    for (const auto &window : std::as_const(deck)) keepWherePut(window);
    KWin::EffectWindow *face = carried.first();
    // Neither Stack waits to be stacked again anywhere else.
    for (auto &decks : m_pendingDecks)
        decks.removeIf([&deck](const auto &pending) {
            return std::any_of(pending.cbegin(), pending.cend(), [&deck](const auto &window) { return deck.contains(window); });
        });
    KWin::VirtualDesktop *current = KWin::effects->currentDesktop();
    const bool one = carried.size() == 1 && from.windows.size() > 1;
    KWin::EffectWindow *anchor = onto.windows.value(0);
    DesktopSession *there = sessionFor(destination);
    if (const QString board = source == destination && there && anchor ? there->layouts->boardHolding(anchor) : QString(); !board.isEmpty()) {
        DesktopStageController &layouts = *there->layouts;
        bool stacked = true;
        if (layouts.boardHolding(face) == board) {
            SessionScope scope(this, there, board);
            const bool among = layouts.boardFrontOf(face) || !layouts.boardBehind(face).isEmpty();
            stacked = one && among ? layouts.boardTakeCard(face, anchor, destination == current)
                                   : layouts.boardStack(face, anchor, 0, destination == current);
        } else {
            // From another display each is sent as any card is, and they
            // stack once that display's Board holds them all.
            m_pendingDecks[destination->id()].append(deck);
            for (auto window = carried.crbegin(); window != carried.crend(); ++window)
                if (*window && !(*window)->isDeleted()) m_board->sendAway(*window, anchor->screen());
            QTimer::singleShot(motion(300), this, [this] { restackCarriedDecks(); });
        }
        if (!stacked) sayOnContextLine(QStringLiteral("hint"), gestureRefusalText(GestureRefusal::NoRoom));
        landTableCard(destination, face);
        return stacked;
    }
    if (destination != current) {
        // A desktop not shown holds its cards for when it is: the Stack is made as that desktop is next entered.
        m_pendingDecks[destination->id()].append(deck);
        if (source != destination)
            for (const auto &window : std::as_const(carried))
                if (window && !window->isDeleted()) KWin::effects->windowToDesktops(window, {destination});
        landTableCard(destination, face);
        return true;
    }
    if (source != destination) {
        // From another desktop the carried cards arrive as any window does, and stack once each is a card here.
        m_pendingDecks[destination->id()].append(deck);
        for (const auto &window : std::as_const(carried))
            if (window && !window->isDeleted()) KWin::effects->windowToDesktops(window, {destination});
        restackCarriedDecks();
        QTimer::singleShot(motion(300), this, [this] { restackCarriedDecks(); });
        landTableCard(destination, face);
        return true;
    }
    // Both on the desktop shown: one card out of a Stack leaves it first; a card on another display goes
    // there with its Stack; then they stack on the display of the card stacked onto.
    if (!anchor || anchor->isDeleted()) return false;
    if (one) {
        // Out of a pane's Stack, the pane keeps the rest.
        if (CardStageController *stage = stageHolding(face); stage && stage->paneHolding(face)) {
            KWin::EffectWindow *pane = stage->paneHolding(face);
            QList<KWin::EffectWindow *> rest = stage->paneStack(pane);
            rest.removeAll(face);
            stage->forgetPaneStack(pane);
            if (!rest.isEmpty()) stage->notePaneStack(pane, rest);
        } else if (CardStageController *stage = stageHolding(face)) {
            DesktopSession *session = sessionHolding(face);
            const auto key = session ? session->keyHolding(face) : std::nullopt;
            if (key) {
                SessionScope scope(this, session, *key);
                (void)stage->releaseFromStack(face);
            }
        }
    }
    DesktopSession *session = sessionHolding(anchor);
    const auto ontoKey = session ? session->keyHolding(anchor) : std::nullopt;
    if (!ontoKey) return false;
    if (stageKeyOf(face) != *ontoKey && anchor->screen())
        (void)moveCardToDisplay(face, anchor->screen(), false);
    QList<KWin::EffectWindow *> faceBack;
    for (const auto &window : std::as_const(carried))
        if (window && window != face) faceBack.append(window);
    SessionScope scope(this, session, *ontoKey);
    const bool stacked = stackOnPlaces(face, anchor, faceBack, one);
    landTableCard(destination, face);
    return stacked;
}

bool Effect::takeTableCardOut(int workspace, int card, int member)
{
    if (workspace < 0 || workspace >= m_tableWorkspaces.size() || card < 0
        || card >= m_tableWorkspaces[workspace].cards.size()) return false;
    const TableCard &held = m_tableWorkspaces[workspace].cards[card];
    if (member < 0 || member >= held.windows.size() || held.windows.size() < 2) return false;
    KWin::EffectWindow *window = held.windows[member];
    if (!window || window->isDeleted()) return false;
    KWin::VirtualDesktop *desktop = m_tableWorkspaces[workspace].desktop;
    // A Stack still waiting to be made there loses that card from its deck.
    bool pending = false;
    for (auto &decks : m_pendingDecks) {
        for (auto &deck : decks)
            if (deck.removeAll(window) > 0) pending = true;
        decks.removeIf([](const auto &deck) { return deck.size() < 2; });
    }
    bool released = pending;
    if (DesktopSession *held = desktop ? sessionFor(desktop) : nullptr; held && !held->layouts->boardHolding(window).isEmpty()) {
        SessionScope scope(this, held, held->layouts->boardHolding(window));
        released = held->layouts->boardTakeCard(window, nullptr, desktop == KWin::effects->currentDesktop()) || released;
    }
    DesktopSession *session = sessionHolding(window);
    const auto key = session ? session->keyHolding(window) : std::nullopt;
    if (key) {
        SessionScope scope(this, session, *key);
        released = m_cardStage->releaseFromStack(window) || released;
    }
    if (!released) qInfo() << "Kadunce could not take a card out of its Stack in Table";
    landTableCard(desktop, window);
    return released;
}

void Effect::moveTableView(int workspace, int card, KWin::VirtualDesktop *destination, int member)
{
    // Those that share a view on a Board go together, and share one there. A
    // card drawn out of its Stack goes alone.
    if (workspace < 0 || workspace >= m_tableWorkspaces.size() || card < 0 || card >= m_tableWorkspaces[workspace].cards.size()) return;
    const TableCard moved = m_tableWorkspaces[workspace].cards[card];
    const QPointer<KWin::VirtualDesktop> source = m_tableWorkspaces[workspace].desktop;
    const QPointer<KWin::EffectWindow> face = moved.windows.value(0);
    DesktopSession *from = source ? sessionFor(source) : nullptr;
    DesktopSession *into = destination && destination != source ? sessionFor(destination) : nullptr;
    const bool alone = !m_board || !m_board->everywhere() || !face || !from || !into || (member >= 0 && moved.windows.size() > 1);
    const auto view = alone ? QList<DesktopStageController::BoardStands>() : from->layouts->boardViewOf(face);
    if (view.size() > 1) {
        into->layouts->boardKeepTogether(view);
        qInfo() << "Kadunce" << Revision << "Table takes the" << view.size() << "windows of a view with" << logNameOf(face);
    }
    const QVariantMap carried = m_tableCarried;
    // Each goes with its Stack; the one in the hand last, so Table lands on it.
    QList<QPointer<KWin::EffectWindow>> going;
    for (const auto &one : view)
        if (one.window && !moved.windows.contains(one.window)) going.append(one.window);
    for (const auto &window : std::as_const(going)) {
        for (int at = 0; workspace < m_tableWorkspaces.size() && at < m_tableWorkspaces[workspace].cards.size(); ++at) {
            if (m_tableWorkspaces[workspace].desktop != source || !m_tableWorkspaces[workspace].cards[at].windows.contains(window)) continue;
            moveTableCard(workspace, at, destination);
            break;
        }
    }
    m_tableCarried = carried;
    for (int row = 0; row < m_tableWorkspaces.size(); ++row)
        for (int at = 0; m_tableWorkspaces[row].desktop == source && at < m_tableWorkspaces[row].cards.size(); ++at)
            if (face && m_tableWorkspaces[row].cards[at].windows.contains(face)) {
                moveTableCard(row, at, destination, member);
                return;
            }
}

} // namespace Kadunce
