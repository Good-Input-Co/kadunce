/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// Keys that float over the apps (docs/INPUT.md). They take no room, so no card
// moves for them; the Keyboard moves its keys instead, and is told here where
// the line being typed on is and when the work under them is scrolled.
#include "EffectInternal.h"
#include "FloatingKeys.h"
#include "KeysLift.h"

#include <input_event.h>
#include <input_event_spy.h>

namespace Kadunce
{

namespace
{
// To the Keyboard alone, not to every program in the session: where the person
// types and when they scroll is nobody else's.
void tellKeyboard(const QString &what, const QVariantList &values = {})
{
    QDBusMessage said = QDBusMessage::createTargetedSignal(QStringLiteral("org.shuffle.Keyboard"),
        QStringLiteral("/Kadunce"), QStringLiteral("co.goodinput.Kadunce"), what);
    said.setArguments(values);
    QDBusConnection::sessionBus().send(said);
}

// A password, a PIN, or anything typed on the lock screen.
bool typingIsPrivate()
{
    if (KWin::effects->isScreenLocked()) return true;
    const auto hidden = [](const auto *input) {
        if (!input || !input->isEnabled()) return false;
        const auto purpose = input->contentPurpose();
        return purpose == KWin::TextInputContentPurpose::Password || purpose == KWin::TextInputContentPurpose::Pin
            || (input->contentHints() & (KWin::TextInputContentHints(KWin::TextInputContentHint::HiddenText) | KWin::TextInputContentHint::SensitiveData));
    };
    return hidden(KWin::waylandServer()->seat()->textInputV2()) || hidden(KWin::waylandServer()->seat()->textInputV3());
}

}

bool keysFloat()
{
    // Floating keys are drawn beside a panel that has no size. Keys waiting
    // below the screen's edge always keep a sliver of one, and a panel not
    // drawn yet says nothing.
    const KWin::InputMethod *method = KWin::kwinApp()->inputMethod();
    const KWin::Window *panel = method && method->isVisible() ? method->panel() : nullptr;
    return panel && panel->readyForPainting() && (panel->frameGeometry().width() < 1.0 || panel->frameGeometry().height() < 1.0);
}

bool pointOnKeys(const QPointF &point)
{
    // Floating keys lie outside their panel's frame, so the panel is asked.
    const KWin::EffectWindow *panel = KWin::effects->inputPanel();
    return panel && !panel->isDeleted()
        && (panel->frameGeometry().contains(point) || (panel->window() && panel->window()->hitTest(point)));
}

bool fieldHoldsText()
{
    const KWin::TextInputV2Interface *second = KWin::waylandServer()->seat()->textInputV2();
    const KWin::TextInputV3Interface *third = KWin::waylandServer()->seat()->textInputV3();
    return (second && second->isEnabled()) || (third && third->isEnabled());
}

struct Effect::FloatingKeys final : KWin::InputEventSpy {
    explicit FloatingKeys(Effect *e) : effect(e)
    {
        KWin::input()->installInputEventSpy(this);
        // Told once the change that moved the line has finished.
        tell.setSingleShot(true);
        tell.setInterval(0);
        QObject::connect(&tell, &QTimer::timeout, &tell, [this] { tellLine(); });
    }
    ~FloatingKeys() override
    {
        if (KWin::input()) KWin::input()->uninstallInputEventSpy(this);
    }

    // It only listens: a finger that lands beside the keys and travels, or a
    // wheel turned there, is the work beneath being moved.
    void touchDown(KWin::TouchDownEvent *event) override
    {
        fingers.remove(event->id); // one cancelled never lifted
        effect->m_keysStand = false;
        if (keysFloat() && !pointOnKeys(event->pos)) fingers.insert(event->id, event->pos);
    }
    void touchMotion(KWin::TouchMotionEvent *event) override
    {
        const auto from = fingers.constFind(event->id);
        constexpr double Travelled = 12.0;
        if (from != fingers.cend() && QLineF(*from, event->pos).length() > Travelled) scrolled();
    }
    void touchUp(KWin::TouchUpEvent *event) override { fingers.remove(event->id); }
    void pointerAxis(KWin::PointerAxisEvent *event) override
    {
        if (keysFloat() && !pointOnKeys(event->position)) scrolled();
    }
    void scrolled()
    {
        // The Keyboard brings its keys back once these stop, so they come
        // well inside the wait it gives them.
        constexpr qint64 AgainMs = 120;
        if (said.isValid() && said.elapsed() < AgainMs) return;
        said.start();
        QMetaObject::invokeMethod(effect, [] {
            if (keysFloat()) tellKeyboard(QStringLiteral("workScrolled"));
        }, Qt::QueuedConnection);
    }

    void tellLine();

