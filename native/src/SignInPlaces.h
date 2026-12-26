/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <effect/effectwindow.h>

#include <QPointer>
#include <QString>

#include <functional>

namespace Kadunce
{
// A window the session reopened, kept out of sight until they have settled.
struct SignInHeld {
    QPointer<KWin::EffectWindow> window;
    std::function<void()> admit;
    // The display it opened on, before it was sent to the one it had.
    QString openedOn = QString();
};

// One whose display was not here at sign-in, and the display it waits for.
struct SignInAway {
    QPointer<KWin::EffectWindow> window;
    QString output;
    // Where it stands meanwhile: moved from there, it is the person's.
    QString stands = QString();
    // A saved layout the person opened stands it there, until it is put back.
    bool byLayout = false;
};

// A display that joined, and the one with the dock beside it.
struct DisplayJoin {
    QString from;
    QString to;
    bool returned = false;
    // Woke late as the session started: only what it had comes to it.
    bool signIn = false;
    // It stands in for one that is not here: what waits for that goes on it.
    bool standsIn = false;
};

// One that waited for a display not here, on the display that stands in.
struct LentTo {
    QPointer<KWin::EffectWindow> window;
    QString home;
    QString on;
    // As it was put there: used since, it stays.
    quint64 activated = 0;
    quint64 inputs = 0;
};
}
