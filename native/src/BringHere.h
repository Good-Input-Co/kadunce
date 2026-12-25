// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "LogName.h"
#include "NewWindowApps.h"

#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <options.h>
#include <virtualdesktops.h>
#include <window.h>

#include <QDebug>

namespace Kadunce
{
// Whether an app asked for on another workspace is kept there, out of sight:
// Settings leaves every app where it is, or this one opens new windows here.
inline bool staysOutOfSight(KWin::EffectWindow *window, const QString &applicationIdentity)
{
    if (!window || window->isOnCurrentDesktop()) return false;
    switch (KWin::options->activationDesktopPolicy()) {
    case KWin::Options::SwitchToOtherDesktop: return false;
    case KWin::Options::BringToCurrentDesktop: return offersNewWindow(applicationIdentity);
    default: return true;
    }
}

// The workspace a window no workspace holds was just asked for from: one sent
// to a workspace, or opened there, is held only once that workspace is shown.
// KWin adds the one shown last, so a window given a second workspace from here
// is not taken for one coming here.
inline KWin::VirtualDesktop *askedForFrom(const KWin::EffectWindow *window)
{
    const auto desktops = window->desktops();
    return desktops.size() == 2 && desktops.constLast() == KWin::effects->currentDesktop() ? desktops.constFirst() : nullptr;
}

// An app asked for on another workspace, where Settings says apps come here
// (kwinrc [Windows] ActivationDesktopPolicy): KWin adds the workspace in use
// to the window's own, and Shuffle moves it instead, so one window never
// stands on two workspaces; an app that opens new windows is kept where it
// was instead, and so is a window that raised itself while the person was
// using another application (`personAsked` false, the latest press was in
// that application): it asks for attention there. `from` is the workspace
// that holds it; `press` names the latest press. True when it was moved,
// which tells KWin again and is handled then.
inline bool bringHereInstead(KWin::EffectWindow *window, KWin::VirtualDesktop *from, const QString &applicationIdentity,
                             bool personAsked, const QString &press)
{
    KWin::VirtualDesktop *shown = KWin::effects->currentDesktop();
    if (!window || !from || !shown || from == shown || window->isOnAllDesktops()
        || window->desktops().size() != 2 || !window->isOnDesktop(from) || !window->isOnDesktop(shown)
        || KWin::options->activationDesktopPolicy() != KWin::Options::BringToCurrentDesktop)
        return false;
    // An app that opens more than one window, a browser raising itself for a
    // link, stays where it is: its window stands in that workspace's layout,
    // and the dock opens such an app afresh here when it is asked for.
    if (offersNewWindow(applicationIdentity)) {
        qInfo() << "Kadunce" << logNameOf(window) << "asked to come here from workspace" << from->name()
                << "stays there, as an app that opens new windows";
        KWin::effects->windowToDesktops(window, {from});
        return true;
    }
    if (!personAsked) {
        qInfo() << "Kadunce" << logNameOf(window) << "raised itself from workspace" << from->name()
                << "and stays there asking for attention; the latest press was" << press;
        KWin::effects->windowToDesktops(window, {from});
        if (window->window()) window->window()->demandAttention(true);
        return true;
    }
    qInfo() << "Kadunce" << logNameOf(window) << "brought here from workspace" << from->name()
            << "moves rather than standing on both";
    KWin::effects->windowToDesktops(window, {shown});
    return true;
}
} // namespace Kadunce
