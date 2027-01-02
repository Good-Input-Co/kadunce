/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// Workspace memory: where every window stood, written to the person's data
// folder every minute and as the session ends; bringing a remembered
// session's apps back to their places as the requester launches them; and
// the sets of apps opened together after signing in (WorkspaceMemory.h,
// docs/REQUESTS.md § Bringing apps back).
#include "BoardStage.h"
#include "EffectInternal.h"
#include "OpenedFromWatch.h"
#include "SavedLayout.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMap>
#include <QSaveFile>
#include <QStandardPaths>

#include <limits>

namespace Kadunce
{

namespace
{
QString memoryFolder()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/kadunce");
}

QString memoryPath()
{
    return memoryFolder() + QStringLiteral("/workspace-memory.json");
}

QString openTogetherPath()
{
    return memoryFolder() + QStringLiteral("/open-together.json");
}

QByteArray readSmallFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    // Both files stay a few kilobytes; anything far larger is not ours.
    return file.size() > 1024 * 1024 ? QByteArray() : file.readAll();
}

bool writeWhole(const QString &path, const QByteArray &bytes)
{
    if (!QDir().mkpath(memoryFolder())) return false;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return false;
    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    file.write(bytes);
    return file.commit();
}

// The sign-in this compositor serves: logind's session id, else this KWin
// since boot, which a restart of KWin within one sign-in reads as a new one.
QString signInId()
{
    const QString session = qEnvironmentVariable("XDG_SESSION_ID");
    if (!session.isEmpty()) return session;
    QFile boot(QStringLiteral("/proc/sys/kernel/random/boot_id"));
    const QString bootId = boot.open(QIODevice::ReadOnly) ? QString::fromLatin1(boot.readAll().trimmed()) : QString();
    return QStringLiteral("kwin-%1-%2").arg(bootId).arg(QCoreApplication::applicationPid());
}
} // namespace

void Effect::watchCardDraws(KWin::EffectWindow *window)
{
    // When each window last drew and was last given a new size, so a card
    // seen sliding in with an old picture says whether its app drew at the
    // size it was given while it waited behind the one shown.
    if (!window || m_drawStamps.contains(window) || !window->isNormalWindow()) return;
    m_drawStamps.insert(window, {-1, -1, QRectF(window->frameGeometry()).size()});
    connect(window, &KWin::EffectWindow::windowDamaged, this, [this](KWin::EffectWindow *drawn) {
        if (auto stamps = m_drawStamps.find(drawn); stamps != m_drawStamps.end()) stamps->drawn = steadyMs();
    });
    connect(window, &KWin::EffectWindow::windowFrameGeometryChanged, this, [this](KWin::EffectWindow *moved, const QRectF &) {
        auto stamps = m_drawStamps.find(moved);
        const QSizeF size = QRectF(moved->frameGeometry()).size();
        if (stamps == m_drawStamps.end() || stamps->size == size) return;
        stamps->size = size;
        stamps->resized = steadyMs();
        easeKeysGlass();
        // A card waiting behind the one shown: whether its app draws the size
        // it was given before it is seen.
        if (liveCardIndex(moved) < 0 || moved == KWin::effects->activeWindow()) return;
        const qint64 asked = stamps->resized;
        QTimer::singleShot(1000, this, [this, guarded = QPointer<KWin::EffectWindow>(moved), asked, size] {
            if (!guarded || guarded->isDeleted()) return;
            const auto stamps = m_drawStamps.constFind(guarded);
            if (stamps == m_drawStamps.cend() || stamps->resized != asked) return;
            qInfo() << "Kadunce draw check: waiting card" << logNameOf(guarded) << "given" << size
                    << (stamps->drawn >= asked ? "drew it after" : "has not drawn it in")
                    << (stamps->drawn >= asked ? stamps->drawn - asked : 1000) << "ms"
                    << (guarded->isX11Client() ? "X11" : "Wayland") << (guarded->window() && guarded->window()->isHidden() ? "hidden" : "");
        });
    });
}

void Effect::reportShownDraw(KWin::EffectWindow *window)
{
    // A card coming forward: whether the picture it comes with was drawn at
    // the size it stands at, and when its app next draws.
    const auto stamps = window ? m_drawStamps.constFind(window) : m_drawStamps.cend();
    if (stamps == m_drawStamps.cend() || liveCardIndex(window) < 0) return;
    const qint64 now = steadyMs();
    const bool stale = stamps->resized >= 0 && stamps->drawn < stamps->resized;
    qInfo() << "Kadunce draw check: shown" << logNameOf(window) << (window->isX11Client() ? "X11" : "Wayland")
             << "at" << window->frameGeometry().size() << "resized"
             << (stamps->resized < 0 ? QStringLiteral("never") : QString::number(now - stamps->resized) + QStringLiteral(" ms ago"))
             << "last drew" << (stamps->drawn < 0 ? QStringLiteral("never") : QString::number(now - stamps->drawn) + QStringLiteral(" ms ago"))
             << (stale ? "STALE: not drawn at this size" : "drawn at this size");
    auto *watch = new QObject(this);
    QTimer::singleShot(2000, watch, &QObject::deleteLater);
    connect(window, &KWin::EffectWindow::windowDamaged, watch, [this, watch, now](KWin::EffectWindow *drawn) {
        qInfo() << "Kadunce draw check:" << logNameOf(drawn) << "drew" << (steadyMs() - now) << "ms after it was shown";
        watch->deleteLater();
    });
}

