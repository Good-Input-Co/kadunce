/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <QDBusContext>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QRectF>
#include <QSet>
#include <QString>
#include <QTimer>

#include <memory>
#include <vector>

namespace KWin
{
class EffectWindow;
class SurfaceInterface;
class Window;
class WindowPaintData;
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
    static constexpr char Laid[] = "kadunce-held";
    // Its corners and its edge, those of a popup.
    static constexpr double Corner = 12.0;
    // Mixed in linear light, where each is a quarter of the way from its window.
    static constexpr float Edge = 0.07F, LightEdge = 0.44F;

    explicit HeldWindows(Effect *effect);
    ~HeldWindows() override;

    // Takes a window waited for, before anything else here sees it.
    bool take(KWin::EffectWindow *window);
    [[nodiscard]] bool holds(const KWin::Window *window) const;
    // A held window, or a surface its shell lays over one.
    [[nodiscard]] bool standsWith(const KWin::Window *window) const;
    // Coming out of its origin or going into it.
    [[nodiscard]] bool moves(const KWin::EffectWindow *window) const;
    void move(const KWin::EffectWindow *window, int &mask, KWin::WindowPaintData &data) const;
    // Ends the moves that are over; whether any goes on.
    bool step();

public Q_SLOTS:
    // Holds the next window of a program started with KADUNCE_HOLD=id in its
    // environment, at this place in the desktop's own coordinates. The caller
    // makes up the id.
    Q_SCRIPTABLE bool hold(const QString &id, double x, double y, double width, double height);
    // Brings it up where the person is, in use.
    Q_SCRIPTABLE bool show(const QString &id);
    Q_SCRIPTABLE bool place(const QString &id, double x, double y, double width, double height);
    // The point it comes out of as it is shown, and goes into as it is folded.
    Q_SCRIPTABLE bool origin(const QString &id, double x, double y);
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
    struct Hands;
    [[nodiscard]] Held *asked(const QString &id);
    [[nodiscard]] QJsonObject describe(const Held &held) const;
    void tell(const Held &held);
    void drop(Held *held);
    void come(Held &held);
    void hide(Held &held);
    // Whether what it last was given was typing, and not a hand on it.
    void type(Held &held, bool typing);
    void lay(KWin::Window *surface);
    void letGo(Held &held);
    // Where it stands now: its own place, or all the room over docked keys
    // that type into it.
    [[nodiscard]] QRectF wanted(const Held &held) const;
    void settle();

    Effect *m_effect;
    std::vector<std::unique_ptr<Held>> m_held;
    // What its shell lays over it, such as its buttons: layer surfaces named
    // Laid, kept just above and out of sight where it is.
    QList<QPointer<KWin::Window>> m_laid;
    QSet<const KWin::SurfaceInterface *> m_covers;
    std::unique_ptr<Hands> m_hands;
    QTimer m_settle;
    QMetaObject::Connection m_keysMove;
};
}
