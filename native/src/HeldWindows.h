/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <QDBusContext>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QRectF>
#include <QString>
#include <QTimer>

#include <memory>
#include <vector>

namespace KWin
{
class EffectWindow;
class Window;
}

namespace Kadunce
{
class Effect;

// An application's own window, kept beside the cards for a shell that shows
// and folds it, as a panel does its popup (REQUESTS.md § A window held beside
// the cards). It is the application's live window and never a picture of it:
// folded, it is only out of sight, and what runs in it goes on. It is no card,
// no pane and in no list of windows while it is held, and becomes an ordinary
// window again when it is let go or Kadunce stops.
class HeldWindows : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "co.goodinput.Kadunce.Held")

public:
    explicit HeldWindows(Effect *effect);
    ~HeldWindows() override;

    // Takes a window waited for, before anything else here sees it.
    bool take(KWin::EffectWindow *window);
    [[nodiscard]] bool holds(const KWin::Window *window) const;

public Q_SLOTS:
    // Holds the next window of a program started with KADUNCE_HOLD=id in its
    // environment, at this place in the desktop's own coordinates. The caller
    // makes up the id.
    Q_SCRIPTABLE bool hold(const QString &id, double x, double y, double width, double height);
    // Brings it up where the person is, in use.
    Q_SCRIPTABLE bool show(const QString &id);
    Q_SCRIPTABLE bool place(const QString &id, double x, double y, double width, double height);
    Q_SCRIPTABLE bool fold(const QString &id);
    // Whether it goes along from workspace to workspace.
    Q_SCRIPTABLE bool follow(const QString &id, bool along);
    // Asks its application to close it, as a close button does.
    Q_SCRIPTABLE bool close(const QString &id);
    // Makes it an ordinary window again.
    Q_SCRIPTABLE bool release(const QString &id);
    // Every held window, a JSON array, for a shell that starts again.
    Q_SCRIPTABLE QString windows() const;

Q_SIGNALS:
    // Kadunce started, or is about to stop.
    Q_SCRIPTABLE void available(bool here);
    Q_SCRIPTABLE void changed(const QString &window);
    // Its window closed, or none came.
    Q_SCRIPTABLE void gone(const QString &id);

private:
    struct Held;
    [[nodiscard]] Held *asked(const QString &id);
    [[nodiscard]] QJsonObject describe(const Held &held) const;
    void tell(const Held &held);
    void drop(Held *held);
    void letGo(Held &held);
    // Where it stands now: its own place, or all the room over docked keys
    // that type into it.
    [[nodiscard]] QRectF wanted(const Held &held) const;
    void settle();

    Effect *m_effect;
    std::vector<std::unique_ptr<Held>> m_held;
    QTimer m_settle;
    QMetaObject::Connection m_keysMove;
};
}