// Shuffle's start page opens by itself at the first sign-in after Set up. Not
// among the windows left open, it is in front of them until the person presses
// anything else. There is one of these once a session has started here, none
// where Kadunce was switched on later.
struct Effect::StartPageFirst {
    inline static const QString App = QStringLiteral("co.goodinput.Shuffle.Start");
    QStringList reopens; // what Plasma said it opens again
    qint64 at = -1; // when the page came
};

void Effect::startWorkspaceMemory()
{
    m_sessionStartedMs = steadyMs();
    for (KWin::EffectWindow *window : KWin::effects->stackingOrder()) watchCardDraws(window);
    connect(KWin::effects, &KWin::EffectsHandler::windowAdded, this, &Effect::watchCardDraws);
    connect(KWin::effects, &KWin::EffectsHandler::windowActivated, this, &Effect::reportShownDraw);
    connect(KWin::effects, &KWin::EffectsHandler::windowDeleted, this, [this](KWin::EffectWindow *gone) { m_drawStamps.remove(gone); m_signInPlaces.remove(gone); m_signInOwed.removeAll(gone); });
    m_signInSettle.setSingleShot(true);
    connect(&m_signInSettle, &QTimer::timeout, this, &Effect::settleSignIn);
    m_memory = Memory::MemoryFile::decode(readSmallFile(memoryPath()));
    m_openTogether = Memory::OpenTogetherLog::decode(readSmallFile(openTogetherPath()));
    const auto stack = KWin::effects->stackingOrder();
    const bool windowsOpen = std::any_of(stack.cbegin(), stack.cend(),
        [this](KWin::EffectWindow *window) { return isApplicationWindow(window); });
    m_memory.begin(signInId(), !windowsOpen && compositorJustBegun());
    m_signInGathering.begin(windowsOpen);
    beginSignInGlass(windowsOpen);
    if (m_signInGlass.on) m_startPage = std::make_shared<StartPageFirst>(StartPageFirst{m_signInGlass.restores});
    writeMemoryFile();
    m_memorySave.setInterval(MemorySaveMs);
    connect(&m_memorySave, &QTimer::timeout, this, [this] {
        gatherSignInSet(false);
        if (!m_sessionHold.ending()) saveWorkspaceMemory(false);
    });
    m_memorySave.start();
}

void Effect::rememberWorkspaceAtSessionEnd()
{
    m_memorySave.stop();
    gatherSignInSet(true);
    saveWorkspaceMemory(true);
    qInfo() << "Kadunce" << Revision << "remembers" << m_memory.current.windows.size()
            << "windows as the session ends";
}

void Effect::resumeWorkspaceMemory()
{
    m_memoryEndWritten = false;
    if (!m_memorySave.isActive()) m_memorySave.start();
}

Memory::RememberedSession Effect::captureWorkspace()
{
    Memory::RememberedSession session;
    session.sessionId = m_memory.current.sessionId;
    session.savedAt = QDateTime::currentSecsSinceEpoch();
    KWin::EffectWindow *focused = KWin::effects->activeWindow();
    for (KWin::EffectWindow *window : KWin::effects->stackingOrder()) {
        // On every workspace, not only the one shown.
        if (!isApplicationWindow(window, true) || !window->isNormalWindow() || dependentLead(window)) continue;
        // Only an application that can be launched again is remembered.
        QString app = applicationIdentity(window);
        if (app.endsWith(QStringLiteral(".desktop"))) app.chop(8);
        if (app.isEmpty() || !KService::serviceByDesktopName(app)) continue;
        Memory::RememberedWindow entry;
        entry.appId = app;
        KWin::LogicalOutput *output = window->screen();
        entry.output = output ? output->name() : QString();
        const auto desktops = window->desktops();
        entry.desktopId = desktops.size() == 1 && desktops.front() ? desktops.front()->id() : QString();
        const QRectF area = output ? QRectF(output->geometry()) : QRectF();
        const auto shape = window->frameGeometry();
        const QRectF frame(shape.x(), shape.y(), shape.width(), shape.height());
        entry.size = Memory::sizeClass(frame.width(), area.width());
        // Rounded, so a periodic save finds a pane that has not moved unchanged.
        entry.share = area.width() > 0 ? std::round(frame.width() / area.width() * 1000.0) / 1000.0 : 0.0;
        entry.minimized = window->isMinimized();
        entry.active = window == focused;
        if (DesktopSession *holder = sessionHolding(window)) {
            SessionScope scope(this, holder, holder->keyHolding(window));
            if (m_desktopStage->managesWindow(window)) {
                entry.role = Memory::Role::Pane;
                entry.side = Memory::paneSide(frame, area);
                // The pane's own share, which its frame falls short of by the gap.
                if (output)
                    if (const auto placed = m_desktopStage->paneShare(output->name(), window))
                        entry.share = std::round(*placed * 1000.0) / 1000.0;
            } else if (m_cardStage->liveCardIndex(window) >= 0) {
                entry.role = Memory::Role::Card;
                const auto snapshot = m_cardStage->workspaceSnapshot();
                if (const auto *card = snapshot.find(windowIdentity(window))) {
                    entry.order = card->cardIndex;
                }
            }
        }
        session.windows.append(entry);
        if (session.windows.size() >= 64) break;
    }
    return session;
}

