/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "WindowMenu.h"
#include "BoardStage.h"
#include "EffectInternal.h"
#include "LogPlace.h"
#include "StackScrub.h"

#include <KDecoration3/Decoration>
#include <KDecoration3/DecorationButton>

#include <input_event.h>
#include <input_event_spy.h>
#include <options.h>
#include <useractions.h>
#include <virtualdesktops.h>
#include <window.h>
#include <workspace.h>

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QJsonArray>
#include <QJsonDocument>

namespace Kadunce
{
namespace
{
// The menu's room below a title bar, and how far left of a held finger it
// opens, so that the hand does not cover it.
constexpr double BelowBar = 8.0;
constexpr double LeftOfFinger = 160.0;
constexpr double UnderFinger = 24.0;
// The bar an application draws itself is about this tall, its icon in the
// square that starts it.
constexpr double OwnBar = 44.0;
// How long the claimant's window may take to come and still get the keys.
constexpr qint64 AwaitMs = 2000;
// How long it may take to come at all before KWin's menu does.
constexpr int PatienceMs = 1500;

const QHash<QString, KWin::Options::WindowOperation> &operations()
{
    using Op = KWin::Options;
    static const QHash<QString, Op::WindowOperation> all{
        {QStringLiteral("maximize"), Op::MaximizeOp},
        {QStringLiteral("minimize"), Op::MinimizeOp},
        {QStringLiteral("fullScreen"), Op::FullScreenOp},
        {QStringLiteral("close"), Op::CloseOp},
        {QStringLiteral("keepAbove"), Op::KeepAboveOp},
        {QStringLiteral("keepBelow"), Op::KeepBelowOp},
        {QStringLiteral("move"), Op::UnrestrictedMoveOp},
        {QStringLiteral("resize"), Op::ResizeOp},
        {QStringLiteral("noBorder"), Op::NoBorderOp},
        {QStringLiteral("excludeFromCapture"), Op::ExcludeFromCaptureOp},
        {QStringLiteral("shortcut"), Op::SetupWindowShortcutOp},
        {QStringLiteral("windowRules"), Op::WindowRulesOp},
        {QStringLiteral("applicationRules"), Op::ApplicationRulesOp},
    };
    return all;
}

QJsonArray rectangle(const QRectF &rect)
{
    return {rect.x(), rect.y(), rect.width(), rect.height()};
}

KDecoration3::DecorationButton *buttonAt(const KWin::Window *window, QPointF at)
{
    const QPointF here = at - QPointF(window->pos());
    const auto buttons = window->decoration()->findChildren<KDecoration3::DecorationButton *>();
    for (KDecoration3::DecorationButton *button : buttons)
        if (button->isVisible() && QRectF(button->geometry()).contains(here)) return button;
    return nullptr;
}

// On the title bar KWin draws for a window, above what the window draws.
bool onTitleBar(const KWin::Window *window, QPointF at)
{
    return window && !window->isDeleted() && window->decoration()
        && QRectF(window->frameGeometry()).contains(at) && at.y() < QRectF(window->clientGeometry()).top();
}

// KWin's own search finds nothing while an effect holds the pointer, as it is
// when a mouse was left at an edge that turns the view.
KWin::Window *windowUnder(QPointF at)
{
    if (!KWin::effects->isMouseInterception() || KWin::effects->isScreenLocked()) return KWin::input()->findToplevel(at);
    const auto stacking = KWin::workspace()->stackingOrder();
    for (auto each = stacking.crbegin(); each != stacking.crend(); ++each) {
        KWin::Window *window = *each;
        if (!window->isDeleted() && window->isOnCurrentActivity() && window->isOnCurrentDesktop() && !window->isMinimized()
            && !window->isHidden() && !window->isHiddenByShowDesktop() && window->readyForPainting() && window->hitTest(at)) return window;
    }
    return nullptr;
}

bool mayDrawItsOwnBar(const KWin::Window *window)
{
    return !window->decoration() && window->isNormalWindow() && !window->isFullScreen();
}

// Under the title bar, the window's own too, or under the top edge of a window
// that fills the display.
double underBar(const KWin::Window *window)
{
    const double top = QRectF(window->frameGeometry()).top();
    return (window->decoration() ? std::max(top, QRectF(window->clientGeometry()).top()) : mayDrawItsOwnBar(window) ? top + OwnBar : top) + BelowBar;
}

KWin::EffectWindow *windowNamed(const QString &id)
{
    if (id.isEmpty()) return nullptr;
    const auto windows = KWin::effects->stackingOrder();
    for (KWin::EffectWindow *window : windows)
        if (!window->isDeleted() && window->window() && windowIdentity(window) == id) return window;
    return nullptr;
}
} // namespace

// Hears where the person last pointed, touched or typed, and acts on none of
// it: what a menu opens at, and a finger held on a title bar.
struct WindowMenu::Hands final : KWin::InputEventSpy {
    WindowMenu *menu;
    enum class By { Pointer, Touch, Keys } by = By::Pointer;
    QPointF at;
    Qt::MouseButton button = Qt::NoButton;
    qint64 pressed = 0;
    struct Finger {
        qint32 id = -1;
        QPointF start;
        QPointer<KWin::Window> window;
        // On a title bar, or the window's own, which only its client knows:
        // that one tells itself by asking KWin to move the window.
        bool onBar = false;
    };
    std::optional<Finger> finger;
    QMetaObject::Connection begins;
    int down = 0;

