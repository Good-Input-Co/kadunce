#pragma once
#include "ReleasePlace.h"

#include <effect/effecthandler.h>
#include <window.h>

#include <QTimer>

#include <type_traits>

namespace Kadunce {
// How long a window nobody sees is kept drawing to answer the size it was given.
constexpr int AnswersWithinMs = 2000;

inline const QString AnswerWait = QStringLiteral("KadunceAnswerWait");

// Whether a window was just given its own place back and has not drawn at that
// size yet, so that its frame is still the one it had as a card.
inline bool givenBackUnanswered(const KWin::Window *client)
{
    return client->findChild<QTimer *>(AnswerWait, Qt::FindDirectChildrenOnly) != nullptr;
}

// The place to remember as a window's own.
inline KWin::RectF ownFrame(const KWin::Window *client)
{
    return givenBackUnanswered(client) ? client->moveResizeGeometry() : client->frameGeometry();
}

// KWin stops a window that is minimized or on a workspace not shown from
// drawing. Its application then accepts a size without ever taking it, and
// KWin forgets the size it asked for: the window would stay at its card's size
// for good. It is kept drawing, unseen, until it stands at that size. KWin never
// unloads an effect's code, so the wait may end after Kadunce is switched off.
inline void drawUntilAnswered(KWin::Window *client)
{
    if (client->isDeleted() || !client->output()
        || client->frameGeometry().size() == client->moveResizeGeometry().size()) return;
    if (givenBackUnanswered(client)) return;
    auto *wait = new QTimer(client);
    wait->setObjectName(AnswerWait);
    wait->setSingleShot(true);
    const auto rest = [client, wait] {
        QObject::disconnect(client, nullptr, wait, nullptr);
        wait->disconnect();
        wait->stop();
        wait->setObjectName(QString());
        wait->deleteLater();
        client->unrefOffscreenRendering();
    };
    client->refOffscreenRendering();
    QObject::connect(client, &KWin::Window::frameGeometryChanged, wait, [client, rest] {
        if (client->frameGeometry().size() == client->moveResizeGeometry().size()) rest();
    });
    QObject::connect(wait, &QTimer::timeout, wait, rest);
    wait->start(AnswersWithinMs);
}

// Mechanics only: callers retain output choice, focus/stacking order and
// mutation guards. Preserve the tested fullscreen restoration sequence.
template<class Client, class Snapshot, class Valid>
bool restoreWindowStateChecked(Client *client, const Snapshot &snapshot,
                        const KWin::RectF &geometry, bool preserveRestoreGeometry,
                        bool manageMinimized, bool minimized, Valid valid)
{
    const auto step = [&](auto action) {
        if (!valid()) return false;
        action();
        return valid();
    };
    if (!step([&] { if (client->isFullScreen()) client->setFullScreen(false); })) return false;
    if (!step([&] { if (client->maximizeMode() != KWin::MaximizeRestore) client->maximize(KWin::MaximizeRestore); })) return false;
    if (!step([&] { if (client->quickTileMode() != KWin::QuickTileMode{}) {
        client->setQuickTileMode(KWin::QuickTileMode{}, client->frameGeometry().center());
    } })) return false;
    if (!step([&] { if (manageMinimized) client->setMinimized(false); })) return false;
    if (!step([&] { client->moveResize(geometry); })) return false;
    // Given back maximized, it keeps a smaller place to restore to: never the
    // maximized room itself (ReleasePlace.h).
    const bool maximized = snapshot.quickTileMode == KWin::QuickTileMode{}
        && snapshot.maximizeMode != KWin::MaximizeRestore;
    // The room is KWin's; a stand-in client has none, and keeps its place.
    QRectF work;
    if constexpr (std::is_base_of_v<KWin::Window, Client>) {
        if (const auto *room = maximized ? client->moveResizeOutput() : nullptr; room && KWin::effects)
            work = QRectF(KWin::effects->clientArea(KWin::MaximizeArea, room));
    }
    const KWin::RectF restoreBeneath = maximized
        ? KWin::RectF(restoreBeneathMaximize(
              preserveRestoreGeometry ? QRectF(snapshot.floatingGeometry) : QRectF(), QRectF(geometry), work))
        : geometry;
    if (!step([&] { if (snapshot.quickTileMode != KWin::QuickTileMode{}) {
        client->setQuickTileMode(snapshot.quickTileMode, geometry.center());
    } else if (snapshot.maximizeMode != KWin::MaximizeRestore) {
        client->maximize(snapshot.maximizeMode, restoreBeneath);
    } })) return false;
    if (!step([&] { if (snapshot.fullScreen) client->setFullScreen(true); })) return false;
    if (!step([&] { if (maximized && preserveRestoreGeometry && !work.isEmpty()) {
        client->setGeometryRestore(restoreBeneath);
    } else if (preserveRestoreGeometry && snapshot.floatingGeometry.isValid()) {
        client->setGeometryRestore(snapshot.floatingGeometry);
    } })) return false;
    if (!step([&] { if (preserveRestoreGeometry && snapshot.fullscreenRestoreGeometry.isValid()) {
        client->setFullscreenGeometryRestore(snapshot.fullscreenRestoreGeometry);
    } })) return false;
    if constexpr (std::is_base_of_v<KWin::Window, Client>) {
        if (!step([&] { drawUntilAnswered(client); })) return false;
    }
    return step([&] { if (manageMinimized) client->setMinimized(minimized); });
}

template<class Client, class Snapshot>
void restoreWindowState(Client *client, const Snapshot &snapshot,
                        const KWin::RectF &geometry, bool preserveRestoreGeometry,
                        bool manageMinimized = false, bool minimized = false)
{
    (void)restoreWindowStateChecked(client, snapshot, geometry, preserveRestoreGeometry,
                                   manageMinimized, minimized, [] { return true; });
}
}