void Effect::saveWorkspaceMemory(bool clean)
{
    Memory::RememberedSession captured = captureWorkspace();
    // A periodic save that finds every window where it was writes nothing, so
    // the record's time is when the desk last changed.
    if (!clean && m_memory.current.savedAt > 0 && captured.windows == m_memory.current.windows) return;
    captured.clean = clean;
    m_memory.current = captured;
    writeMemoryFile();
}

void Effect::writeMemoryFile()
{
    if (!writeWhole(memoryPath(), m_memory.encode()))
        qWarning() << "Kadunce" << Revision << "could not write" << memoryPath();
}

void Effect::writeOpenTogether()
{
    if (!writeWhole(openTogetherPath(), m_openTogether.encode()))
        qWarning() << "Kadunce" << Revision << "could not write" << openTogetherPath();
}

void Effect::gatherSignInSet(bool force)
{
    if (!m_signInGathering.gathering() || (!force && !m_signInGathering.due(steadyMs()))) return;
    const QStringList set = m_signInGathering.close();
    if (set.isEmpty()) return;
    m_openTogether.add(set, QDateTime::currentSecsSinceEpoch());
    writeOpenTogether();
}

QVariantMap Effect::savedSession()
{
    if (!callerMayDrive()) return {};
    QVariantMap reply{{QStringLiteral("available"), m_memory.hasOffer()}};
    if (!m_memory.hasOffer()) return reply;
    const auto &offered = *m_memory.offered;
    const QStringList apps = offered.apps();
    reply.insert(QStringLiteral("count"), int(apps.size()));
    reply.insert(QStringLiteral("apps"), apps);
    reply.insert(QStringLiteral("when"), qlonglong(offered.savedAt));
    reply.insert(QStringLiteral("clean"), offered.clean);
    reply.insert(QStringLiteral("windows"), int(offered.windows.size()));
    // The apps of it not running now: what a bring-back would open. Plasma
    // may have reopened the rest already.
    QStringList running;
    for (KWin::EffectWindow *window : KWin::effects->stackingOrder())
        if (isApplicationWindow(window)) running.append(LaunchIdentity::normalized(applicationIdentity(window)));
    QStringList missing;
    for (const QString &app : apps)
        if (!running.contains(LaunchIdentity::normalized(app))) missing.append(app);
    reply.insert(QStringLiteral("missing"), missing);
    return reply;
}

QVariantMap Effect::bringBack(const QString &requestToken)
{
    if (!callerMayDrive()) return {};
    const auto refused = [](const QString &reason) {
        return QVariantMap{{QStringLiteral("accepted"), false}, {QStringLiteral("reason"), reason}};
    };
    // Never while a saved layout is being arranged.
    if (m_bringBack || m_layoutRun) return refused(QStringLiteral("busy"));
    if (requestToken.isEmpty() || !m_memory.hasOffer()) return refused(QStringLiteral("nothing"));
    QStringList outputs;
    for (KWin::LogicalOutput *output : KWin::effects->screens())
        if (output) outputs.append(output->name());
    QStringList desktops;
    for (KWin::VirtualDesktop *desktop : KWin::effects->desktops())
        if (desktop) desktops.append(desktop->id());
    QStringList running;
    for (KWin::EffectWindow *window : KWin::effects->stackingOrder())
        if (isApplicationWindow(window)) running.append(applicationIdentity(window));
    KWin::LogicalOutput *inUse = KWin::effects->activeScreen();
    KWin::VirtualDesktop *current = KWin::effects->currentDesktop();
    const auto plan = Memory::planBringBack(*m_memory.offered, outputs, desktops,
        inUse ? inUse->name() : QString(), current ? current->id() : QString(), running);
    // Bringing back answers the offer.
    m_memory.offered.reset();
    writeMemoryFile();
    m_bringBackClaims.clear();
    m_bringBackActive.clear();
    m_bringBackPlacing = 0;
    m_bringBack.emplace(requestToken, plan.steps);
    const auto generation = ++m_bringBackGeneration;
    QTimer::singleShot(BringBackWaitMs, this, [this, generation] {
        if (generation != m_bringBackGeneration || !m_bringBack) return;
        placeBroughtBack(m_bringBack->expire());
    });
    qInfo() << "Kadunce" << Revision << "brings back" << plan.launch.size() << "apps;"
            << plan.alreadyOpen.size() << "already open";
    // A plan with nothing to wait for ends on the next turn, after the reply.
    if (plan.steps.isEmpty()) QTimer::singleShot(0, this, [this] { finishBringBackIfDone(); });
    return {
        {QStringLiteral("accepted"), true},
        {QStringLiteral("launch"), plan.launch},
        {QStringLiteral("alreadyOpen"), plan.alreadyOpen},
        {QStringLiteral("count"), int(plan.launch.size())},
    };
}