    explicit Hands(WindowMenu *owner) : menu(owner) { KWin::input()->installInputEventSpy(this); }
    void pointerMotion(KWin::PointerMotionEvent *event) override
    {
        by = By::Pointer;
        at = event->position;
    }
    void pointerButton(KWin::PointerButtonEvent *event) override
    {
        by = By::Pointer;
        at = event->position;
        if (event->state != KWin::PointerButtonState::Pressed) return;
        button = event->button;
        pressed = steadyMs();
    }
    void keyboardKey(KWin::KeyboardKeyEvent *event) override
    {
        if (event->state == KWin::KeyboardKeyState::Pressed) by = By::Keys;
    }
    void touchDown(KWin::TouchDownEvent *event) override
    {
        by = By::Touch;
        at = event->pos;
        pressed = steadyMs();
        finger.reset();
        if (++down > 1) return;
        KWin::Window *window = windowUnder(event->pos);
        if (onTitleBar(window, event->pos)) {
            if (!buttonAt(window, event->pos)) finger = Finger{event->id, event->pos, window, true};
        } else if (window && !window->decoration() && window->isNormalWindow() && window->effectWindow()) {
            finger = Finger{event->id, event->pos, window};
            QObject::disconnect(begins);
            begins = QObject::connect(window->effectWindow(), &KWin::EffectWindow::windowStartUserMovedResized, menu,
                                      [this](KWin::EffectWindow *moved) {
                if (finger && finger->window && moved->window() == finger->window && moved->isUserMove()) finger->onBar = true;
            });
        }
    }
    void touchMotion(KWin::TouchMotionEvent *event) override
    {
        if (finger && finger->id == event->id && QLineF(finger->start, event->pos).length() >= StackScrubSlop)
            finger.reset();
    }
    void touchUp(KWin::TouchUpEvent *event) override
    {
        down = std::max(0, down - 1);
        const auto lifted = std::exchange(finger, std::nullopt);
        QObject::disconnect(begins);
        if (!lifted || lifted->id != event->id || !lifted->window || !lifted->onBar || steadyMs() - pressed < StackScrubHoldMs) return;
        // Once whatever the hold began has let go of the window.
        QTimer::singleShot(0, menu, [owner = menu, window = lifted->window, start = lifted->start] {
            if (window) owner->held(window, start);
        });
    }
};

WindowMenu::WindowMenu(Effect *effect)
    : m_effect(effect)
{
    m_watcher.setConnection(QDBusConnection::sessionBus());
    m_watcher.setWatchMode(QDBusServiceWatcher::WatchForUnregistration);
    connect(&m_watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this](const QString &service) {
        m_watcher.removeWatchedService(service);
        if (service != m_claimant) return;
        qInfo() << "Kadunce gives the window menu back to KWin";
        m_claimant.clear();
    });
    if (!QDBusConnection::sessionBus().registerObject(QStringLiteral("/Kadunce/WindowMenu"), this,
            QDBusConnection::ExportScriptableSlots | QDBusConnection::ExportScriptableSignals))
        qWarning() << "Kadunce" << Revision << "could not publish the window menu interface";
    if (KWin::input()) m_hands = std::make_unique<Hands>(this);
    connect(KWin::effects, &KWin::EffectsHandler::windowAdded, this, &WindowMenu::windowAdded);
    connect(KWin::effects, &KWin::EffectsHandler::windowClosed, this, [this](KWin::EffectWindow *window) {
        if (m_askedFor && window->window() == m_askedFor) outdated();
    });
    connect(KWin::effects, &KWin::EffectsHandler::screenAdded, this, &WindowMenu::outdated);
    connect(KWin::effects, &KWin::EffectsHandler::screenRemoved, this, &WindowMenu::outdated);
    m_patience.setSingleShot(true);
    m_patience.setInterval(PatienceMs);
    connect(&m_patience, &QTimer::timeout, this, &WindowMenu::unanswered);
}

