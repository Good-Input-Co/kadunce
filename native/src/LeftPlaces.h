/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QRectF>
#include <QString>

#include <functional>

namespace KWin
{
class Window;
}

namespace Kadunce
{
// KWin remembers where each window stood with every set of displays, and puts
// it back there as that set returns. A place Kadunce kept a window out of
// sight is remembered so too, and nobody brings it back once Kadunce is gone.
// So as Kadunce lets every window go it corrects what KWin remembers: with
// each set of displays had since, a window whose display is missing stands
// whole on another, one that waits for its display stands whole on that, and
// any other place is forgotten, which leaves the window where it is.
class LeftPlaces : public QObject
{
public:
    // `held` says whether a Board keeps a window's place itself.
    LeftPlaces(QObject *parent, std::function<bool(KWin::Window *)> held);
    // `homes` names the display that windows on another one are to go back to
    // once it is plugged in again.
    void correct(const QHash<KWin::Window *, QString> &homes, bool held = true);
    // The windows that stood on that display when it was unplugged with no
    // Board holding them: Kadunce was not loaded, or their workspace not yet
    // entered. Asked once, as it is plugged in.
    [[nodiscard]] QList<KWin::Window *> takeCameFrom(const QString &uuid);
    // The name a display had as it went away, empty for one never seen. KWin
    // knows a monitor again on another socket, where it has another name.
    [[nodiscard]] QString nameItLeftWith(const QString &uuid) const { return m_leftWith.value(uuid); }

private:
    struct Display {
        QString uuid;
        QString name;
        // Its room between the panels.
        QRectF room;
    };
    void look();
    const std::function<bool(KWin::Window *)> m_held;
    // The set of displays last seen.
    QString m_seen;
    // By the uuid of a display not there.
    QHash<QString, QList<QPointer<KWin::Window>>> m_cameFrom;
    QHash<QString, QString> m_leftWith;
    // Those had while Kadunce runs, by KWin's own name for the set.
    QHash<QString, QList<Display>> m_sets;
};
// Windows given back to one and the same spot, as those opened as cards are,
// step down from it in turn, so the title bar of each can be reached.
void stepApart();
}