const Memory::RememberedWindow *Effect::rememberedAtSignOut(const KWin::EffectWindow *window) const
{
    if (!m_memory.hasOffer()) return nullptr;
    // The very window it stands for, once the session has reopened it, on
    // whichever workspace.
    if (const auto place = m_signInPlaces.constFind(window); place != m_signInPlaces.cend()) return &*place;
    if (!isApplicationWindow(window)) return nullptr;
    const QString app = LaunchIdentity::normalized(applicationIdentity(window));
    if (app.isEmpty()) return nullptr;
    // The first of its windows, or the one in use, as it stood.
    const Memory::RememberedWindow *found = nullptr;
    for (const auto &remembered : m_memory.offered->windows) {
        if (LaunchIdentity::normalized(remembered.appId) != app) continue;
        if (remembered.active) return &remembered;
        if (!found) found = &remembered;
    }
    return found;
}

bool Effect::signInStillExpected() const
{
    if (!m_memory.hasOffer()) return false;
    QSet<QString> arrived;
    for (const auto &held : m_signInHeld)
        if (held.window && !held.window->isDeleted())
            arrived.insert(LaunchIdentity::normalized(applicationIdentity(held.window)));
    for (KWin::EffectWindow *window : KWin::effects->stackingOrder())
        if (isApplicationWindow(window)) arrived.insert(LaunchIdentity::normalized(applicationIdentity(window)));
    const QStringList &restores = m_signInGlass.restores;
    for (const auto &remembered : m_memory.offered->windows) {
        const QString app = LaunchIdentity::normalized(remembered.appId);
        if (app.isEmpty() || arrived.contains(app)) continue;
        if (!restores.isEmpty()
            && std::none_of(restores.cbegin(), restores.cend(), [&app](const QString &id) { return LaunchIdentity::normalized(id) == app && plasmaReopens(id); })) continue;
        // One removed since then never comes.
        if (KService::serviceByDesktopName(remembered.appId)) return true;
    }
    return false;
}

bool Effect::holdForSignIn(KWin::EffectWindow *window, const std::function<void()> &admit)
{
    if (std::any_of(m_signInHeld.cbegin(), m_signInHeld.cend(), [window](const auto &held) { return held.window == window; }))
        return true;
    // A bring-back or a saved layout places its own windows.
    if (m_bringBack || m_layoutRun || !window->window() || !rememberedAtSignOut(window)) return false;
    // Only behind the glass: once it has gone, an app is never kept out of
    // sight on an open desktop, and comes up as any app opening does.
    if (!m_signInGlass.on || m_signInGlass.clearing) {
        // One added just before the glass went goes home all the same.
        if (m_signInOwed.removeAll(window) > 0) (void)sendLateSignInHome(window);
        return !window->isOnCurrentDesktop();
    }
    if (!m_signInBurst.arrive(steadyMs() - m_sessionStartedMs)) {
        // The others have come up and the glass is about to go.
        if (m_signInOwed.removeAll(window) > 0) (void)sendLateSignInHome(window);
        return false;
    }
    window->window()->setHidden(true);
    traceSignInDraws(window);
    m_signInHeld.append({window, admit, window->screen() ? window->screen()->name() : QString()});
    sendSignInHome();
    // The burst, not the splash's quiet, now says when the glass clears.
    m_signInGlassQuiet.stop();
    m_signInSettle.start(int(std::max<qint64>(0, m_signInBurst.settlesAt() - (steadyMs() - m_sessionStartedMs))));
    qInfo() << "Kadunce" << Revision << "keeps" << logNameOf(window) << "out of sight as the session reopens it;"
            << m_signInBurst.count() << "so far";
    return true;
}

KWin::LogicalOutput *Effect::displayRememberedAs(const QString &saved) const
{
    QStringList connected, remembered;
    for (KWin::LogicalOutput *output : KWin::effects->screens())
        if (output) connected.append(output->name());
    if (m_memory.hasOffer())
        for (const auto &window : m_memory.offered->windows) remembered.append(window.output);
    const QString name = SavedLayouts::displayStandingFor(saved, connected, remembered);
    return name.isEmpty() ? nullptr : screenNamed(name);
}

void Effect::sendSignInHome()
{
    // KWin opens every app the session restarts on one display. All of those
    // here are matched together each time one comes, as a second window of an
    // app can show which of its places the first one is not.
    if (m_signInHeld.isEmpty() || !m_memory.hasOffer()) return;
    m_signInAway.clear();
    m_desktopStage->boardReadSaved();
    QList<KWin::EffectWindow *> windows;
    QList<Memory::CameBack> back;
    for (const auto &held : std::as_const(m_signInHeld)) {
        if (!held.window || held.window->isDeleted() || !held.window->window()) continue;
        KWin::LogicalOutput *named = m_desktopStage->boardWaitingFor(held.window, true);
        windows.append(held.window);
        back.append({applicationIdentity(held.window), held.openedOn, named ? named->name() : QString()});
    }
    // By the display each name stands for now, which is what `back` names.
    QList<Memory::RememberedWindow> remembered = m_memory.offered->windows;
    for (auto &was : remembered)
        if (const auto *home = displayRememberedAs(was.output)) was.output = home->name();
    const QList<int> places = Memory::matchCameBack(remembered, back);
    m_signInPlaces.clear();
    for (qsizetype i = 0; i < windows.size(); ++i) {
        if (places.at(i) < 0) continue;
        const Memory::RememberedWindow &was = m_memory.offered->windows.at(places.at(i));
        m_signInPlaces.insert(windows.at(i), was);
        // Its workspace first, which makes it a card when it is shown.
        KWin::VirtualDesktop *desktop = was.desktopId.isEmpty()
            ? nullptr : KWin::VirtualDesktopManager::self()->desktopForId(was.desktopId);
        if (desktop && !windows.at(i)->isOnDesktop(desktop)) KWin::effects->windowToDesktops(windows.at(i), {desktop});
        KWin::LogicalOutput *home = displayRememberedAs(was.output);
        if (!home) {
            if (!was.output.isEmpty()) m_signInAway.append({windows.at(i), was.output, back.at(i).openedOn});
            continue;
        }
        KWin::Window *client = windows.at(i)->window();
        if (client->moveResizeOutput() == home) continue;
        qInfo() << "Kadunce" << Revision << "sends" << logNameOf(windows.at(i)) << "to" << home->name()
                << "where it stood at sign-out, not" << back.at(i).openedOn;
        client->sendToOutput(home);
    }
}