WindowMenu::~WindowMenu()
{
    QDBusConnection::sessionBus().unregisterObject(QStringLiteral("/Kadunce/WindowMenu"));
}

bool WindowMenu::claim()
{
    if (!calledFromDBus() || !m_effect->callerMayDrive(this)) return false;
    const QString caller = message().service();
    if (caller == m_claimant) return true;
    if (!m_claimant.isEmpty()) m_watcher.removeWatchedService(m_claimant);
    m_claimant = caller;
    m_claimantPid = connection().interface()->servicePid(caller).value();
    m_watcher.addWatchedService(caller);
    qInfo() << "Kadunce hands the window menu to" << caller << "process" << m_claimantPid;
    return true;
}

void WindowMenu::release()
{
    if (!fromClaimant()) return;
    m_watcher.removeWatchedService(m_claimant);
    m_claimant.clear();
}

bool WindowMenu::fromClaimant() const
{
    return calledFromDBus() && !m_claimant.isEmpty() && message().service() == m_claimant;
}

void WindowMenu::windowAdded(KWin::EffectWindow *window)
{
    if (m_claimant.isEmpty() || !window) return;
    KWin::UserActionsMenu *menu = KWin::workspace()->userActionsMenu();
    if (window->internalWindow() && menu && menu->hasWindow()) {
        if (std::exchange(m_letThrough, false)) m_kwinsMenu = window;
        // Its own submenus come with it.
        if (m_kwinsMenu && !m_kwinsMenu->isDeleted()) return;
        // KWin's menu is on its way up: never drawn, and gone by the next turn.
        const auto windows = KWin::workspace()->windows();
        const auto target = std::find_if(windows.cbegin(), windows.cend(),
                                         [menu](const KWin::Window *each) { return menu->isMenuWindow(each); });
        if (target == windows.cend()) return;
        window->window()->setOpacity(0.0);
        window->setData(KWin::WindowAddedGrabRole, QVariant::fromValue(static_cast<void *>(this)));
        window->setData(KWin::WindowClosedGrabRole, QVariant::fromValue(static_cast<void *>(this)));
        QTimer::singleShot(0, this, [this, wanted = QPointer<KWin::Window>(*target)] {
            if (KWin::UserActionsMenu *shown = KWin::workspace()->userActionsMenu()) shown->close();
            if (wanted && !wanted->isDeleted()) open(wanted);
        });
        return;
    }
    // The claimant opens its menu on being told, which KWin would not count
    // as the person asking for it.
    if (m_told.isValid() && m_told.elapsed() < AwaitMs && window->window() && window->isAppletPopup()
        && window->window()->pid() == m_claimantPid) {
        m_told.invalidate();
        m_patience.stop();
        const QPointer<KWin::EffectWindow> popup(window);
        QTimer::singleShot(0, this, [popup] {
            if (popup && !popup->isDeleted()) KWin::effects->activateWindow(popup);
        });
    }
}