    Effect *effect;
    QTimer tell;
    QMetaObject::Connection panelMoves;
    QHash<qint32, QPointF> fingers;
    QElapsedTimer said;
    QString toldOn;
    QRectF told;
    // Room above docked keys for a window that fills the screen.
    KeysLift lift;
};

void Effect::watchFloatingKeys()
{
    if (!KWin::input() || m_floatingKeys) return;
    m_floatingKeys = std::make_shared<FloatingKeys>(this);
    m_floatingKeys->lift.keysTop = [this](KWin::Window *window) {
        const auto top = inputPanelTopForCardStage(window->output());
        return top && keyboardTypesIntoForCardStage(window->effectWindow()) ? top : std::nullopt;
    };
    m_floatingKeys->lift.workArea = [this](KWin::LogicalOutput *output) { return workAreaForCardStage(output); };
    m_floatingKeys->lift.sizesItself = [this](KWin::Window *window) { return sizesItselfForCardStage(window->effectWindow()); };
    const auto followPanel = [this] {
        if (!m_floatingKeys) return;
        disconnect(m_floatingKeys->panelMoves);
        m_floatingKeys->lift.lookSoon();
        KWin::InputMethod *method = KWin::kwinApp()->inputMethod();
        if (KWin::Window *panel = method ? method->panel() : nullptr)
            m_floatingKeys->panelMoves = connect(panel, &KWin::Window::frameGeometryChanged, this, [this] {
                followKeysWorkArea();
                if (!m_floatingKeys) return;
                m_floatingKeys->tell.start();
                m_floatingKeys->lift.lookSoon();
            });
    };
    connect(KWin::effects, &KWin::EffectsHandler::inputPanelChanged, this, followPanel);
    followPanel();
    if (KWin::InputMethod *method = KWin::kwinApp()->inputMethod()) {
        connect(method, &KWin::InputMethod::activeChanged, this, &Effect::standKeysAgain, Qt::QueuedConnection);
        for (const auto signal : {&KWin::InputMethod::cursorRectangleChanged, &KWin::InputMethod::visibleChanged,
                                  &KWin::InputMethod::activeWindowChanged}) {
            connect(method, signal, this, [this] {
                if (m_floatingKeys) m_floatingKeys->tell.start();
            });
        }
        for (const auto signal : {&KWin::InputMethod::visibleChanged, &KWin::InputMethod::activeWindowChanged}) {
            connect(method, signal, this, [this] {
                if (m_floatingKeys) m_floatingKeys->lift.lookSoon();
            });
        }
    }
}

void Effect::standKeysAgain()
{
    // A mouse has no tap that asks for keys. So keys the person brought up and
    // did not put away come back with the next field that takes the text, as a
    // click moves from one window to another. A finger, which can ask, or a
    // real keyboard typed on meanwhile, ends it.
    if (!m_keysStand) return;
    KWin::InputMethod *method = KWin::kwinApp()->inputMethod();
    if (KWin::effects->isScreenLocked()) m_keysStand = false;
    if (!m_keysStand || !method || !method->isActive() || method->isVisible()) return;
    qInfo() << "Kadunce brings back keys the person left up";
    bringKeys(*method);
}

void Effect::FloatingKeys::tellLine()
{
    const KWin::InputMethod *method = KWin::kwinApp()->inputMethod();
    if (!keysFloat() || !effect->m_keysForPerson) {
        told = {};
        return;
    }
    const KWin::RectF cursor = method->cursorRectangle();
    // A client that never says where its cursor is leaves the keys as they are.
    if (cursor.height() <= 0.0) return;
    const KWin::LogicalOutput *output = KWin::effects->screenAt(cursor.center().toPoint());
    if (!output) return;
    const QRectF display(output->geometry());
    QRectF line(cursor.x() - display.x(), std::floor(cursor.y() - display.y()), 0.0, std::ceil(cursor.height()));
    if (typingIsPrivate()) {
        // How far the cursor has come tells how long a password is, and a name
        // on the bus can be taken: the whole line, then.
        line.setX(0.0);
        line.setWidth(display.width());
        // The lock says a password was wrong just under its field.
        constexpr double LockAnswer = 40.0;
        if (KWin::effects->isScreenLocked()) line.setHeight(line.height() + LockAnswer);
    } else {
        // In steps, so typing along a line is told a few times and not at
        // every letter.
        constexpr double Step = 64.0;
        line.moveLeft(std::floor(line.x() / Step) * Step);
        line.setWidth(Step);
    }
    if (line == told && output->name() == toldOn) return;
    told = line;
    toldOn = output->name();
    tellKeyboard(QStringLiteral("typingLineMoved"), {output->name(), line.x(), line.y(), line.width(), line.height()});
}

} // namespace Kadunce