bool Effect::sendLateSignInHome(KWin::EffectWindow *window)
{
    // The glass goes at the first click or key, and an app can show a small
    // window of its own and close it before its real one. What the session
    // reopens after that opens in sight, on whichever display is in use, and
    // goes to the place no window has yet come back to. Only as it opens, and
    // never one the person opened.
    if (m_signInPlaces.contains(window)) return true;
    constexpr qint64 LateMs = 60000;
    if (!m_memory.hasOffer() || m_bringBack || m_layoutRun || !compositorJustBegun(LateMs)
        || !window->window() || !isApplicationWindow(window, true) || !window->isNormalWindow() || dependentLead(window)) return false;
    // Named by Search or the dock as they ask for it, or found to be theirs.
    const QString app = applicationIdentity(window);
    if ((m_placementLaunch && m_placementLaunch->matches(app)) || (m_launchOrigin && m_launchOrigin->launch.matches(app))
        || (m_launcherGuestLaunchPending && m_launcherGuestLaunchApps.contains(LaunchIdentity::normalized(app)))) return false;
    if (const char *how = m_openedFrom ? m_openedFrom->personOpened(window) : nullptr) {
        qInfo() << "Kadunce" << Revision << logNameOf(window) << "is taken as opened by the person, not the session:" << how;
        return false;
    }
    if (m_signInGlass.on && !m_signInGlass.clearing && !m_signInBurst.over()) {
        // Held behind the glass and sent home with the others, unless it goes
        // before this one is ready.
        m_signInOwed.append(window);
        return false;
    }
    QList<Memory::RememberedWindow> left = m_memory.offered->windows;
    for (const auto &filled : std::as_const(m_signInPlaces)) left.removeOne(filled);
    QList<Memory::RememberedWindow> now = left;
    for (auto &was : now)
        if (const auto *home = displayRememberedAs(was.output)) was.output = home->name();
    m_desktopStage->boardReadSaved();
    const KWin::LogicalOutput *named = m_desktopStage->boardWaitingFor(window, true);
    const QString openedOn = window->screen() ? window->screen()->name() : QString();
    const int place = Memory::matchCameBack(now, {{app, openedOn, named ? named->name() : QString()}}).constFirst();
    if (place < 0) return false;
    const Memory::RememberedWindow was = left.at(place);
    m_signInPlaces.insert(window, was);
    KWin::VirtualDesktop *desktop = was.desktopId.isEmpty() ? nullptr : KWin::VirtualDesktopManager::self()->desktopForId(was.desktopId);
    if (desktop && !window->isOnDesktop(desktop)) KWin::effects->windowToDesktops(window, {desktop});
    KWin::LogicalOutput *home = displayRememberedAs(was.output);
    qInfo() << "Kadunce" << Revision << logNameOf(window) << "comes back after the sign-in glass and goes to" << was.output
            << "where it stood at sign-out, not" << openedOn << (home ? "" : "; that display is not here");
    if (!home) {
        if (!was.output.isEmpty()) m_signInAway.append({window, was.output, openedOn});
        return true;
    }
    if (window->window()->moveResizeOutput() != home) window->window()->sendToOutput(home);
    return true;
}

QList<KWin::EffectWindow *> Effect::takeSignInAway(const KWin::LogicalOutput *joined)
{
    QList<KWin::EffectWindow *> theirs;
    m_signInAway.removeIf([&](const SignInAway &away) {
        if (!away.window || away.window->isDeleted()) return true;
        if (displayRememberedAs(away.output) != joined) return false;
        const KWin::LogicalOutput *at = away.window->screen();
        if (!away.byLayout && (at == joined || !at || at->name() == away.stands)) theirs.append(away.window);
        return true;
    });
    return theirs;
}

void Effect::keepWherePut(KWin::EffectWindow *window)
{
    // Moved, sized, carried or stacked since sign-in, it and its Stack stay
    // where the person put them when the display they had at sign-out is there
    // again, hours later too. Called for the person's own hand and keys alone,
    // never for a move Kadunce or KWin makes.
    if (!window || m_signInAway.isEmpty()) return;
    const QList<KWin::EffectWindow *> stack = stackHolding(window);
    m_signInAway.removeIf([&](const SignInAway &away) {
        if (!away.window || (away.window != window && !stack.contains(away.window))) return false;
        qInfo() << "Kadunce" << Revision << logNameOf(away.window) << "stays where the person put it since sign-in";
        return true;
    });
}