void WindowMenu::open(KWin::Window *window)
{
    if (!m_hands || m_hands->by == Hands::By::Keys) {
        tell(window, Opened::Keys, {});
        return;
    }
    const bool pressed = m_hands->by == Hands::By::Touch || m_hands->button == Qt::LeftButton;
    if (pressed && mayDrawItsOwnBar(window)
        && QRectF(QRectF(window->frameGeometry()).topLeft(), QSizeF(OwnBar, OwnBar)).contains(m_hands->at)) {
        tell(window, Opened::Icon, {});
        return;
    }
    if (pressed && onTitleBar(window, m_hands->at)) {
        const auto *button = buttonAt(window, m_hands->at);
        if (button && button->type() == KDecoration3::DecorationButtonType::Menu) {
            tell(window, Opened::Icon, {});
            return;
        }
    }
    tell(window, Opened::Pointer, m_hands->at);
}

void WindowMenu::held(KWin::Window *window, QPointF at)
{
    if (m_claimant.isEmpty() || window->isDeleted() || KWin::workspace()->moveResizeWindow()) return;
    tell(window, Opened::Hold, at);
}

bool WindowMenu::inHand(const KWin::Window *window) const
{
    if (m_effect->tableOpenForInput() || KWin::effects->isScreenLocked()) return true;
    if (m_effect->m_board && m_effect->m_board->spreadOpenOn(window->output())) return true;
    if (!m_effect->m_currentSession) return false;
    const QString key = m_effect->stageKeyFor(window->output());
    for (const auto &display : m_effect->m_currentSession->displays)
        if (display.first == key && display.second->cards->isActive()
            && display.second->cards->presentation() == CardPresentation::Spread) return true;
    return false;
}

void WindowMenu::tell(KWin::Window *window, Opened opened, QPointF at)
{
    if (inHand(window)) return;
    if (!window->effectWindow() || window->isDesktop() || window->isDock()) return;
    const QRectF frame(window->frameGeometry());
    QPointF point = at;
    // How tall a window's own bar is, only its client knows: under the finger.
    if (opened == Opened::Hold) point = {at.x() - LeftOfFinger, window->decoration() ? underBar(window) : at.y() + UnderFinger};
    else if (opened != Opened::Pointer) point = {frame.x(), underBar(window)};
    QJsonObject facts = describe(window);
    facts.insert(QStringLiteral("x"), point.x());
    facts.insert(QStringLiteral("y"), point.y());
    static const char *const names[] = {"pointer", "hold", "icon", "keys"};
    facts.insert(QStringLiteral("opened"), QLatin1String(names[int(opened)]));
    facts.insert(QStringLiteral("sincePress"), m_hands ? double(steadyMs() - m_hands->pressed) : 0.0);
    if (m_hands) facts.insert(QStringLiteral("pressedAt"), double(m_hands->pressed));
    // What it does next is about this window, whoever had the keys.
    if (KWin::workspace()->activeWindow() != window) KWin::workspace()->activateWindow(window);
    m_told.start();
    m_askedFor = window;
    m_askedId = windowIdentity(window->effectWindow());
    m_askedAt = point;
    // The icon again closes a menu, which opens nothing.
    if (opened == Opened::Icon) m_patience.stop();
    else m_patience.start();
    qInfo() << "Kadunce asks for the menu of" << logNameOf(window) << "opened by"
            << names[int(opened)] << "at" << logPlace(point);
    Q_EMIT wanted(QString::fromUtf8(QJsonDocument(facts).toJson(QJsonDocument::Compact)));
}

void WindowMenu::unanswered()
{
    KWin::Window *window = m_askedFor;
    if (m_claimant.isEmpty() || !window || window->isDeleted() || KWin::workspace()->activeWindow() != window || inHand(window)) return;
    qInfo() << "Kadunce shows KWin's own menu:" << m_claimant << "opened none for" << logNameOf(window);
    m_told.invalidate();
    // One that wakes up late keeps its own shut.
    Q_EMIT over(m_askedId);
    m_letThrough = true;
    const QPoint at = m_askedAt.toPoint();
    KWin::workspace()->showWindowMenu(KWin::Rect(at, at), window);
    QTimer::singleShot(0, this, [this] { m_letThrough = false; });
}

