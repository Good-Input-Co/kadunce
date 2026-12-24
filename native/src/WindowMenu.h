/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <QDBusContext>
#include <QDBusServiceWatcher>
#include <QElapsedTimer>
#include <QJsonObject>
#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QString>
#include <QTimer>

#include <memory>
#include <optional>

namespace KWin
{
class EffectWindow;
class LogicalOutput;
class Window;
}

namespace Kadunce
{
class Effect;

// The menu of a window's title bar, for a shell that draws its own
// (TETTEGOUCHE-CONTEXT.md § Window menu). While one program claims it, each
// way KWin's own menu opens (a right-click on the title bar, its application
// icon, an application's request from a bar of its own, Alt+F3) tells that
// program what the window is and can do, in place of KWin's menu; a finger
// held on a title bar and lifted without moving does too. With no claim KWin's
// menu is untouched.
class WindowMenu : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "co.goodinput.Kadunce.WindowMenu")

public:
    explicit WindowMenu(Effect *effect);
    ~WindowMenu() override;

public Q_SLOTS:
    Q_SCRIPTABLE bool claim();
    Q_SCRIPTABLE void release();
    // Does to a window what its menu offers. Only the claimant may ask.
    Q_SCRIPTABLE bool perform(const QString &windowId, const QString &action, const QString &argument);

Q_SIGNALS:
    // A menu is wanted; `window` is a JSON object.
    Q_SCRIPTABLE void wanted(const QString &window);
    // What the last menu was told no longer holds: its window or a display is
    // gone, or KWin's own menu came in its place.
    Q_SCRIPTABLE void over(const QString &windowId);

private:
    struct Hands;
    enum class Opened { Pointer, Hold, Icon, Keys };
    void windowAdded(KWin::EffectWindow *window);
    void open(KWin::Window *window);
    void held(KWin::Window *window, QPointF at);
    void tell(KWin::Window *window, Opened opened, QPointF at);
    // Table, and Spread on its own display, put a window in the hand, where it
    // has no menu.
    [[nodiscard]] bool inHand(const KWin::Window *window) const;
    void unanswered();
    void outdated();
    [[nodiscard]] QJsonObject describe(KWin::Window *window) const;
    [[nodiscard]] bool isCard(KWin::EffectWindow *window) const;
    // The way Meta+Shift and an arrow would send it to that display from where
    // it stands: "left", "right" or nothing.
    [[nodiscard]] QString keyTo(KWin::EffectWindow *window, KWin::LogicalOutput *output) const;
    bool toDisplay(KWin::EffectWindow *window, const QString &name);
    bool toWorkspace(KWin::EffectWindow *window, const QString &id);
    [[nodiscard]] bool fromClaimant() const;

    Effect *m_effect;
    QString m_claimant;
    qint64 m_claimantPid = 0;
    QDBusServiceWatcher m_watcher;
    std::unique_ptr<Hands> m_hands;
    // The claimant's menu, on its way since then, gets the keys as it opens.
    QElapsedTimer m_told;
    // A claimant that opens nothing, frozen say, leaves the person to KWin's menu.
    QTimer m_patience;
    QPointer<KWin::Window> m_askedFor;
    QString m_askedId;
    QPointF m_askedAt;
    bool m_letThrough = false;
    QPointer<KWin::EffectWindow> m_kwinsMenu;
};
}