void Effect::traceSignInDraws(KWin::EffectWindow *window)
{
    // What a window the session reopens draws, held out of sight and once
    // shown, so a window shown empty says when its picture came.
    auto *watch = new QObject(this);
    QTimer::singleShot(15000, watch, &QObject::deleteLater);
    auto lines = std::make_shared<int>(0);
    connect(window, &KWin::EffectWindow::windowDamaged, watch, [this, lines](KWin::EffectWindow *drawn) {
        if (++*lines > 40 || !drawn || !drawn->window()) return;
        qInfo() << "Kadunce" << Revision << "sign-in" << logNameOf(drawn) << "draws at"
                << (steadyMs() - m_sessionStartedMs) << "ms," << (drawn->window()->isHidden() ? "held" : "shown")
                << "frame" << drawn->frameGeometry();
    });
}

KWin::EffectWindow *Effect::startPageAtSignIn() const
{
    // The first minute, as for the apps that come back late.
    if (!m_startPage || m_startPage->at < 0 || !compositorJustBegun(60000)) return nullptr;
    for (KWin::EffectWindow *window : KWin::effects->stackingOrder())
        if (isCardWindow(window) && window->isOnCurrentDesktop()
            && applicationIdentity(window).compare(StartPageFirst::App, Qt::CaseInsensitive) == 0)
            // Left open at sign-out, it comes back as any app does. A press
            // before it was there, such as one on the splash, chose nothing.
            return rememberedAtSignOut(window) || m_openedFrom->pressedAwayFrom(window, m_startPage->at) ? nullptr : window;
    return nullptr;
}

void Effect::keepStartPageInFront(KWin::EffectWindow *arrived)
{
    // An app the session reopens comes up over whatever is shown, and the
    // start page would be gone before it was seen. Only for those: a password
    // question, or an app the person asked for, stays in front.
    if (!m_startPage || !arrived || arrived->isDeleted()) return;
    const QString app = applicationIdentity(arrived);
    if (m_startPage->at < 0 && app.compare(StartPageFirst::App, Qt::CaseInsensitive) == 0) m_startPage->at = steadyMs();
    KWin::EffectWindow *start = startPageAtSignIn();
    if (!start || arrived == start) return;
    if (!rememberedAtSignOut(arrived)
        && std::none_of(m_startPage->reopens.cbegin(), m_startPage->reopens.cend(), [&app](const QString &id) { return LaunchIdentity::matches(id, app); })) return;
    qInfo() << "Kadunce" << Revision << "keeps the start page in front of" << logNameOf(arrived) << "as the session reopens it";
    KWin::effects->activateWindow(start);
}

void Effect::settleSignIn()
{
    // An app remembered at sign-out that has not come yet is still on its
    // way, a cold one more slowly: the burst waits for it to its longest, so
    // the glass clears on every app in its place, not before one joins late.
    // Only where KDE restarts the saved apps: with none saved there, an app
    // not back by the burst's own quiet was never started, and is not waited for.
    const qint64 now = steadyMs() - m_sessionStartedMs;
    if (m_signInGlass.kdeReopens && signInStillExpected() && m_signInBurst.wait(now)) {
        m_signInSettle.start(int(std::max<qint64>(50, m_signInBurst.settlesAt() - now)));
        return;
    }
    m_signInBurst.end();
    // Once more as they come up: a title given late can say which is which,
    // and a display can have woken since the last of them came.
    sendSignInHome();
    QList<SignInHeld> held = std::exchange(m_signInHeld, {});
    held.removeIf([](const auto &entry) { return !entry.window || entry.window->isDeleted(); });
    if (held.isEmpty()) return;
    // In the order they stood at sign-out; the one in use then is shown.
    const auto orderOf = [this](const SignInHeld &entry) {
        const auto *remembered = rememberedAtSignOut(entry.window);
        return remembered && remembered->order > 0 ? remembered->order : std::numeric_limits<int>::max();
    };
    std::stable_sort(held.begin(), held.end(), [&orderOf](const auto &a, const auto &b) { return orderOf(a) < orderOf(b); });
    QPointer<KWin::EffectWindow> shown;
    for (const auto &entry : held) {
        const auto *remembered = rememberedAtSignOut(entry.window);
        if (!shown && remembered && remembered->active) shown = entry.window;
    }
    if (KWin::EffectWindow *start = startPageAtSignIn()) shown = start;
    // The workspace it is on is the one shown, before anything is admitted.
    if (shown && !shown->isOnCurrentDesktop() && !shown->desktops().isEmpty())
        KWin::effects->setCurrentDesktop(shown->desktops().front());
    for (const auto &entry : held)
        if (!shown && entry.window->isOnCurrentDesktop()) shown = entry.window;
    qInfo() << "Kadunce" << Revision << "the session reopened" << held.size() << "apps; showing" << logNameOf(shown);
    for (const auto &entry : held) {
        if (entry.window->window()) entry.window->window()->setHidden(false);
        // One on another workspace becomes a card there when that is shown.
        if (!entry.window->isOnCurrentDesktop()) continue;
        m_signInReleased.append(entry.window);
        entry.admit();
    }
    if (shown && !shown->isDeleted()) KWin::effects->activateWindow(shown);
    revealSignInFront(shown);
    // None of them is on the workspace shown: nothing more is to come up here.
    if (!shown) clearSignInGlass("the reopened apps are on other workspaces");
    restoreSignInPair(held);
}