void WindowMenu::outdated()
{
    if (m_askedId.isEmpty()) return;
    m_patience.stop();
    m_askedFor = nullptr;
    Q_EMIT over(std::exchange(m_askedId, {}));
}

bool WindowMenu::isCard(KWin::EffectWindow *window) const
{
    if (m_effect->m_board && m_effect->m_board->isLoose(window)) return false;
    return m_effect->sessionHolding(window) || m_effect->onABoard(window->window());
}

QString WindowMenu::keyTo(KWin::EffectWindow *window, KWin::LogicalOutput *output) const
{
    // Where it has a neighbour on that side the keys trade places instead.
    const auto *stage = m_effect->m_desktopStage;
    if (!stage || !window->screen() || stage->boardHolding(window).isEmpty()) return {};
    const QRectF own(window->screen()->geometry());
    const QRectF there(output->geometry());
    if (there.top() >= own.bottom() || there.bottom() <= own.top()) return {};
    if (std::abs(there.left() - own.right()) < 2.0 && !stage->boardNeighbour(window, Board::Side::Right))
        return QStringLiteral("right");
    if (std::abs(there.right() - own.left()) < 2.0 && !stage->boardNeighbour(window, Board::Side::Left))
        return QStringLiteral("left");
    return {};
}

QJsonObject WindowMenu::describe(KWin::Window *window) const
{
    KWin::EffectWindow *shown = window->effectWindow();
    KWin::LogicalOutput *output = window->output();
    QJsonArray displays;
    if (window->isMovable() || window->isMovableAcrossScreens()) {
        for (KWin::LogicalOutput *other : KWin::effects->screens()) {
            if (!other || other == output) continue;
            displays.append(QJsonObject{
                {QStringLiteral("name"), other->name()},
                {QStringLiteral("manufacturer"), other->manufacturer()},
                {QStringLiteral("model"), other->model()},
                {QStringLiteral("internal"), other->isInternal()},
                {QStringLiteral("key"), keyTo(shown, other)},
            });
        }
    }
    QJsonArray workspaces;
    const auto desktops = KWin::effects->desktops();
    if (desktops.size() > 1 && !window->isOnAllDesktops())
        for (KWin::VirtualDesktop *desktop : desktops)
            workspaces.append(QJsonObject{
                {QStringLiteral("id"), desktop->id()},
                {QStringLiteral("name"), desktop->name()},
                {QStringLiteral("current"), window->isOnDesktop(desktop)},
            });
    return {
        {QStringLiteral("windowId"), windowIdentity(shown)},
        {QStringLiteral("application"), applicationIdentity(shown)},
        {QStringLiteral("desktopFile"), window->desktopFileName()},
        {QStringLiteral("resourceClass"), window->resourceClass()},
        {QStringLiteral("pid"), double(window->pid())},
        {QStringLiteral("title"), window->captionNormal()},
        {QStringLiteral("card"), isCard(shown)},
        {QStringLiteral("output"), output ? output->name() : QString()},
        {QStringLiteral("area"), rectangle(QRectF(KWin::workspace()->clientArea(KWin::MaximizeArea, window)))},
        {QStringLiteral("displays"), displays},
        {QStringLiteral("workspaces"), workspaces},
        {QStringLiteral("canMaximize"), window->isMaximizable()},
        {QStringLiteral("maximized"), window->maximizeMode() == KWin::MaximizeFull},
        {QStringLiteral("canMinimize"), window->isMinimizable()},
        // KWin lets a window of one size go full screen: it stays that size, in
        // the display's corner with no title bar.
        {QStringLiteral("canFullScreen"), window->isFullScreen() || (window->isFullScreenable() && window->isResizable())},
        {QStringLiteral("fullScreen"), window->isFullScreen()},
        {QStringLiteral("canClose"), window->isCloseable()},
        {QStringLiteral("canMove"), window->isMovable()},
        {QStringLiteral("canResize"), window->isResizable()},
        {QStringLiteral("keepAbove"), window->keepAbove()},
        {QStringLiteral("keepBelow"), window->keepBelow()},
        {QStringLiteral("canSetNoBorder"), window->userCanSetNoBorder()},
        {QStringLiteral("noBorder"), window->noBorder()},
        {QStringLiteral("excludeFromCapture"), window->excludeFromCapture()},
        {QStringLiteral("hasRules"), window->supportsWindowRules()},
    };
}

