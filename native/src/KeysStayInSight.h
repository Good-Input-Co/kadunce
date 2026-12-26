// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "LogName.h"

#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <window.h>
#include <workspace.h>

#include <QDebug>
#include <QObject>
#include <QPointer>
#include <QTimer>

#include <functional>
#include <utility>

namespace Kadunce
{
// The keys never stay with a window on a workspace that is not shown: what is
// typed would go where nobody sees it. KWin gives them to one that was asked
// for on another workspace and kept there (BringHere.h, or Settings' "Don't
// change"), whoever asked: Search, the dock, a link or the application itself.
// It leaves them with one its own workspace change took away, as the dock's
// "Move to workspace" does. Looked at on the next turn, so a move that takes
// the person along is over by then, the keys go back to the window that had
// them last here, else to the one KWin would choose on this workspace, else
// to none.
class KeysStayInSight final : public QObject
{
public:
    // A window in the hand crosses workspaces with the person.
    std::function<bool(KWin::EffectWindow *)> inHand;
    // Told which window gets them back where they return to it, before they
    // do, and none once done: focus returning is not a pick of that window.
    std::function<void(KWin::EffectWindow *)> returning;
    explicit KeysStayInSight(QObject *parent)
        : QObject(parent)
    {
        connect(KWin::effects, &KWin::EffectsHandler::windowActivated, this, [this](KWin::EffectWindow *window) {
            if (!window || !window->window()) return;
            if (window->window()->isOnCurrentDesktop()) m_last = window->window();
            else lookSoon();
        });
    }

    // A window kept on its workspace after raising itself waits there for
    // attention, which KWin ends as it gives the window the keys. Any other
    // left there, as those restored at sign-in, stays quiet.
    void waits(KWin::Window *window) { m_waits = window; }

    // A window's workspaces changed.
    void moved(KWin::EffectWindow *window)
    {
        if (window && window == KWin::effects->activeWindow() && !window->isOnCurrentDesktop()) lookSoon();
    }

    // Where the keys are now, put right at once.
    void look()
    {
        KWin::Window *away = KWin::workspace()->activeWindow();
        if (!away || away->isDeleted() || away->isOnCurrentDesktop() || away->effectWindow()->isUserMove()
            || (inHand && inHand(away->effectWindow()))) return;
        const bool returns = canHaveKeys(m_last);
        KWin::Window *back = returns ? m_last.data() : topmostHere();
        qInfo() << "Kadunce" << logNameOf(away->effectWindow())
                << "had the keys on a workspace not shown; they go back to"
                << (back ? logNameOf(back->effectWindow()) : QStringLiteral("no window"));
        const bool waits = std::exchange(m_waits, nullptr) == away;
        if (returns && returning) returning(back->effectWindow());
        if (!back || !KWin::workspace()->requestFocus(back)) KWin::workspace()->resetFocus();
        if (returning) returning(nullptr);
        if (waits) away->demandAttention(true);
    }

private:
    static bool canHaveKeys(const KWin::Window *window)
    {
        return window && !window->isDeleted() && window->isClient() && window->isShown()
            && window->isOnCurrentDesktop() && window->wantsInput();
    }
    // The one in front on the workspace shown, its desktop last; on the
    // display in use where there is one.
    static KWin::Window *topmostHere()
    {
        KWin::Window *elsewhere = nullptr;
        const auto stack = KWin::workspace()->stackingOrder();
        for (auto it = stack.crbegin(); it != stack.crend(); ++it) {
            if (!canHaveKeys(*it) || (*it)->isDock()) continue;
            if ((*it)->output() == KWin::workspace()->activeOutput()) return *it;
            if (!elsewhere && !(*it)->isDesktop()) elsewhere = *it;
        }
        return elsewhere;
    }
    void lookSoon()
    {
        if (std::exchange(m_looking, true)) return;
        QTimer::singleShot(0, this, [this] {
            m_looking = false;
            look();
        });
    }
    QPointer<KWin::Window> m_last;
    QPointer<KWin::Window> m_waits;
    bool m_looking = false;
};
} // namespace Kadunce