void Effect::restoreSignInPair(const QList<SignInHeld> &held)
{
    // Two windows that stood side by side as panes on one display at sign-out
    // stand so again, each on the side and at the share it had, as bringing
    // a session back places them, rather than as cards one behind the other.
    // A Board has given its windows their saved places already.
    QMap<QString, QList<Memory::ReadyPlacement>> pairs;
    for (const auto &entry : held) {
        const auto *remembered = rememberedAtSignOut(entry.window);
        KWin::LogicalOutput *home = remembered ? displayRememberedAs(remembered->output) : nullptr;
        if (!home || remembered->role != Memory::Role::Pane || (m_board && m_board->isOn(home))
            || !entry.window->isOnCurrentDesktop()) continue;
        Memory::ReadyPlacement ready;
        ready.step = {remembered->appId, home->name(), remembered->desktopId, Memory::Role::Pane,
                      remembered->side, remembered->order, remembered->active, QString()};
        ready.windowId = windowIdentity(entry.window);
        pairs[home->name()].append(ready);
    }
    for (auto on = pairs.begin(); on != pairs.end(); ++on) {
        QList<Memory::ReadyPlacement> &pair = on.value();
        if (pair.size() != 2) {
            qInfo() << "Kadunce" << Revision << "the session reopened" << pair.size() << "windows that stood as panes on"
                    << on.key() << "; only a pair is put back side by side";
            continue;
        }
        // The left one first, so the second pairs beside it.
        if (pair.at(0).step.side == QLatin1String("right")) pair.swapItemsAt(0, 1);
        placeSignInPane(pair, 0);
    }
}

void Effect::placeSignInPane(QList<Memory::ReadyPlacement> pair, int index)
{
    if (index >= pair.size()) {
        // Each pane at the exact share it had, not only its side.
        const Memory::ReadyPlacement &first = pair.first();
        KWin::EffectWindow *left = nullptr;
        for (KWin::EffectWindow *candidate : KWin::effects->stackingOrder())
            if (candidate && !candidate->isDeleted() && windowIdentity(candidate) == first.windowId) left = candidate;
        const auto *remembered = left ? rememberedAtSignOut(left) : nullptr;
        if (left && remembered && remembered->share > 0.0 && remembered->share < 1.0) {
            const bool shared = m_desktopStage->setPaneShare(first.step.output, left, remembered->share);
            qInfo() << "Kadunce" << Revision << (shared ? "gives" : "could not give") << logNameOf(left)
                    << remembered->share << "of the width it had at sign-out";
        }
        for (const auto &ready : std::as_const(pair))
            if (ready.step.active) (void)activateApplicationWindow(ready.windowId);
        return;
    }
    const Memory::ReadyPlacement next = pair.at(index);
    KWin::EffectWindow *window = nullptr;
    for (KWin::EffectWindow *candidate : KWin::effects->stackingOrder())
        if (candidate && !candidate->isDeleted() && windowIdentity(candidate) == next.windowId) window = candidate;
    KWin::LogicalOutput *output = screenNamed(next.step.output);
    bool placed = false;
    if (window && output) {
        bool ownsCards = false;
        {
            SessionScope scope(this, m_scopedSession, stageKeyFor(output));
            ownsCards = m_cardStage->canOwnCards(output);
        }
        const QRectF area(output->geometry());
        const QPointF point = Memory::bringBackPoint(next, area, ownsCards);
        const PlacementAim aim = Kadunce::placementAim({{output->name(), area, ownsCards}}, point);
        placed = aim.kind != PlacementAimKind::None && placeWindow(window, aim, point);
    }
    qInfo() << "Kadunce" << Revision << (placed ? "puts back" : "could not put back") << logNameOf(window)
            << "on the" << next.step.side << "as it stood at sign-out";
    if (!placed) return;
    // The second pane goes once the first stands, which placing takes a turn
    // or two to finish.
    QTimer::singleShot(150, this, [this, pair, index] { placeSignInPane(pair, index + 1); });
}

void Effect::cancelBringBack(const QString &requestToken)
{
    if (!callerMayDrive()) return;
    if (!m_bringBack || m_bringBack->token() != requestToken) return;
    ++m_bringBackGeneration;
    placeBroughtBack(m_bringBack->expire());
}

void Effect::dismissSavedSession()
{
    if (!callerMayDrive()) return;
    if (!m_memory.offered) return;
    m_memory.offered.reset();
    writeMemoryFile();
    scheduleDissolve();
}

QVariantList Effect::openTogether()
{
    if (!callerMayDrive()) return {};
    auto sets = m_openTogether.sets();
    std::stable_sort(sets.begin(), sets.end(), [](const auto &a, const auto &b) { return a.count > b.count; });
    QVariantList reply;
    for (const auto &set : sets)
        reply.append(QVariantMap{{QStringLiteral("apps"), set.apps},
                                 {QStringLiteral("count"), set.count},
                                 {QStringLiteral("lastSeen"), qlonglong(set.lastSeen)}});
    return reply;
}

void Effect::forgetWorkspaceMemory()
{
    if (!callerMayDrive()) return;
    m_memory.offered.reset();
    m_memory.current.windows.clear();
    m_memory.current.savedAt = 0;
    m_openTogether.clear();
    (void)m_signInGathering.close();
    writeMemoryFile();
    writeOpenTogether();
    scheduleDissolve();
}