bool WindowMenu::perform(const QString &windowId, const QString &action, const QString &argument)
{
    if (!fromClaimant()) return false;
    KWin::EffectWindow *window = windowNamed(windowId);
    if (!window) return false;
    qInfo() << "Kadunce" << Revision << "does" << action << argument << "to" << logNameOf(window) << "from its menu";
    static const QSet<QString> places{QStringLiteral("toDisplay"), QStringLiteral("toWorkspace"), QStringLiteral("maximize"),
                                      QStringLiteral("fullScreen"), QStringLiteral("move"), QStringLiteral("resize")};
    if (places.contains(action)) m_effect->keepWherePut(window);
    if (action == QLatin1String("toDisplay")) return toDisplay(window, argument);
    if (action == QLatin1String("toWorkspace")) return toWorkspace(window, argument);
    const auto operation = operations().constFind(action);
    if (operation == operations().cend()) return false;
    // KWin closes its own box as any window in use goes, so the claimant's menu,
    // which its bus call can overtake, goes first.
    KWin::EffectWindow *menu = KWin::effects->activeWindow();
    const bool waits = *operation == KWin::Options::SetupWindowShortcutOp || *operation == KWin::Options::MoveOp
        || *operation == KWin::Options::ResizeOp;
    if (waits && menu && menu != window && menu->isAppletPopup() && menu->window()->pid() == m_claimantPid) {
        connect(menu->window(), &KWin::Window::closed, this,
                [this, asked = QPointer<KWin::EffectWindow>(window), operation = *operation] {
            QTimer::singleShot(0, this, [asked, operation] {
                if (asked && !asked->isDeleted()) KWin::workspace()->performWindowOperation(asked->window(), operation);
            });
        }, Qt::SingleShotConnection);
        return true;
    }
    // The menu gives the window the keys back as it closes, often before the
    // application has answered: a Board not yet told would put it in its place.
    if (*operation == KWin::Options::MaximizeOp && window->window()->maximizeMode() != KWin::MaximizeFull
        && !m_effect->m_desktopStage->boardHolding(window).isEmpty()) {
        m_effect->m_desktopStage->boardFill(window);
        return true;
    }
    KWin::workspace()->performWindowOperation(window->window(), *operation);
    return true;
}

bool WindowMenu::toDisplay(KWin::EffectWindow *window, const QString &name)
{
    KWin::LogicalOutput *there = nullptr;
    for (KWin::LogicalOutput *output : KWin::effects->screens())
        if (output && output->name() == name) there = output;
    KWin::LogicalOutput *here = window->screen();
    if (!there || !here || there == here) return false;
    if (!m_effect->m_desktopStage->boardHolding(window).isEmpty()) {
        m_effect->m_board->sendAway(window, there);
        return true;
    }
    if (Effect::DesktopSession *session = m_effect->sessionHolding(window)) {
        Effect::SessionScope scope(m_effect, session, session->keyHolding(window).value_or(m_effect->stageKeyOf(window)));
        m_effect->sendAway(window, there->geometry().center().x() > here->geometry().center().x() ? 1 : -1, there);
        if (m_effect->moveCardToDisplay(window, there, true, true)) return true;
    }
    window->window()->sendToOutput(there);
    return true;
}

bool WindowMenu::toWorkspace(KWin::EffectWindow *window, const QString &id)
{
    const auto desktops = KWin::effects->desktops();
    const auto to = std::find_if(desktops.cbegin(), desktops.cend(),
                                 [&id](const KWin::VirtualDesktop *desktop) { return desktop->id() == id; });
    if (to == desktops.cend() || window->isOnDesktop(*to)) return false;
    if (isCard(window) && !m_effect->anySpreadShown()) {
        // As the keys send it, with its Stack.
        KWin::effects->activateWindow(window);
        if (KWin::effects->activeWindow() == window) {
            m_effect->sendCardToWorkspace(0, *to);
            if (window->isOnDesktop(*to)) return true;
        }
    }
    KWin::effects->windowToDesktops(window, {*to});
    return true;
}
}
