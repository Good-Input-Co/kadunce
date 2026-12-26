/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// Saved layouts: reading the desk on the workspace shown as groups of
// applications, each with the display it stands on and a pane's shape, and
// arranging a desk from groups as the requester launches what is not running
// (SavedLayout.h, docs/REQUESTS.md § Saved layouts).
#include "EffectInternal.h"
#include "NewWindowApps.h"

#include <options.h>

#include <QDBusArgument>
#include <QTimer>

#include <functional>
#include <memory>

namespace Kadunce
{

// The display a group of the run stands on: the one kept with it while it
// is connected, else the display the layout was asked on.
static QString displayOfGroup(const std::optional<SavedLayouts::LayoutRun> &run, int group, const QString &asked)
{
    const QString kept = run && group >= 0 ? run->groups().value(group).display : QString();
    if (kept.isEmpty()) return asked;
    QStringList connected, used;
    for (const KWin::LogicalOutput *output : KWin::effects->screens()) connected.append(output->name());
    for (const auto &each : run->groups()) used.append(each.display);
    const QString standing = SavedLayouts::displayStandingFor(kept, connected, used);
    return !standing.isEmpty() && screenNamed(standing) ? standing : asked;
}

QString Effect::layoutAppIdentity(KWin::EffectWindow *window, bool anyDesktop) const
{
    if (!isApplicationWindow(window, anyDesktop) || !window->isNormalWindow() || dependentLead(window)) return {};
    // Only an application that can be launched again has a desktop id.
    QString app = applicationIdentity(window);
    if (app.endsWith(QStringLiteral(".desktop"))) app.chop(8);
    return !app.isEmpty() && KService::serviceByDesktopName(app) ? app : QString();
}

KWin::LogicalOutput *Effect::layoutDisplay() const
{
    // The display in use, as the dock or a touch last left it: asking from a
    // popup on another display must not read that one.
    if (KWin::LogicalOutput *inUse = screenNamed(inUseKey()); inUse && m_cardsOnEveryDisplay) return inUse;
    return KWin::effects->activeScreen();
}

QVariantMap Effect::currentLayout()
{
    if (!callerMayDrive()) return {};
    KWin::VirtualDesktop *desktop = KWin::effects->currentDesktop();
    KWin::LogicalOutput *inUse = layoutDisplay();
    QSet<const KWin::EffectWindow *> counted;
    const auto stack = KWin::effects->stackingOrder();
    const auto onDesk = [desktop](const KWin::EffectWindow *window, const KWin::LogicalOutput *output) {
        return window && !window->isDeleted() && window->screen() == output && desktop
            && window->isOnDesktop(desktop) && !window->isOnAllDesktops();
    };
    // An entry of windows not yet counted: their applications, the display,
    // and where the first of them is drawn on it.
    const auto entryOf = [this, &counted](const QList<KWin::EffectWindow *> &members, KWin::LogicalOutput *output) {
        SavedLayouts::Entry entry;
        entry.display = output->name();
        const QRectF area(output->geometry());
        for (KWin::EffectWindow *member : members) {
            if (!member || counted.contains(member)) continue;
            counted.insert(member);
            const QRectF frame(member->frameGeometry());
            if (entry.apps.isEmpty() && area.width() > 0 && area.height() > 0)
                entry.picture = {(frame.x() - area.x()) / area.width(), (frame.y() - area.y()) / area.height(),
                                 frame.width() / area.width(), frame.height() / area.height()};
            entry.apps.append(layoutAppIdentity(member));
        }
        return entry;
    };
    // One display's desk: its cards left to right, then its panes, then any
    // other window, front-most first.
    const auto read = [&](KWin::LogicalOutput *output) {
        QList<SavedLayouts::Entry> entries;
        QList<SavedLayouts::Entry> paneEntries;
        if (output && m_currentSession) {
            // A pane's Stack is the pane and the cards waiting behind it, as a
            // display showing its layout keeps one, read from the stage holding
            // it; front-most pane first. Its shape is the layout's own.
            for (const auto &place : m_desktopStage->boardSaved(output->name())) {
                auto entry = entryOf(place.windows, output);
                if (entry.apps.isEmpty()) continue;
                entry.pane = true;
                entry.run = place.run;
                entry.shape = {place.shape.x, place.shape.y, place.shape.width, place.shape.height};
                entry.shown = place.inView();
                // One out of view is parked somewhere that says nothing.
                if (!entry.shown) entry.picture = {};
                paneEntries.append(entry);
            }
            const auto panes = m_desktopStage->panesOn(output->name());
            const auto shapes = m_desktopStage->paneShapesOn(output->name());
            for (auto it = stack.crbegin(); it != stack.crend(); ++it) {
                KWin::EffectWindow *pane = *it;
                if (!onDesk(pane, output) || counted.contains(pane) || !m_desktopStage->managesWindow(pane)) continue;
                SessionScope scope(this, m_currentSession, stageKeyOf(pane));
                SavedLayouts::Entry entry = entryOf(QList<KWin::EffectWindow *>{pane} + m_cardStage->paneStack(pane), output);
                for (int index = 0; index < panes.size() && std::size_t(index) < shapes.size(); ++index) {
                    if (panes.at(index).data() != pane) continue;
                    const BentoRect &shape = shapes[std::size_t(index)];
                    entry.pane = true;
                    entry.shape = {shape.x, shape.y, shape.width, shape.height};
                    entry.shown = true;
                }
                paneEntries.append(entry);
            }
            // The cards on the display, left to right, each Stack front
            // first; those waiting behind a pane went with it.
            {
                SessionScope scope(this, m_currentSession, stageKeyFor(output));
                // The card in use is the one seen, where no pane covers it.
                KWin::EffectWindow *inUseCard = paneEntries.isEmpty() ? m_cardStage->activeCardIdentity() : nullptr;
                for (const auto &members : m_cardStage->rowEntries()) {
                    QList<KWin::EffectWindow *> here;
                    for (KWin::EffectWindow *member : members)
                        if (onDesk(member, output)) here.append(member);
                    auto entry = entryOf(here, output);
                    if (entry.apps.isEmpty()) continue;
                    entry.shown = inUseCard && here.contains(inUseCard);
                    entries.append(entry);
                }
            }
            // Then any card that row did not hold, with its Stack, from the
            // stage holding it.
            for (auto it = stack.crbegin(); it != stack.crend(); ++it) {
                KWin::EffectWindow *card = *it;
                if (!onDesk(card, output) || counted.contains(card)) continue;
                SessionScope scope(this, m_currentSession, stageKeyOf(card));
                if (m_cardStage->liveCardIndex(card) < 0) continue;
                const auto members = m_cardStage->stackFrontToBack(card);
                entries.append(entryOf(members.isEmpty() ? QList<KWin::EffectWindow *>{card} : members, output));
            }
        }
        entries.append(paneEntries);
        // Then windows that are neither, front-most first.
        for (auto it = stack.crbegin(); output && it != stack.crend(); ++it) {
            KWin::EffectWindow *window = *it;
            if (!onDesk(window, output) || counted.contains(window)) continue;
            auto entry = entryOf({window}, output);
            entry.shown = !window->isMinimized();
            entries.append(entry);
        }
        return entries;
    };
    // The display in use first, then every other, left to right.
    QList<KWin::LogicalOutput *> displays = KWin::effects->screens();
    std::stable_sort(displays.begin(), displays.end(), [inUse](KWin::LogicalOutput *a, KWin::LogicalOutput *b) {
        if ((a == inUse) != (b == inUse)) return a == inUse;
        return a->geometry().x() < b->geometry().x();
    });
    QList<SavedLayouts::Entry> here;
    QList<SavedLayouts::Entry> everywhere;
    for (KWin::LogicalOutput *display : std::as_const(displays)) {
        const auto entries = read(display);
        if (display == inUse) here = entries;
        everywhere.append(entries);
    }
    qInfo() << "Kadunce" << Revision << "read the desk:" << here.size() << "entries on"
            << (inUse ? inUse->name() : QString()) << "and" << everywhere.size() << "on every display";
    const auto marshalled = [](const QList<SavedLayouts::Group> &groups) {
        QDBusArgument argument;
        argument.beginArray(qMetaTypeId<QVariantMap>());
        for (const auto &group : groups) argument << SavedLayouts::toVariant(group);
        argument.endArray();
        return QVariant::fromValue(argument);
    };
    QDBusArgument shown;
    shown.beginArray(qMetaTypeId<QVariantMap>());
    for (KWin::LogicalOutput *display : std::as_const(displays)) {
        const QRectF area(display->geometry());
        shown << QVariantMap{{QStringLiteral("name"), display->name()}, {QStringLiteral("x"), area.x()},
                             {QStringLiteral("y"), area.y()}, {QStringLiteral("width"), area.width()},
                             {QStringLiteral("height"), area.height()}, {QStringLiteral("inUse"), display == inUse}};
    }
    shown.endArray();
    return {
        {QStringLiteral("workspace"), desktop ? desktop->id() : QString()},
        {QStringLiteral("groups"), marshalled(SavedLayouts::deskGroups(here))},
        {QStringLiteral("everywhere"), marshalled(SavedLayouts::deskGroups(everywhere))},
        {QStringLiteral("displays"), QVariant::fromValue(shown)},
    };
}

QVariantMap Effect::arrangeLayout(const QString &requestToken, const QList<QVariantMap> &requested)
{
    if (!callerMayDrive()) return {};
    const auto refused = [](const QString &reason) {
        return QVariantMap{{QStringLiteral("accepted"), false}, {QStringLiteral("reason"), reason}};
    };
    // One arrangement at a time, and never during a bring-back.
    if (m_layoutRun || m_bringBack) return refused(QStringLiteral("busy"));
    const auto groups = SavedLayouts::groupsFrom(requested);
    if (requestToken.isEmpty() || groups.isEmpty()) return refused(QStringLiteral("empty"));
    // Front-most first, a shown one before a minimized one. One that stands
    // on another workspace stays there while its application opens another.
    QList<SavedLayouts::OpenWindow> open;
    const auto stack = KWin::effects->stackingOrder();
    for (const bool minimized : {false, true}) {
        for (auto it = stack.crbegin(); it != stack.crend(); ++it) {
            KWin::EffectWindow *window = *it;
            if (!window || window->isDeleted() || window->isMinimized() != minimized) continue;
            if (const QString app = layoutAppIdentity(window, true); !app.isEmpty())
                open.append({app, windowIdentity(window), !window->isOnCurrentDesktop()});
        }
    }
    const auto plan = SavedLayouts::planArrangement(groups, open);
    KWin::VirtualDesktop *desktop = KWin::effects->currentDesktop();
    KWin::LogicalOutput *output = layoutDisplay();
    m_layoutDesktop = desktop ? desktop->id() : QString();
    m_layoutOutput = output ? output->name() : QString();
    m_layoutReadySince.clear();
    m_layoutSent.clear();
    forgetBroughtOver();
    m_broughtOver = SavedLayouts::BroughtOver{requestToken, m_layoutDesktop, {}};
    m_layoutRun.emplace(requestToken, plan);
    m_layoutRun->startedMs = steadyMs();
    // An application called forward on another workspace while the layout opens
    // comes here: KWin showing that workspace instead would leave the layout.
    if (const auto policy = KWin::options->activationDesktopPolicy(); policy == KWin::Options::SwitchToOtherDesktop) {
        KWin::options->setActivationDesktopPolicy(KWin::Options::BringToCurrentDesktop);
        m_layoutRun->whileItLasts = std::shared_ptr<void>(nullptr, [policy](void *) {
            if (KWin::options) KWin::options->setActivationDesktopPolicy(policy);
        });
    }
    const auto generation = ++m_layoutGeneration;
    QTimer::singleShot(LayoutWaitMs, this, [this, generation] {
        if (generation == m_layoutGeneration && m_layoutRun) m_layoutRun->expire();
    });
    // Windows already open go to their places from the next turn, after
    // the reply, and the run is looked at until it is over.
    QTimer::singleShot(0, this, [this, generation] {
        if (generation == m_layoutGeneration) settleLayout();
    });
    qInfo() << "Kadunce" << Revision << "arranges a layout of" << groups.size() << "groups;"
            << plan.launch.size() << "apps to launch," << plan.again.size() << "of them as another window,"
            << plan.alreadyOpen.size() << "already open here";
    QStringList newWindow;
    for (const QString &app : plan.again)
        if (offersNewWindow(app)) newWindow.append(app);
    return {
        {QStringLiteral("accepted"), true},
        {QStringLiteral("launch"), plan.launch},
        {QStringLiteral("newWindow"), newWindow},
        {QStringLiteral("alreadyOpen"), plan.alreadyOpen},
    };
}

void Effect::cancelLayout(const QString &requestToken)
{
    if (!callerMayDrive()) return;
    if (!m_layoutRun || m_layoutRun->token() != requestToken) return;
    m_layoutRun->expire();
}

bool Effect::claimLayoutWindow(KWin::EffectWindow *window)
{
    if (!m_layoutRun || !window) return false;
    const QString app = layoutAppIdentity(window);
    const QString id = windowIdentity(window);
    if (app.isEmpty() || !m_layoutRun->claim(app, id)) return false;
    m_layoutRun->cameMs = steadyMs();
    const auto claimed = m_layoutRun->slotFor(id);
    qInfo() << "Kadunce" << Revision << "layout claims" << logNameOf(window) << "on" << (window->screen() ? window->screen()->name() : QString())
            << "for display" << displayOfGroup(m_layoutRun, claimed ? claimed->group : -1, m_layoutOutput);
    // The window goes to the layout's workspace and display before it is
    // admitted anywhere, so it arrives there as a card.
    KWin::VirtualDesktop *desktop = m_layoutDesktop.isEmpty()
        ? nullptr : KWin::VirtualDesktopManager::self()->desktopForId(m_layoutDesktop);
    if (desktop && (!window->isOnDesktop(desktop) || window->isOnAllDesktops()))
        KWin::effects->windowToDesktops(window, {desktop});
    const auto slot = m_layoutRun->slotFor(id);
    KWin::LogicalOutput *output = screenNamed(displayOfGroup(m_layoutRun, slot ? slot->group : -1, m_layoutOutput));
    if (output && window->window() && window->screen() != output) window->window()->sendToOutput(output);
    qInfo() << "Kadunce" << Revision << "layout sent" << logNameOf(window) << "to" << (window->screen() ? window->screen()->name() : QString());
    // On a workspace left before it opened, nothing there admits it as a card:
    // standing on that workspace and display is its place, and the workspace
    // takes it as a card when it is next shown.
    if (desktop && desktop != KWin::effects->currentDesktop()) (void)m_layoutRun->admitted(id);
    return true;
}

void Effect::completeLayoutForWindow(KWin::EffectWindow *window)
{
    // The next look at the run brings it to its place.
    if (m_layoutRun && window) (void)m_layoutRun->admitted(windowIdentity(window));
}

bool Effect::layoutWindowSettled(KWin::EffectWindow *window, KWin::LogicalOutput *output,
                                 KWin::VirtualDesktop *desktop)
{
    if (window->screen() != output || !window->isOnDesktop(desktop) || window->desktops().size() != 1) return false;
    if (desktop != KWin::effects->currentDesktop() || !m_currentSession) return true;
    SessionScope scope(this, m_currentSession, stageKeyFor(output));
    // One that fills the screen is no card, and is where it belongs.
    if (window->isFullScreen()) return true;
    // A display that holds cards takes it as one; a pane keeps its layout.
    if (!m_cardStage->canOwnCards(output) && !(m_board && m_board->isOn(output))) return true;
    return m_cardStage->liveCardIndex(window) >= 0 || m_desktopStage->managesWindow(window);
}

void Effect::bringLayoutWindowsOver()
{
    // An application open on another workspace opens another window for the
    // layout where it can. One that calls the window it has forward instead,
    // or opens none in time, keeps a single window, and that one comes over.
    const qint64 now = steadyMs();
    KWin::VirtualDesktop *desktop = KWin::VirtualDesktopManager::self()->desktopForId(m_layoutDesktop);
    if (!desktop) desktop = KWin::effects->currentDesktop();
    for (const auto &slot : m_layoutRun->opensAnother()) {
        KWin::EffectWindow *window = nullptr;
        for (KWin::EffectWindow *candidate : KWin::effects->stackingOrder())
            if (candidate && !candidate->isDeleted() && windowIdentity(candidate) == slot.elsewhere) window = candidate;
        if (!window) continue;
        const qint64 called = m_layoutRun->calledForward.value(slot.elsewhere, now);
        const qint64 waited = now - (slot.further ? std::max(m_layoutRun->startedMs, m_layoutRun->cameMs) : m_layoutRun->startedMs);
        if (!window->isOnDesktop(desktop) && now - called < LayoutCalledMs
            && waited < (offersNewWindow(slot.appId) ? LayoutNewWindowMs : LayoutAnotherMs)) continue;
        if (!m_layoutRun->bringOver(slot.elsewhere)) continue;
        const auto desktops = window->desktops();
        noteBroughtOver(window);
        qInfo() << "Kadunce" << Revision << "layout brings" << logNameOf(window) << "over from workspace"
                << (desktops.isEmpty() ? QString() : desktops.first()->name()) << "on"
                << (window->screen() ? window->screen()->name() : QString()) << "after" << waited << "ms: no other window of it opened";
    }
    // One that keeps to a single window leaves its further places empty.
    const qint64 quiet = now - std::max(m_layoutRun->startedMs, m_layoutRun->cameMs);
    for (const auto &slot : m_layoutRun->opensFurther()) {
        if (quiet < (offersNewWindow(slot.appId) ? LayoutNewWindowMs : LayoutAnotherMs)) continue;
        qInfo() << "Kadunce" << Revision << "layout goes on without a further window of" << slot.appId;
        m_layoutRun->doWithout(slot);
    }
}

void Effect::settleLayout()
{
    if (!m_layoutRun) return;
    bringLayoutWindowsOver();
    // Only what the layout asked for comes here; the person's own calls go where they go.
    if (m_layoutRun->opensAnother().isEmpty()) m_layoutRun->whileItLasts.reset();
    KWin::VirtualDesktop *desktop = m_layoutDesktop.isEmpty()
        ? nullptr : KWin::VirtualDesktopManager::self()->desktopForId(m_layoutDesktop);
    if (!desktop) desktop = KWin::effects->currentDesktop();
    const qint64 now = steadyMs();
    bool placedAny = false;
    // Nothing moves while a window is carried; the run waits for the hand.
    const bool held = m_carriedWindow || m_nativeCarry || m_releasing;
    for (const auto &slot : m_layoutRun->ready()) {
        if (held) break;
        KWin::EffectWindow *window = nullptr;
        for (KWin::EffectWindow *candidate : KWin::effects->stackingOrder())
            if (candidate && !candidate->isDeleted() && windowIdentity(candidate) == slot.windowId) window = candidate;
        for (auto &away : m_signInAway) away.byLayout |= window && away.window == window;
        // Each window goes to the display its group stood on.
        KWin::LogicalOutput *output = screenNamed(displayOfGroup(m_layoutRun, slot.group, m_layoutOutput));
        if (!output) output = KWin::effects->activeScreen();
        const qint64 since = m_layoutReadySince.value(slot.windowId, now);
        m_layoutReadySince.insert(slot.windowId, since);
        bool placed = false;
        bool settled = !window || !output || !desktop;
        if (!settled && layoutWindowSettled(window, output, desktop)) {
            placed = settled = true;
        } else if (!settled && !m_layoutSent.contains(slot.windowId)) {
            // Sent once: to the layout's workspace, out of the minimized
            // windows, and then as a placement request's window to the
            // middle of the display, which makes it a card there.
            m_layoutSent.insert(slot.windowId);
            const auto noted = [&slot](const auto &each) { return each.windowId == slot.windowId; };
            if (slot.here && window->screen() != output && window->isOnDesktop(desktop) && window->desktops().size() == 1 && m_broughtOver
                && std::none_of(m_broughtOver->windows.cbegin(), m_broughtOver->windows.cend(), noted)) noteBroughtOver(window, true);
            if (!window->isOnDesktop(desktop) || window->desktops().size() != 1) {
                const qsizetype before = window->desktops().size();
                KWin::effects->windowToDesktops(window, {desktop});
                // Traced: a window already open was left on two workspaces.
                qInfo() << "Kadunce" << Revision << "layout moved" << logNameOf(window) << "to its workspace:"
                        << before << "workspaces before," << window->desktops().size() << "after";
            }
            if (window->isMinimized() && window->window()) window->window()->setMinimized(false);
            // Held as a pane or a card on another display, as a window that
            // opens where its app last was is taken there before it can move,
            // it is let go there first; placed while held, it stays.
            if (window->screen() != output && m_currentSession && desktop == KWin::effects->currentDesktop()) {
                SessionScope there(this, m_currentSession, stageKeyFor(window->screen()));
                if (CardStageController *own = stageHolding(window)) {
                    (void)own->releaseCard(window);
                } else if (m_desktopStage->managesWindow(window)) {
                    m_desktopStage->releaseWindow(window);
                    for (const auto &display : m_currentSession->displays)
                        display.second->cards->paneLeftWithoutCard(window);
                }
                qInfo() << "Kadunce" << Revision << "layout lets" << logNameOf(window) << "go from"
                        << (window->screen() ? window->screen()->name() : QString()) << "for" << output->name();
            }
            if (desktop == KWin::effects->currentDesktop() && m_currentSession && m_board && m_board->isOn(output)) {
                // A Board takes it as one that opens there, at the size of
                // its place: shown first as a lone card, it would be asked
                // for two sizes at once, and an app may keep the wrong one.
                if (window->window() && window->screen() != output) window->window()->sendToOutput(output);
                SessionScope scope(this, m_currentSession, stageKeyFor(output));
                if (!m_desktopStage->handleWindowAdded(window))
                    qInfo() << "Kadunce" << Revision << "layout could not place" << logNameOf(window) << "on the Board of" << output->name();
                observeCardOwnership();
            } else if (desktop == KWin::effects->currentDesktop() && m_currentSession) {
                bool ownsCards = false;
                {
                    SessionScope scope(this, m_currentSession, stageKeyFor(output));
                    ownsCards = m_cardStage->canOwnCards(output);
                }
                const QRectF area(output->geometry());
                const QPointF point = area.center();
                const PlacementAim aim = Kadunce::placementAim({{output->name(), area, ownsCards}}, point);
                if (aim.kind != PlacementAimKind::None && !placeWindow(window, aim, point))
                    qInfo() << "Kadunce" << Revision << "layout could not place" << logNameOf(window) << "on"
                            << output->name() << "from" << (window->screen() ? window->screen()->name() : QString());
            } else if (window->window() && window->screen() != output) {
                window->window()->sendToOutput(output);
            }
        } else if (!settled && now - since > LayoutSettleMs) {
            settled = true;
            // One no Board can hold, as too large for it, stands there as it is.
            placed = m_board && m_board->isOn(output) && window->screen() == output && window->isOnDesktop(desktop) && !window->isMinimized();
            // Which of layoutWindowSettled's conditions held it back.
            int card = -2;
            bool managed = false;
            if (desktop == KWin::effects->currentDesktop() && m_currentSession) {
                SessionScope scope(this, m_currentSession, stageKeyFor(output));
                card = m_cardStage->canOwnCards(output) ? m_cardStage->liveCardIndex(window) : -3;
                managed = m_desktopStage->managesWindow(window);
            }
            qInfo() << "Kadunce" << Revision << (placed ? "layout leaves" : "layout missed") << logNameOf(window) << "on"
                    << (window->screen() ? window->screen()->name() : QString()) << "for" << output->name()
                    << "on its workspace" << window->isOnDesktop(desktop) << "everywhere" << window->isOnAllDesktops()
                    << "shown" << (desktop == KWin::effects->currentDesktop()) << "card" << card << "managed" << managed
                    << "minimized" << window->isMinimized() << "full screen" << window->isFullScreen()
                    << "frame" << window->frameGeometry();
        }
        if (!settled || !m_layoutRun->settle(slot.windowId, placed)) continue;
        placedAny = placedAny || placed;
        Q_EMIT layoutAppPlaced(m_layoutRun->token(), slot.appId, placed);
    }
    // Stacks form as their apps come; the row is put in order at the end.
    if (placedAny) arrangeLayoutCards(false);
    if (!m_layoutRun->finished()) {
        const auto generation = m_layoutGeneration;
        QTimer::singleShot(LayoutTickMs, this, [this, generation] {
            if (generation == m_layoutGeneration) settleLayout();
        });
        return;
    }
    arrangeLayoutCards(true);
    const QString token = m_layoutRun->token();
    const int placed = m_layoutRun->placed();
    const int missed = m_layoutRun->missed();
    m_layoutRun.reset();
    m_layoutReadySince.clear();
    m_layoutSent.clear();
    ++m_layoutGeneration;
    qInfo() << "Kadunce" << Revision << "arranged a layout:" << placed << "apps placed," << missed << "missed";
    forEachSession([this] { m_desktopStage->boardKeepPlaceOf(nullptr); });
    checkBroughtOver();
    if (m_broughtOver && m_broughtOver->windows.isEmpty()) m_broughtOver.reset();
    if (m_broughtOver)
        for (auto &each : m_broughtOver->windows)
            for (KWin::EffectWindow *window : KWin::effects->stackingOrder())
                if (!window->isDeleted() && window->screen() && windowIdentity(window) == each.windowId) each.stands = window->screen()->name();
    if (m_broughtOver)
        for (auto &board : m_broughtOver->boards)
            // Shown while the layout still opened, it may have been arranged.
            if (const auto session = m_sessions.find(board.desktop); session != m_sessions.end() && (!board.shown || board.desktop == m_broughtOver->desktop)) {
                SessionScope scope(this, session->second.get());
                board.left = boardStood(board.display);
            }
    if (m_broughtOver)
        QTimer::singleShot(BroughtOverMs, this, [this, generation = m_layoutGeneration] { if (generation == m_layoutGeneration) forgetBroughtOver(); });
    Q_EMIT layoutFinished(token, placed, missed);
    if (m_broughtOver) Q_EMIT layoutBroughtOverChanged();
}

QList<KWin::EffectWindow *> Effect::stackHolding(KWin::EffectWindow *window)
{
    // Front to back, itself among them; none where it stands alone.
    DesktopSession *holder = sessionHolding(window);
    if (!holder) return {};
    SessionScope scope(this, holder, stageKeyOf(window));
    KWin::EffectWindow *front = m_desktopStage->boardFrontOf(window);
    QList<KWin::EffectWindow *> stack = m_desktopStage->boardBehind(front ? front : window);
    if (!stack.isEmpty()) stack.prepend(front ? front : window);
    else if (m_cardStage->liveCardIndex(window) >= 0) stack = m_cardStage->stackFrontToBack(window);
    return stack.size() > 1 ? stack : QList<KWin::EffectWindow *>{};
}

void Effect::noteBroughtOver(KWin::EffectWindow *window, bool toDisplay)
{
    if (!m_broughtOver) return;
    SavedLayouts::BroughtOver::Each from{windowIdentity(window), {}, window->screen() ? window->screen()->name() : QString(), window->isMinimized(), {}, {}, {}};
    // Called forward it stands on the layout's workspace as well by now; where
    // it stands on that alone, it was noted as it was called or never was away.
    for (const KWin::VirtualDesktop *desktop : window->desktops())
        if (desktop->id() != m_broughtOver->desktop) from.desktops.append(desktop->id());
    // One that only changes displays goes back on the layout's own workspace.
    if (from.desktops.isEmpty() && toDisplay) from.desktops.append(m_broughtOver->desktop);
    if (from.desktops.isEmpty() || window->isOnAllDesktops()) return;
    m_broughtOver->windows.removeIf([&from](const auto &each) { return each.windowId == from.windowId; });
    for (const KWin::EffectWindow *member : stackHolding(window)) from.stack.append(windowIdentity(member));
    if (DesktopSession *holder = sessionHolding(window)) {
        SessionScope scope(this, holder, stageKeyOf(window));
        // Its whole Board, before the first of them leaves it; one still to be
        // put back is taken on as it is to stand.
        const QString on = m_desktopStage->boardHolding(window);
        for (const auto &[desktop, session] : m_sessions) {
            const auto its = [&](const auto &board) { return board.desktop == desktop && board.display == on; };
            if (session.get() != holder || on.isEmpty() || std::any_of(m_broughtOver->boards.cbegin(), m_broughtOver->boards.cend(), its)) continue;
            const auto waiting = std::find_if(m_boardsBack.begin(), m_boardsBack.end(), its);
            m_broughtOver->boards.append({desktop, on, waiting == m_boardsBack.end() ? boardStood(on) : waiting->places, {}, false});
            m_boardsBack.removeIf(its);
        }
        m_desktopStage->boardKeepPlaceOf(window);
    } else {
        from.frame = window->frameGeometry();
    }
    m_broughtOver->windows.append(from);
    connect(KWin::effects, &KWin::EffectsHandler::windowClosed, this, &Effect::checkBroughtOver, Qt::UniqueConnection);
    connect(KWin::VirtualDesktopManager::self(), &KWin::VirtualDesktopManager::desktopRemoved, this, &Effect::checkBroughtOver, Qt::UniqueConnection);
    connect(KWin::effects, &KWin::EffectsHandler::desktopChanged, this, &Effect::checkBroughtOver, Qt::UniqueConnection);
    connect(window, &KWin::EffectWindow::windowDesktopsChanged, this, &Effect::checkBroughtOver, Qt::UniqueConnection);
    if (window->window()) connect(window->window(), &KWin::Window::outputChanged, this, &Effect::checkBroughtOver, Qt::UniqueConnection);
}

QList<SavedLayouts::Stood> Effect::boardStood(const QString &display) const
{
    QList<SavedLayouts::Stood> stood;
    for (const auto &place : m_desktopStage->boardSaved(display)) {
        QStringList ids;
        for (KWin::EffectWindow *window : place.windows) ids.append(windowIdentity(window));
        stood.append({ids, place.run, {place.shape.x, place.shape.y, place.shape.width, place.shape.height}, place.inView()});
    }
    return stood;
}

void Effect::standBoardsBack(int tries)
{
    // Once its workspace and its display are both there; asked again when
    // either comes. It takes neither the keys nor the view anywhere.
    const auto generation = ++m_boardsBackGeneration;
    const KWin::VirtualDesktop *current = KWin::effects->currentDesktop();
    if (!current || !m_currentSession) return;
    bool again = false, waits = m_layoutRun.has_value();
    const auto done = [&](SavedLayouts::BroughtOver::Board &board) {
        if (!KWin::VirtualDesktopManager::self()->desktopForId(board.desktop)) return true;
        KWin::LogicalOutput *output = screenNamed(board.display);
        if (board.desktop != current->id()) return false;
        // Shown without its display, its windows are arranged on another.
        if (!output) return true;
        // A hand moving a window there leaves it to the hand.
        if (m_carriedWindow || m_nativeCarry || m_releasing) return true;
        SessionScope scope(this, m_currentSession, stageKeyFor(output));
        const auto stands = boardStood(board.display);
        if (waits || m_desktopStage->boardBusy(board.display)) {
            if (board.left && !SavedLayouts::standsTheSame(*board.left, stands)) return true;
            board.left = stands;
            return !(again = waits = true);
        }
        if (board.left && !SavedLayouts::standsTheSame(*board.left, stands)) return true;
        QSet<QString> wanted, held;
        QHash<QString, KWin::EffectWindow *> windows;
        for (KWin::EffectWindow *window : KWin::effects->stackingOrder())
            if (!window->isDeleted()) windows.insert(windowIdentity(window), window);
        for (const auto &place : std::as_const(board.places))
            for (const QString &id : place.windows)
                if (windows.contains(id)) wanted.insert(id);
        for (const auto &place : stands) held.unite(QSet<QString>(place.windows.cbegin(), place.windows.cend()));
        // Another window opened there since: each keeps the place it found.
        if (!(held - wanted).isEmpty()) return true;
        // A Stack forms as its windows come, and is not made or parted here.
        const auto kept = SavedLayouts::stoodOf(board.places, wanted);
        const bool stacked = std::all_of(kept.cbegin(), kept.cend(), [&stands](const auto &place) {
            return std::any_of(stands.cbegin(), stands.cend(), [&place](const auto &stand) { return stand.windows == place.windows; }); });
        if (held == wanted && stacked) {
            QList<DesktopStageController::BoardSavedPlace> places;
            for (const auto &place : kept) {
                places.append({{}, place.run, {place.shape.x, place.shape.y, place.shape.width, place.shape.height}});
                for (const QString &id : place.windows) places.last().windows.append(windows.value(id));
            }
            if (places.isEmpty()) return true;
            if (m_desktopStage->boardStandAs(board.display, places)) {
                // Away as its windows went back, it looks where it looked
                // before they left, and what is there has the keys.
                const auto looked = std::find_if(kept.cbegin(), kept.cend(), [](const auto &place) { return place.shown; });
                KWin::EffectWindow *active = KWin::effects->activeWindow(), *there = board.away && looked != kept.cend() ? windows.value(looked->windows.constFirst()) : nullptr;
                const bool seen = active && std::any_of(kept.cbegin(), kept.cend(), [id = windowIdentity(active)](const auto &place) { return place.shown && place.windows.contains(id); });
                if (there && !seen && (!active || m_desktopStage->boardHolding(active) == board.display)) {
                    KWin::effects->activateWindow(there);
                    m_desktopStage->boardReveal(there);
                } else if (active && m_desktopStage->boardHolding(active) == board.display)
                    m_desktopStage->boardReveal(active);
                observeCardOwnership();
                return true;
            }
        }
        again = again || tries > 0;
        return tries <= 0;
    };
    QList<SavedLayouts::BroughtOver::Board> left;
    for (auto board : std::exchange(m_boardsBack, {}))
        if (!done(board)) left.append(board);
    m_boardsBack = left;
    if (again)
        QTimer::singleShot(LayoutStandRetryMs, this, [this, tries, waits, generation] {
            if (generation == m_boardsBackGeneration) standBoardsBack(waits ? tries : tries - 1);
        });
}

void Effect::noteCalledOver(KWin::EffectWindow *window)
{
    // An application asked for another window may call the one it has forward
    // instead, and KWin adds the workspace shown to it: where it stood is
    // noted before it moves.
    if (!m_layoutRun || !m_broughtOver || window->desktops().size() < 2) return;
    const auto waiting = m_layoutRun->opensAnother();
    if (std::any_of(waiting.cbegin(), waiting.cend(), [id = windowIdentity(window)](const auto &slot) { return slot.elsewhere == id; })) noteBroughtOver(window);
}

void Effect::checkBroughtOver()
{
    // Closed, or taken elsewhere by hand since, one is not put back, nor is
    // one whose workspace is gone.
    if (!m_broughtOver) return;
    if (const KWin::VirtualDesktop *current = KWin::effects->currentDesktop())
        for (auto &board : m_broughtOver->boards) board.shown = board.shown || board.desktop == current->id();
    if (m_layoutRun) return;
    auto *manager = KWin::VirtualDesktopManager::self();
    KWin::VirtualDesktop *here = manager->desktopForId(m_broughtOver->desktop);
    // In hand it crosses displays without having been let go on one, and as
    // displays come and go KWin moves windows itself: looked at again after.
    const bool unsure = m_carriedWindow || m_nativeCarry || displaysJustChanged();
    bool again = false;
    const auto stack = KWin::effects->stackingOrder();
    const auto gone = m_broughtOver->windows.removeIf([&](const auto &each) {
        const auto found = std::find_if(stack.cbegin(), stack.cend(), [&](KWin::EffectWindow *window) {
            return !window->isDeleted() && windowIdentity(window) == each.windowId; });
        if (!here || found == stack.cend() || !(*found)->isOnDesktop(here) || (*found)->isOnAllDesktops()
            || std::none_of(each.desktops.cbegin(), each.desktops.cend(), [manager](const QString &id) { return manager->desktopForId(id); })) return true;
        // On another display while the one it stood on is there, a hand took it.
        if (each.stands.isEmpty() || !(*found)->screen() || (*found)->screen()->name() == each.stands || !screenNamed(each.stands)) return false;
        again = again || unsure;
        return !unsure;
    });
    if (again) QTimer::singleShot(1600, this, &Effect::checkBroughtOver);
    if (gone == 0) return;
    scheduleDissolve();
    Q_EMIT layoutBroughtOverChanged();
}

void Effect::forgetBroughtOver()
{
    if (!m_broughtOver) return;
    m_broughtOver.reset();
    scheduleDissolve();
    Q_EMIT layoutBroughtOverChanged();
}

QVariantMap Effect::layoutBroughtOver()
{
    if (!callerMayDrive() || !m_broughtOver || m_layoutRun || m_broughtOver->windows.isEmpty()) return {};
    QStringList names;
    for (KWin::EffectWindow *window : KWin::effects->stackingOrder())
        for (const auto &each : std::as_const(m_broughtOver->windows))
            if (!window->isDeleted() && windowIdentity(window) == each.windowId)
                // Known by nothing but its title, it isn't named.
                if (const QString name = applicationDisplayName(window); !m_namedByTitle.contains(window)) names.append(name);
    return {{QStringLiteral("token"), m_broughtOver->token}, {QStringLiteral("count"), int(m_broughtOver->windows.size())},
            {QStringLiteral("names"), names}};
}

int Effect::putBackBroughtOver(const QString &token)
{
    if (!callerMayDrive() || !m_broughtOver || m_layoutRun || token.isEmpty() || m_broughtOver->token != token
        || m_carriedWindow || m_nativeCarry || m_releasing) return 0;
    checkBroughtOver();
    const auto back = std::exchange(m_broughtOver, std::nullopt);
    // As before the layout: an app that waits for its display goes home to it.
    for (auto &away : m_signInAway) away.byLayout = false;
    const auto windowNamed = [](const QString &id) {
        for (KWin::EffectWindow *window : KWin::effects->stackingOrder())
            if (!window->isDeleted() && windowIdentity(window) == id) return window;
        return static_cast<KWin::EffectWindow *>(nullptr);
    };
    auto *manager = KWin::VirtualDesktopManager::self();
    const auto order = KWin::effects->desktops();
    // A Board nobody has arranged since is stood whole again, which returns
    // two that shared a view to it; on one that was, each finds its own place.
    for (auto board : back->boards) {
        const auto session = m_sessions.find(board.desktop);
        KWin::VirtualDesktop *desktop = manager->desktopForId(board.desktop);
        if (session == m_sessions.end() || !desktop) continue;
        QSet<QString> going, there;
        for (const auto &each : back->windows)
            if (each.desktops.contains(board.desktop) && each.display == board.display) going.insert(each.windowId);
        for (const auto &place : std::as_const(board.places))
            for (const QString &id : place.windows)
                if (KWin::EffectWindow *window = windowNamed(id); window && !going.contains(id) && window->isOnDesktop(desktop)) there.insert(id);
        SessionScope scope(this, session->second.get());
        // With its display gone, one not shown since is as it was left.
        const bool same = screenNamed(board.display) ? (board.left && SavedLayouts::standsTheSame(*board.left, boardStood(board.display))) : !board.shown;
        qInfo() << "Kadunce" << Revision << "Board on" << board.display << (same ? "is to stand as it did" : "was arranged since; each window finds its own place");
        if (!same || going.isEmpty()) continue;
        board.places = SavedLayouts::stoodOf(board.places, going + there);
        board.left.reset();
        board.away = !KWin::effects->currentDesktop() || KWin::effects->currentDesktop()->id() != board.desktop;
        m_boardsBack.removeIf([&](const auto &other) { return other.desktop == board.desktop && other.display == board.display; });
        m_boardsBack.append(board);
    }
    int count = 0;
    for (const auto &each : back->windows) {
        KWin::EffectWindow *window = windowNamed(each.windowId);
        QList<KWin::VirtualDesktop *> desktops;
        for (const QString &id : each.desktops)
            if (KWin::VirtualDesktop *desktop = manager->desktopForId(id)) desktops.append(desktop);
        if (!window || !window->window() || desktops.isEmpty()) continue;
        // Its Stack forms again as that workspace is next shown: with those
        // that go back too, and with those that stayed as far as they are
        // still together there.
        QList<QPointer<KWin::EffectWindow>> deck;
        KWin::EffectWindow *stayed = nullptr;
        for (const QString &id : each.stack) {
            KWin::EffectWindow *member = windowNamed(id);
            if (!member) continue;
            if (std::none_of(back->windows.cbegin(), back->windows.cend(), [&id](const auto &other) { return other.windowId == id; })) {
                if (!member->isOnDesktop(desktops.first()) || (stayed && !stackHolding(stayed).contains(member))) continue;
                if (!stayed) stayed = member;
            }
            deck.append(member);
        }
        // The first of a Stack goes back to its place, whoever left it last.
        if (const auto session = m_sessions.find(desktops.first()->id()); session != m_sessions.end() && deck.size() > 1 && deck.first() == window)
            for (const QString &id : each.stack)
                if (KWin::EffectWindow *member = windowNamed(id)) session->second->layouts->boardHomeGoesTo(each.display, member, window);
        auto &waiting = m_pendingDecks[desktops.first()->id()];
        if (deck.size() > 1 && !waiting.contains(deck)) waiting.append(deck);
        if (waiting.isEmpty()) m_pendingDecks.remove(desktops.first()->id());
        if (window->isOnCurrentDesktop() && !desktops.contains(KWin::effects->currentDesktop())) sendAway(window, int(order.indexOf(desktops.first()) - order.indexOf(KWin::effects->currentDesktop())), nullptr);
        KWin::effects->windowToDesktops(window, desktops);
        // Told of it first, the Board still holding it doesn't take it back.
        if (KWin::LogicalOutput *display = screenNamed(each.display); display && window->screen() != display) {
            if (m_board) m_board->sendAway(window, display);
            else window->window()->sendToOutput(display);
        }
        if (each.frame.isValid() && screenNamed(each.display) && !window->isFullScreen() && window->window()->maximizeMode() == KWin::MaximizeRestore) window->window()->moveResize(each.frame);
        if (each.minimized) window->window()->setMinimized(true);
        // Unplugged since, its display takes it back once it is there again;
        // the one the layout stood it on no longer does.
        if (const auto left = m_sessions.find(back->desktop); left != m_sessions.end()) left->second->layouts->boardReturnsTo(QString(), window);
        if (const auto home = m_sessions.find(desktops.first()->id()); home != m_sessions.end() && !screenNamed(each.display))
            home->second->layouts->boardReturnsTo(each.display, window);
        ++count;
    }
    // Put back onto the workspace shown, a Stack forms once its windows stand.
    QTimer::singleShot(motion(300), this, [this] { restackCarriedDecks(); });
    if (!m_boardsBack.isEmpty()) {
        const auto soon = [this] { QTimer::singleShot(LayoutStandRetryMs, this, [this] { standBoardsBack(LayoutStandTries); }); };
        if (!m_boardsBackWaits) {
            m_boardsBackWaits = true;
            connect(KWin::effects, &KWin::EffectsHandler::desktopChanged, this, soon);
            connect(KWin::effects, &KWin::EffectsHandler::screenAdded, this, soon);
        }
        soon();
    }
    qInfo() << "Kadunce" << Revision << "put back" << count << "windows a layout brought over";
    scheduleDissolve();
    observeCardOwnership();
    Q_EMIT layoutBroughtOverChanged();
    return count;
}

void Effect::arrangeLayoutCards(bool order)
{
    if (!m_layoutRun) return;
    // Put in order at the end, a Stack Cards could not form yet, as while
    // Search is still leaving, is tried again until it stands.
    const auto generation = ++m_layoutStandGeneration;
    // Display by display, the one the layout was asked on last, so that its
    // first group is the one in use at the end.
    QHash<QString, QSet<int>> groupsOn;
    QStringList names;
    for (int group = 0; group < m_layoutRun->groups().size(); ++group) {
        const QString name = displayOfGroup(m_layoutRun, group, m_layoutOutput);
        if (!groupsOn.contains(name)) names.append(name);
        groupsOn[name].insert(group);
    }
    if (names.removeAll(m_layoutOutput) > 0) names.append(m_layoutOutput);
    QStringList boards;
    for (const QString &name : std::as_const(names)) {
        if (KWin::LogicalOutput *output = screenNamed(name); output && m_board && m_board->isOn(output)) {
            standLayoutOnBoard(name, m_layoutRun->stood(groupsOn[name]), m_layoutDesktop, order, order ? LayoutStandTries : 0, generation);
            boards.append(name);
            continue;
        }
        // The card that was seen on the display is the one in use there.
        QString seen;
        for (int group = 0; seen.isEmpty() && group < m_layoutRun->groups().size(); ++group)
            if (const auto &kept = m_layoutRun->groups().at(group); groupsOn[name].contains(group) && kept.shown && !kept.pane)
                seen = m_layoutRun->frontOf(group);
        standLayout(m_layoutRun->entries(&groupsOn[name]), name, m_layoutDesktop, order,
                    order ? LayoutStandTries : 0, generation, seen);
    }
    if (!order) return;
    // Then each display's panes take the shapes kept for them. A display is
    // stood whole: every pane of the layout there, and no other.
    QHash<int, QString> fronts;
    for (int group = 0; group < m_layoutRun->groups().size(); ++group)
        if (const QString front = m_layoutRun->frontOf(group); !front.isEmpty()) fronts.insert(group, front);
    for (const QString &name : std::as_const(names)) {
        if (boards.contains(name)) continue;
        const auto shapes = SavedLayouts::paneShapes(m_layoutRun->groups(), groupsOn[name], fronts);
        // One pane has no shape to take: it fills what its display gives it.
        if (shapes.size() < 2) continue;
        const auto attempt = std::make_shared<std::function<void(int)>>();
        *attempt = [this, name, shapes, generation, again = std::weak_ptr(attempt)](int tries) {
            if (generation != m_layoutStandGeneration) return;
            KWin::LogicalOutput *output = screenNamed(name);
            if (!output) return;
            const auto later = [this, &again, tries](const QString &why) {
                const auto self = again.lock();
                if (tries <= 0 || !self) {
                    qInfo() << "Kadunce" << Revision << "left a layout's panes as their display laid them out:" << why;
                    return;
                }
                QTimer::singleShot(LayoutStandRetryMs, this, [self, tries] { (*self)(tries - 1); });
            };
            if (m_carriedWindow || m_nativeCarry || m_releasing) return later(QStringLiteral("a window is carried"));
            // A pair on a display holding cards came back as two cards: they
            // are paired again as Meta+B pairs them, the left shape's window
            // on the left, and stand in their shapes on the next try.
            if (shapes.size() == 2 && !m_desktopStage->hasSessionOnOutput(name) && m_currentSession) {
                const auto windowOf = [](const QString &id) -> KWin::EffectWindow * {
                    KWin::EffectWindow *found = nullptr;
                    for (KWin::EffectWindow *candidate : KWin::effects->stackingOrder())
                        if (candidate && !candidate->isDeleted() && windowIdentity(candidate) == id) found = candidate;
                    return found;
                };
                const bool firstLeft = shapes.at(0).shape.x <= shapes.at(1).shape.x;
                KWin::EffectWindow *left = windowOf(shapes.at(firstLeft ? 0 : 1).windowId);
                KWin::EffectWindow *right = windowOf(shapes.at(firstLeft ? 1 : 0).windowId);
                SessionScope scope(this, m_currentSession, stageKeyFor(output));
                if (left && right && m_cardStage->canOwnCards(output) && m_cardStage->liveCardIndex(left) >= 0
                    && m_cardStage->liveCardIndex(right) >= 0
                    && pairCardsIntoBento(output, left, right, BentoSidePlacement{false, true})) {
                    qInfo() << "Kadunce" << Revision << "paired" << logNameOf(left) << "and" << logNameOf(right)
                            << "again as a saved layout keeps them";
                    observeCardOwnership();
                    return later(QStringLiteral("its pair was only just formed"));
                }
            }
            QList<KWin::EffectWindow *> windows;
            std::vector<BentoRect> rects;
            for (const auto &shape : shapes) {
                KWin::EffectWindow *window = nullptr;
                for (KWin::EffectWindow *candidate : KWin::effects->stackingOrder())
                    if (candidate && !candidate->isDeleted() && windowIdentity(candidate) == shape.windowId) window = candidate;
                if (!window) return later(QStringLiteral("a window of it is gone"));
                if (window->screen() != output || layoutRoleOf(window) != QLatin1String("pane"))
                    return later(logNameOf(window) + QStringLiteral(" is not a pane on ") + name);
                windows.append(window);
                rects.push_back({shape.shape.x, shape.shape.y, shape.shape.width, shape.shape.height});
            }
            // A pane the layout does not keep leaves for the display's cards,
            // where it has them; nothing is closed.
            for (KWin::EffectWindow *pane : m_desktopStage->panesOn(output)) {
                if (windows.contains(pane)) continue;
                // As Shift+Down takes a pane out of its layout: it waits in
                // Spread as a card.
                SessionScope scope(this, m_currentSession, stageKeyOf(pane));
                if (!m_desktopStage->extractPaneToCards(pane, [] { return true; }, true))
                    return later(logNameOf(pane) + QStringLiteral(" stays a pane beside it"));
                qInfo() << "Kadunce" << Revision << "took" << logNameOf(pane) << "out of the layout a saved one stands in";
                observeCardOwnership();
            }
            if (!m_desktopStage->standPanesAt(output, windows, rects)) return later(QStringLiteral("its shapes were refused"));
        };
        (*attempt)(LayoutStandTries);
    }
}

void Effect::standLayoutOnBoard(const QString &outputName, const QList<SavedLayouts::LayoutRun::Stood> &stood,
                                const QString &desktopId, bool order, int tries, quint64 generation)
{
    KWin::LogicalOutput *output = screenNamed(outputName);
    KWin::VirtualDesktop *current = KWin::effects->currentDesktop();
    if (generation != m_layoutStandGeneration || !output || !current) return;
    // Left before it stood, it stands when its workspace is shown again; in
    // Spread, once that closes. Neither wait uses up its tries.
    const auto again = [this, outputName, stood, desktopId, order, tries, generation] {
        QTimer::singleShot(LayoutStandRetryMs, this, [=, this] { standLayoutOnBoard(outputName, stood, desktopId, order, tries, generation); });
    };
    if (!m_currentSession || current->id() != desktopId) {
        if (order) connect(KWin::effects, &KWin::EffectsHandler::desktopChanged, this, again, Qt::SingleShotConnection);
        return;
    }
    // A hand moving a window since leaves the desk to it.
    const bool held = m_carriedWindow || m_nativeCarry || m_releasing;
    if (held && tries < LayoutStandTries) return;
    if (order && (held || m_desktopStage->boardBusy(outputName))) return again();
    QList<DesktopStageController::BoardSavedPlace> places;
    KWin::EffectWindow *seen = nullptr, *seenLast = nullptr;
    bool all = true;
    for (const auto &group : stood) {
        DesktopStageController::BoardSavedPlace place;
        for (const QString &id : group.windows)
            for (KWin::EffectWindow *candidate : KWin::effects->stackingOrder())
                if (candidate && !candidate->isDeleted() && windowIdentity(candidate) == id) {
                    if (m_desktopStage->boardHolding(candidate) == outputName) place.windows.append(candidate);
                    // One it can't hold, or that fills the screen, is not waited for.
                    else if (!candidate->isFullScreen() && m_desktopStage->boardCanHold(outputName, candidate)) all = false;
                }
        if (place.windows.isEmpty()) continue;
        place.run = group.run;
        place.shape = {group.shape.x, group.shape.y, group.shape.width, group.shape.height};
        if (group.shown) {
            if (!seen) seen = place.windows.first();
            seenLast = place.windows.first();
        }
        places.append(place);
    }
    SessionScope scope(this, m_currentSession, stageKeyFor(output));
    const bool done = !places.isEmpty() && m_desktopStage->boardStandAs(outputName, places);
    if (!order) return;
    if (done) {
        observeCardOwnership();
        // The view it was kept in, with its first window in use.
        KWin::EffectWindow *first = seen ? seen : places.first().windows.first();
        if (all || tries <= 0) {
            if (seenLast) m_desktopStage->boardReveal(seenLast);
            m_desktopStage->boardReveal(first);
        }
        if (all || tries == LayoutStandTries) (void)activateApplicationWindow(windowIdentity(first));
        if (all) return;
    }
    if (tries <= 0) {
        qInfo() << "Kadunce" << Revision << "could not stand a layout whole on the Board of" << outputName;
        return;
    }
    QTimer::singleShot(LayoutStandRetryMs, this, [this, outputName, stood, desktopId, order, tries, generation] {
        standLayoutOnBoard(outputName, stood, desktopId, order, tries - 1, generation);
    });
}

QString Effect::layoutRoleOf(KWin::EffectWindow *window)
{
    if (!window || window->isDeleted()) return QStringLiteral("gone");
    SessionScope scope(this, m_currentSession, stageKeyOf(window));
    if (m_desktopStage->managesWindow(window)) return QStringLiteral("pane");
    if (m_cardStage->liveCardIndex(window) >= 0) return QStringLiteral("card");
    return QStringLiteral("window");
}

void Effect::standLayout(const QList<QStringList> &ids, const QString &outputName, const QString &desktopId,
                         bool order, int tries, quint64 generation, const QString &seen)
{
    if (generation != m_layoutStandGeneration || !m_currentSession) return;
    // A hand moving a window since leaves the desk to it.
    if (tries < LayoutStandTries && (m_carriedWindow || m_nativeCarry || m_releasing)) return;
    KWin::LogicalOutput *output = screenNamed(outputName);
    if (!output) output = KWin::effects->activeScreen();
    KWin::VirtualDesktop *current = KWin::effects->currentDesktop();
    // A layout's workspace not shown forms its cards when it is entered.
    if (!output || !current || current->id() != desktopId) return;
    QList<QList<KWin::EffectWindow *>> entries;
    for (const auto &group : ids) {
        QList<KWin::EffectWindow *> windows;
        for (const auto &id : group)
            for (KWin::EffectWindow *candidate : KWin::effects->stackingOrder())
                if (candidate && !candidate->isDeleted() && windowIdentity(candidate) == id) windows.append(candidate);
        if (!windows.isEmpty()) entries.append(windows);
    }
    if (entries.isEmpty()) return;
    QStringList unformed;
    QString busy;
    {
        SessionScope scope(this, m_currentSession, stageKeyFor(output));
        if (!m_cardStage->isActive()) busy = QStringLiteral("Cards is not running here");
        else if (m_cardStage->launcherGuestActive()) busy = QStringLiteral("Search is still open");
        else if (m_cardStage->cardGrabActive()) busy = QStringLiteral("a card is held");
    }
    // A display showing its layout keeps a Stack as a pane with the rest
    // behind it: the group's first pane stands in front, every other pane of
    // it joins in its order, and its cards wait behind them.
    QList<QList<KWin::EffectWindow *>> cardStacks;
    for (auto &windows : entries) {
        if (windows.size() < 2) continue;
        KWin::EffectWindow *front = windows.first();
        if (layoutRoleOf(front) != QLatin1String("pane")) {
            cardStacks.append(windows);
            continue;
        }
        QList<KWin::EffectWindow *> panes;
        QList<KWin::EffectWindow *> cards;
        for (KWin::EffectWindow *window : std::as_const(windows)) {
            const QString role = layoutRoleOf(window);
            if (role == QLatin1String("pane")) panes.append(window);
            else if (role == QLatin1String("card")) cards.append(window);
        }
        for (qsizetype at = panes.size() - 1; at > 0; --at) {
            bool already = false;
            {
                SessionScope scope(this, m_currentSession, stageKeyOf(panes.at(at)));
                already = m_cardStage->paneStack(panes.at(at - 1)).contains(panes.at(at));
            }
            if (already) continue;
            SessionScope scope(this, m_currentSession, stageKeyOf(panes.at(at)));
            (void)stackPaneOnto(panes.at(at - 1), panes.at(at));
        }
        if (!cards.isEmpty()) {
            SessionScope scope(this, m_currentSession, stageKeyOf(front));
            QList<KWin::EffectWindow *> behind = m_cardStage->paneStack(front);
            for (KWin::EffectWindow *card : std::as_const(cards))
                if (!behind.contains(card)) behind.append(card);
            m_cardStage->notePaneStack(front, behind);
            m_cardStage->settlePaneStacks();
        }
        // It stands when every other one waits behind the front pane, and
        // Cards was free to set them there.
        bool formed = busy.isEmpty();
        {
            SessionScope scope(this, m_currentSession, stageKeyOf(front));
            const auto behind = m_cardStage->paneStack(front);
            for (KWin::EffectWindow *window : std::as_const(windows))
                if (window != front && !behind.contains(window)) formed = false;
        }
        if (formed) {
            qInfo() << "Kadunce" << Revision << "stood a layout's Stack of" << windows.size() << "with"
                    << logNameOf(front) << "in front";
        } else {
            QStringList roles;
            for (KWin::EffectWindow *window : std::as_const(windows))
                roles.append(logNameOf(window) + QLatin1Char(' ') + layoutRoleOf(window));
            unformed.append(roles.join(QStringLiteral(", ")));
        }
        // Every one of them now stands in the pane's Stack.
        windows = {front};
    }
    KWin::EffectWindow *first = nullptr;
    {
        SessionScope scope(this, m_currentSession, stageKeyFor(output));
        // Only cards here join; a pane keeps its layout.
        for (auto &windows : entries)
            windows.removeIf([this](KWin::EffectWindow *window) { return m_cardStage->liveCardIndex(window) < 0; });
        entries.removeIf([](const auto &windows) { return windows.isEmpty(); });
        if (!entries.isEmpty() && m_cardStage->arrangeEntries(entries, order)) first = entries.first().first();
        // The card seen when the layout was kept, when it is a card here.
        for (const auto &windows : std::as_const(entries))
            if (first && !seen.isEmpty() && windowIdentity(windows.first()) == seen) first = windows.first();
        // A Stack of cards stands when its front holds every one of them.
        for (const auto &windows : std::as_const(cardStacks)) {
            const auto stood = m_cardStage->stackFrontToBack(windows.first());
            bool formed = stood.size() == windows.size();
            for (KWin::EffectWindow *window : windows) formed = formed && stood.contains(window);
            if (formed) {
                qInfo() << "Kadunce" << Revision << "stood a layout's Stack of" << windows.size() << "cards with"
                        << logNameOf(windows.first()) << "in front";
                continue;
            }
            QStringList roles;
            for (KWin::EffectWindow *window : windows) {
                const QString role = m_cardStage->liveCardIndex(window) >= 0 ? QStringLiteral("card here")
                                                                                : layoutRoleOf(window);
                roles.append(logNameOf(window) + QLatin1Char(' ') + role);
            }
            unformed.append(roles.join(QStringLiteral(", ")));
        }
    }
    if (first) observeCardOwnership();
    // The first group is the card in use: so at once, and again once a
    // Stack that waited stands.
    if (first && order && (tries == LayoutStandTries || unformed.isEmpty()))
        (void)activateApplicationWindow(windowIdentity(first));
    if (unformed.isEmpty() || tries <= 0) {
        if (!unformed.isEmpty() && order)
            qInfo() << "Kadunce" << Revision << "could not stand a layout's Stack on" << output->name() << ":"
                    << unformed << (busy.isEmpty() ? QString() : QStringLiteral("while ") + busy);
        return;
    }
    if (tries == LayoutStandTries)
        qInfo() << "Kadunce" << Revision << "waits to stand a layout's Stack on" << output->name() << ":" << unformed
                << (busy.isEmpty() ? QString() : QStringLiteral("while ") + busy);
    QTimer::singleShot(LayoutStandRetryMs, this, [this, ids, outputName, desktopId, order, tries, generation, seen] {
        standLayout(ids, outputName, desktopId, order, tries - 1, generation, seen);
    });
}

} // namespace Kadunce
