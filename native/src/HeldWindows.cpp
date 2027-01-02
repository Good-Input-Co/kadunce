/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "HeldWindows.h"
#include "EffectInternal.h"

#include <inputmethod.h>
#include <main.h>
#include <virtualdesktops.h>
#include <window.h>
#include <workspace.h>

#include <QDBusConnection>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>

#include <algorithm>

namespace Kadunce
{
namespace
{
// How long an application may take to open its window.
constexpr int AwaitMs = 20000;
// How long a window just opened may take to draw at its own place before it is
// shown as it is.
constexpr int DrawMs = 400;
// The smallest place a window is held at.
constexpr double Least = 120.0;

// Whether a process carries this hold's id in its environment, which whatever
// it starts inherits: a launcher often starts an application through a script
// or a wrapper of its own. Asked for before the application starts, a hold
// can't come too late for a window that opens at once.
bool carries(qint64 process, const QString &id)
{
    QFile environment(QStringLiteral("/proc/%1/environ").arg(process));
    return process > 1 && environment.open(QIODevice::ReadOnly)
        && environment.readAll().split('\0').contains("KADUNCE_HOLD=" + id.toLatin1());
}

bool isId(const QString &id)
{
    return id.size() >= 16 && id.size() <= 64
        && std::all_of(id.cbegin(), id.cend(), [](QChar each) { return each == QLatin1Char('-') || (each.unicode() < 128 && each.isLetterOrNumber()); });
}
}

struct HeldWindows::Held {
    QString id;
    QRectF place;
    bool along = false;
    bool folded = false;
    QPointer<KWin::Window> window;
    QTimer await;
    // What the window was before it was held.
    bool taskbar = false, pager = false, switcher = false, above = false, border = false;
};

HeldWindows::HeldWindows(Effect *effect)
    : m_effect(effect)
{
    if (!QDBusConnection::sessionBus().registerObject(QStringLiteral("/Kadunce/Held"), this,
            QDBusConnection::ExportScriptableSlots | QDBusConnection::ExportScriptableSignals))
        qWarning() << "Kadunce" << Revision << "could not publish the held windows interface";
    // Once the keys and the field they type into have both changed.
    m_settle.setSingleShot(true);
    m_settle.setInterval(0);
    connect(&m_settle, &QTimer::timeout, this, &HeldWindows::settle);
    const auto soon = [this] { m_settle.start(); };
    const auto panel = [this, soon] {
        disconnect(m_keysMove);
        KWin::InputMethod *method = KWin::kwinApp()->inputMethod();
        if (KWin::Window *keys = method ? method->panel() : nullptr)
            m_keysMove = connect(keys, &KWin::Window::frameGeometryChanged, this, soon);
        soon();
    };
    connect(KWin::effects, &KWin::EffectsHandler::inputPanelChanged, this, panel);
    if (KWin::InputMethod *method = KWin::kwinApp()->inputMethod()) {
        connect(method, &KWin::InputMethod::visibleChanged, this, soon);
        connect(method, &KWin::InputMethod::activeWindowChanged, this, soon);
    }
    connect(KWin::effects, &KWin::EffectsHandler::screenAdded, this, soon);
    connect(KWin::effects, &KWin::EffectsHandler::screenRemoved, this, soon);
    connect(KWin::effects, &KWin::EffectsHandler::desktopChanged, this, [this] {
        for (const auto &held : m_held) if (held->window && !held->along) tell(*held);
    });
    panel();
    Q_EMIT available(true);
}

HeldWindows::~HeldWindows()
{
    Q_EMIT available(false);
    QDBusConnection::sessionBus().unregisterObject(QStringLiteral("/Kadunce/Held"));
    // Nothing that runs in them is lost: each is left in sight, an ordinary
    // window with its own title bar.
    for (const auto &held : m_held) letGo(*held);
}

bool HeldWindows::holds(const KWin::Window *window) const
{
    return window && std::any_of(m_held.cbegin(), m_held.cend(), [window](const auto &held) { return held->window == window; });
}

HeldWindows::Held *HeldWindows::asked(const QString &id)
{
    if (!m_effect->callerMayDrive(this)) return nullptr;
    const auto found = std::find_if(m_held.begin(), m_held.end(), [&id](const auto &held) { return held->id == id; });
    return found == m_held.end() ? nullptr : found->get();
}

bool HeldWindows::hold(const QString &id, double x, double y, double width, double height)
{
    if (!m_effect->callerMayDrive(this) || !isId(id) || width < Least || height < Least
        || std::any_of(m_held.cbegin(), m_held.cend(), [&id](const auto &held) { return held->id == id; })) return false;
    auto held = std::make_unique<Held>();
    held->id = id;
    held->place = QRectF(x, y, width, height);
    held->await.setSingleShot(true);
    connect(&held->await, &QTimer::timeout, this, [this, waiting = held.get()] {
        if (!waiting->window) drop(waiting);
    });
    held->await.start(AwaitMs);
    m_held.push_back(std::move(held));
    return true;
}

bool HeldWindows::take(KWin::EffectWindow *added)
{
    KWin::Window *window = added && added->isNormalWindow() ? added->window() : nullptr;
    if (!window || window->isTransient() || window->inherits("KWin::LayerShellV1Window")) return false;
    const auto found = std::find_if(m_held.begin(), m_held.end(), [window](const auto &held) {
        return !held->window && carries(window->pid(), held->id);
    });
    if (found == m_held.end()) return false;
    Held &held = **found;
    held.await.stop();
    held.window = window;
    held.taskbar = window->skipTaskbar();
    held.pager = window->skipPager();
    held.switcher = window->skipSwitcher();
    held.above = window->keepAbove();
    held.border = window->noBorder();
    window->setSkipTaskbar(true);
    window->setSkipPager(true);
    window->setSkipSwitcher(true);
    window->setKeepAbove(true);
    window->setNoBorder(true);
    // The shell shows where it comes from, and KWin's opening animation would
    // draw it at the size its application first gave it.
    added->setData(KWin::WindowAddedGrabRole, QVariant::fromValue(static_cast<void *>(this)));
    connect(window, &KWin::Window::closed, this, [this, closing = &held] { drop(closing); });
    connect(window, &KWin::Window::frameGeometryChanged, &m_settle, qOverload<>(&QTimer::start));
    connect(window, &KWin::Window::desktopsChanged, this, [this, one = &held] { tell(*one); });
    if (held.along) window->setOnAllDesktops(true);
    window->setOpacity(0.0);
    const auto seen = [this, one = QPointer<KWin::Window>(window)] {
        if (one && one->opacity() < 1.0 && holds(one)) one->setOpacity(1.0);
    };
    connect(window, &KWin::Window::frameGeometryChanged, this, [seen, window, place = held.place] {
        if (QRectF(window->frameGeometry()).size() == place.size()) seen();
    });
    QTimer::singleShot(DrawMs, this, seen);
    window->moveResize(KWin::RectF(wanted(held)));
    if (held.folded) window->setHidden(true);
    else KWin::workspace()->activateWindow(window, true);
    qInfo() << "Kadunce holds" << logNameOf(added) << "beside the cards at" << held.place;
    tell(held);
    return true;
}

QRectF HeldWindows::wanted(const Held &held) const
{
    KWin::LogicalOutput *output = KWin::effects->screenAt(held.place.center().toPoint());
    if (!output) return held.place;
    const QRectF area(m_effect->workAreaForCardStage(output));
    const auto keys = m_effect->inputPanelTopForCardStage(output);
    if (keys && held.window && !held.folded
        && m_effect->keyboardTypesIntoForCardStage(held.window->effectWindow())) {
        const double gutter = m_effect->m_cardStage->cardGutter();
        const QRectF room(area.left() + gutter, area.top() + gutter, area.width() - 2 * gutter,
                          *keys - area.top() - 2 * gutter);
        if (room.width() >= Least && room.height() >= Least) return room;
    }
    // A display that became smaller keeps it in sight.
    QRectF place = held.place;
    const QRectF whole(output->geometry());
    place.setSize(place.size().boundedTo(whole.size()));
    place.moveLeft(std::clamp(place.left(), whole.left(), whole.right() - place.width()));
    place.moveTop(std::clamp(place.top(), whole.top(), whole.bottom() - place.height()));
    return place;
}

void HeldWindows::settle()
{
    for (const auto &held : m_held) {
        const KWin::EffectWindow *drawn = held->window ? held->window->effectWindow() : nullptr;
        if (!drawn || drawn->isUserMove() || drawn->isUserResize()) continue;
        const QRectF place = wanted(*held);
        if (QRectF(held->window->moveResizeGeometry()) != place) held->window->moveResize(KWin::RectF(place));
    }
}

bool HeldWindows::show(const QString &id)
{
    Held *held = asked(id);
    if (!held) return false;
    held->folded = false;
    if (!held->window) return true;
    // One that stays on its workspace comes to this one when it is asked for.
    if (!held->along && !held->window->isOnCurrentDesktop())
        held->window->setDesktops({KWin::VirtualDesktopManager::self()->currentDesktop()});
    held->window->setHidden(false);
    settle();
    KWin::workspace()->activateWindow(held->window, true);
    tell(*held);
    return true;
}

bool HeldWindows::place(const QString &id, double x, double y, double width, double height)
{
    Held *held = asked(id);
    if (!held || width < Least || height < Least) return false;
    held->place = QRectF(x, y, width, height);
    settle();
    return true;
}

bool HeldWindows::fold(const QString &id)
{
    Held *held = asked(id);
    if (!held) return false;
    held->folded = true;
    if (held->window) held->window->setHidden(true);
    settle();
    tell(*held);
    return true;
}

bool HeldWindows::follow(const QString &id, bool along)
{
    Held *held = asked(id);
    if (!held) return false;
    held->along = along;
    // KWin leaves one that no longer goes along on the workspace shown.
    if (held->window) held->window->setOnAllDesktops(along);
    tell(*held);
    return true;
}

bool HeldWindows::close(const QString &id)
{
    Held *held = asked(id);
    if (!held) return false;
    if (held->window) held->window->closeWindow();
    else drop(held);
    return true;
}

bool HeldWindows::release(const QString &id)
{
    Held *held = asked(id);
    if (!held) return false;
    const QPointer<KWin::Window> window = held->window;
    letGo(*held);
    drop(held);
    // It opens now, as far as the cards can tell.
    if (window && window->effectWindow()) m_effect->handleWindowAdded(window->effectWindow());
    return true;
}

void HeldWindows::letGo(Held &held)
{
    KWin::Window *window = held.window;
    if (!window || window->isDeleted()) return;
    disconnect(window, nullptr, this, nullptr);
    disconnect(window, nullptr, &m_settle, nullptr);
    window->setSkipTaskbar(held.taskbar);
    window->setSkipPager(held.pager);
    window->setSkipSwitcher(held.switcher);
    window->setKeepAbove(held.above);
    window->setNoBorder(held.border);
    window->setOpacity(1.0);
    if (held.along) window->setOnAllDesktops(false);
    window->setHidden(false);
    held.window.clear();
}

void HeldWindows::drop(Held *held)
{
    const auto found = std::find_if(m_held.begin(), m_held.end(), [held](const auto &each) { return each.get() == held; });
    if (found == m_held.end()) return;
    const QString id = held->id;
    // Its timer may be what asked.
    held->await.disconnect(this);
    std::shared_ptr<Held> leaving = std::move(*found);
    m_held.erase(found);
    QTimer::singleShot(0, this, [leaving] {});
    Q_EMIT gone(id);
}

QJsonObject HeldWindows::describe(const Held &held) const
{
    const KWin::Window *window = held.window;
    return {
        {QStringLiteral("id"), held.id},
        {QStringLiteral("process"), window ? window->pid() : 0},
        {QStringLiteral("open"), window != nullptr},
        {QStringLiteral("windowId"), window ? window->internalId().toString(QUuid::WithoutBraces) : QString()},
        {QStringLiteral("title"), window ? window->caption() : QString()},
        {QStringLiteral("folded"), held.folded},
        {QStringLiteral("along"), held.along},
        {QStringLiteral("here"), window && window->isOnCurrentDesktop()},
        {QStringLiteral("workspace"), window && !window->desktops().isEmpty() ? window->desktops().constFirst()->name() : QString()},
    };
}

void HeldWindows::tell(const Held &held)
{
    Q_EMIT changed(QString::fromUtf8(QJsonDocument(describe(held)).toJson(QJsonDocument::Compact)));
}

QString HeldWindows::windows() const
{
    QJsonArray all;
    for (const auto &held : m_held) all.append(describe(*held));
    return QString::fromUtf8(QJsonDocument(all).toJson(QJsonDocument::Compact));
}
}