QSet<QString> Effect::workspacesAwaitedByBringBack() const
{
    QSet<QString> awaited = m_bringBack ? m_bringBack->desktops() : QSet<QString>{};
    // The workspaces of a session still offered are kept until the person
    // has answered, so a bring-back finds them.
    if (m_memory.hasOffer())
        for (const auto &window : m_memory.offered->windows)
            if (!window.desktopId.isEmpty()) awaited.insert(window.desktopId);
    return awaited;
}

void Effect::claimBroughtBackWindow(KWin::EffectWindow *window)
{
    if (!isApplicationWindow(window) || !window->isNormalWindow() || dependentLead(window)) return;
    const QString app = applicationIdentity(window);
    const auto step = m_bringBack ? m_bringBack->claim(app) : std::nullopt;
    // Apps brought back were not opened by hand.
    if (!step) {
        m_signInGathering.noteOpened(app, steadyMs());
        return;
    }
    const QString id = windowIdentity(window);
    KWin::VirtualDesktop *current = KWin::effects->currentDesktop();
    KWin::VirtualDesktop *desktop = step->desktopId.isEmpty()
        ? nullptr : KWin::VirtualDesktopManager::self()->desktopForId(step->desktopId);
    if (!desktop || desktop == current) {
        // Placed once admitted, as a placement request's window is.
        m_bringBackClaims.insert(id, *step);
        return;
    }
    // Another workspace: the window goes there and onto its display before
    // it is admitted anywhere, and that workspace makes it a card when shown.
    KWin::effects->windowToDesktops(window, {desktop});
    KWin::LogicalOutput *output = screenNamed(step->output);
    if (output && window->window() && window->screen() != output) window->window()->sendToOutput(output);
    const auto ready = m_bringBack->arrived(*step, id);
    for (const auto &placement : ready) {
        m_bringBack->notePlaced(true);
        Q_EMIT appBroughtBack(m_bringBack->token(), placement.step.appId, placement.windowId, true);
    }
    QTimer::singleShot(0, this, [this] { finishBringBackIfDone(); });
}

void Effect::completeBringBackForWindow(KWin::EffectWindow *window)
{
    if (!m_bringBack || !window) return;
    const auto claim = m_bringBackClaims.find(windowIdentity(window));
    if (claim == m_bringBackClaims.end()) return;
    const Memory::BringBackStep step = claim.value();
    m_bringBackClaims.erase(claim);
    const QString id = windowIdentity(window);
    // The arrival is admitted first, as every arrival is, and placed from there.
    QTimer::singleShot(0, this, [this, step, id] {
        if (!m_bringBack) return;
        placeBroughtBack(m_bringBack->arrived(step, id));
    });
}

void Effect::placeBroughtBack(QList<Memory::ReadyPlacement> ready)
{
    if (ready.isEmpty() || !m_bringBack) {
        finishBringBackIfDone();
        return;
    }
    const Memory::ReadyPlacement next = ready.takeFirst();
    KWin::EffectWindow *window = nullptr;
    for (KWin::EffectWindow *candidate : KWin::effects->stackingOrder())
        if (candidate && !candidate->isDeleted() && windowIdentity(candidate) == next.windowId) window = candidate;
    bool placed = false;
    if (window) {
        KWin::LogicalOutput *output = screenNamed(next.step.output);
        if (!output) output = window->screen();
        if (output) {
            bool ownsCards = false;
            {
                SessionScope scope(this, m_scopedSession, stageKeyFor(output));
                ownsCards = m_cardStage->canOwnCards(output);
            }
            const QRectF area(output->geometry());
            const QPointF point = Memory::bringBackPoint(next, area, ownsCards);
            const PlacementAim aim = Kadunce::placementAim({{output->name(), area, ownsCards}}, point);
            placed = aim.kind != PlacementAimKind::None && placeWindow(window, aim, point);
        }
    }
    m_bringBack->notePlaced(placed);
    if (placed && next.step.active) m_bringBackActive = window;
    Q_EMIT appBroughtBack(m_bringBack->token(), next.step.appId, next.windowId, placed);
    ++m_bringBackPlacing;
    // A pair's second pane goes once the first stands and has paired, which
    // placing takes a turn or two to finish.
    QTimer::singleShot(ready.isEmpty() ? 0 : 150, this, [this, ready] {
        --m_bringBackPlacing;
        placeBroughtBack(ready);
    });
}

void Effect::finishBringBackIfDone()
{
    if (!m_bringBack || !m_bringBack->finished() || m_bringBackPlacing > 0) return;
    const QString token = m_bringBack->token();
    const int placed = m_bringBack->placed();
    const int missed = m_bringBack->missed();
    m_bringBack.reset();
    m_bringBackClaims.clear();
    ++m_bringBackGeneration;
    // The card that was in use is in use again.
    if (m_bringBackActive && !m_bringBackActive->isDeleted())
        (void)activateApplicationWindow(windowIdentity(m_bringBackActive));
    m_bringBackActive.clear();
    qInfo() << "Kadunce" << Revision << "brought back" << placed << "apps," << missed << "missed";
    Q_EMIT bringBackFinished(token, placed, missed);
    scheduleDissolve();
}

} // namespace Kadunce
