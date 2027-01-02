/* SPDX-License-Identifier: GPL-2.0-or-later */

// The per-display Board switch, its keys, and how Board windows are drawn.
#include "BoardStage.h"
#include "FloatingKeys.h"

#include "BoardCarry.h"
#include "BoardInput.h"
#include "CardTuning.h"

#include "EffectInternal.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <core/output.h>
#include <effect/effecthandler.h>
#include <opengl/glshader.h>
#include <opengl/glshadermanager.h>
#include <opengl/gltexture.h>
#include <virtualdesktops.h>
#include <window.h>

#include <QLoggingCategory>

Q_LOGGING_CATEGORY(KadunceBoardRepaints, "kadunce.board.repaints", QtWarningMsg)

#include <QDBusConnection>
#include <QEasingCurve>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>

#include <algorithm>

namespace Kadunce
{
namespace
{
const QString BoardGroup = QStringLiteral("Board");
const QString BoardDisplaysGroup = QStringLiteral("BoardDisplays");

const char *tierName(Board::Tier tier)
{
    switch (tier) {
    case Board::Tier::Live: return "live";
    case Board::Tier::Picture: return "picture";
    case Board::Tier::Icon: return "icon";
    case Board::Tier::Parked: return "parked";
    }
    return "?";
}

QRectF outputRect(const KWin::LogicalOutput *output)
{
    const auto g = output->geometry();
    return QRectF(g.x(), g.y(), g.width(), g.height());
}

bool onAnyDisplay(const QRectF &frame)
{
    const auto screens = KWin::effects->screens();
    return std::any_of(screens.cbegin(), screens.cend(), [&](const KWin::LogicalOutput *output) {
        return output && outputRect(output).intersects(frame);
    });
}

// How long the keys on screen stand still before the Board answers them.
constexpr int KeysRestMs = 90;

// How long an application has to draw the size its place has.
constexpr int AskAgainMs = 400;
// How long a card whose place grew stays where it was for its client to draw.
constexpr qint64 StaysWithinMs = 400;

// A window drawn where it stands, give or take the pixel a fractional scale
// rounds its frame by. Drawing it transformed for that would cost a full
// repaint, wallpaper and all, on every frame it draws, and show nothing.
bool standsAt(const QRectF &frame, const QRectF &box)
{
    constexpr double Pixel = 1.5;
    return std::abs(frame.left() - box.left()) <= Pixel && std::abs(frame.top() - box.top()) <= Pixel
        && std::abs(frame.right() - box.right()) <= Pixel && std::abs(frame.bottom() - box.bottom()) <= Pixel;
}
}

BoardStage::BoardStage(Effect *effect)
    : m_effect(effect)
{
    m_watcher = KConfigWatcher::create(KSharedConfig::openConfig(QStringLiteral("kaduncerc")));
    connect(m_watcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group) {
        if (group.name() == BoardGroup || group.name() == BoardDisplaysGroup) reload();
    });
    connect(KWin::effects, &KWin::EffectsHandler::screenAdded, this, [this] { reload(); });
    connect(KWin::effects, &KWin::EffectsHandler::screenRemoved, this, [this] {
        reload();
        // KWin may still list the display as it announces its removal.
        QTimer::singleShot(0, this, &BoardStage::reload);
    });
    m_again.setSingleShot(true);
    m_again.setInterval(AskAgainMs);
    connect(&m_again, &QTimer::timeout, this, &BoardStage::askAgain);
    m_makesWay = std::make_unique<MakesWay>();
    m_makesWay->rest.setSingleShot(true);
    connect(&m_makesWay->rest, &QTimer::timeout, this, [this] {
        MakesWay &way = *m_makesWay;
        way.made = true;
        if (!way.row) makeRooms(way.output, way.aim);
        else if (m_carry && m_carry->up && way.output == m_carry->output) {
            // As the row is now, and then over the place that opened in it.
            carryAim();
            carryAim();
        } else if (m_effect->m_desktopStage) {
            (void)m_effect->m_desktopStage->boardPartFor(way.output, way.aim, way.at);
            if (m_carry && m_carry->up) carryAim();
        }
        repaint(Repaint::Tick);
    });
    m_frames.setInterval(16);
    connect(&m_frames, &QTimer::timeout, this, &BoardStage::tick);
    if (!QDBusConnection::sessionBus().registerObject(QStringLiteral("/Kadunce/Board"), this,
            QDBusConnection::ExportScriptableSlots | QDBusConnection::ExportScriptableSignals)) {
        qWarning() << "Kadunce" << Revision << "could not publish the Board interface";
    }
    m_input = std::make_unique<BoardInput>();
    m_input->onBoard = [this](QPointF at) {
        if (m_onNow.isEmpty()) return false;
        KWin::LogicalOutput *output = KWin::effects->screenAt(at.toPoint());
        return output && isOn(output);
    };
    m_input->page = [this](QPointF at, int direction) {
        // One screenful per slide: turns while the view still slides wait.
        if (m_frames.isActive() || !m_effect->m_desktopStage) return true;
        return m_effect->m_desktopStage->boardPage(at, direction);
    };
    m_input->notch = [this](QPointF at, int direction) { wheelTurns(at, direction); };
    // As Meta+Ctrl's arrows go, KWin's own, round the ends only where it does.
    m_input->workspace = [](int direction) {
        auto *workspaces = KWin::VirtualDesktopManager::self();
        workspaces->moveTo(direction > 0 ? KWin::VirtualDesktopManager::Direction::Right : KWin::VirtualDesktopManager::Direction::Left,
                           workspaces->isNavigationWrappingAround());
    };
    m_input->sliding = [this] { return m_frames.isActive(); };
    m_input->gutterSide = [this](QPointF at) {
        const int side = m_effect->m_desktopStage ? m_effect->m_desktopStage->boardGutterSide(at) : 0;
        return side != 0 && boardUnder(at) ? side : 0;
    };
    m_input->closesRoom = [this](QPointF at) { return pressInHeldRoom(at); };
    m_input->edge = [this](QPointF at) { return m_effect->m_desktopStage && m_effect->m_desktopStage->boardLineAt(at, true) != 0 && boardUnder(at); };
    m_input->follows = [this] { return everywhere(); };
    m_input->follow = [this](QPointF from, double by) { turnFollows(from, by); };
    m_input->letTurn = [this](int side, double by, double speed) { turnEnds(side, by, speed); };
    wireSpreadInput();
    watchKeys();
    m_input->carryMove = [this](QPointF at) { carryMove(at); };
    m_input->carryEnd = [this](bool commit) { carryEnd(commit); };
    m_input->carryTravel = [this](QPointF by) { if (m_carry) m_carry->travel += by; };
    m_input->carryWheel = [this](double turned) { return ladderTurns(turned) || rungsTurn(turned) || carrySizes(turned); };
    m_input->dropLine = [this] {
        if (m_input->spread.dropBar() || m_input->spread.dropThrow()) return true;
        if (m_effect->cancelCarriedIcon() || escapeAsked()) return true;
        if (!m_effect->m_desktopStage->boardLineHeld() || !m_effect->m_inputRouter) return false;
        m_effect->m_inputRouter->cancelWorkspaceInteraction();
        return true;
    };
    // A window brought into use (a click in a list, Alt+Tab, Search) is
    // brought on screen when its place is off it.
    connect(KWin::effects, &KWin::EffectsHandler::windowActivated, this, [this](KWin::EffectWindow *window) {
        if (!window) return;
        const bool back = handedBack(window);
        if (!m_onNow.isEmpty() && m_effect->m_desktopStage) m_effect->m_desktopStage->boardReveal(window, back);
    });
    // A layout made, parted or ended changes a row of cards too.
    connect(m_effect, &Effect::workspaceContextChanged, this, [this] { noteRails(); });
    // Known before any window is admitted, and read again once the effect
    // has named its primary display.
    reload();
    QTimer::singleShot(0, this, [this] { reload(); });
}

void BoardStage::watchKeys()
{
    m_keysRest.setSingleShot(true);
    m_keysRest.setInterval(KeysRestMs);
    connect(&m_keysRest, &QTimer::timeout, this, [this] {
        // Keys lifted off the edge: laid out once, with the dock back.
        if (keysFloat() && m_effect->m_keysWorkAreaRelease.isActive()) {
            m_keysRest.start();
            return;
        }
        for (const QString &name : std::as_const(m_onNow))
            if (m_effect->m_desktopStage) m_effect->m_desktopStage->boardSettle(name);
    });
    const auto moved = [this] {
        if (everywhere() && !m_onNow.isEmpty()) m_keysRest.start();
    };
    const auto panel = [this, moved] {
        disconnect(m_keysFrame);
        KWin::InputMethod *method = KWin::kwinApp()->inputMethod();
        if (KWin::Window *keys = method ? method->panel() : nullptr)
            m_keysFrame = connect(keys, &KWin::Window::frameGeometryChanged, this, moved);
        moved();
    };
    connect(KWin::effects, &KWin::EffectsHandler::inputPanelChanged, this, panel);
    if (KWin::InputMethod *method = KWin::kwinApp()->inputMethod()) {
        connect(method, &KWin::InputMethod::visibleChanged, this, moved);
        connect(method, &KWin::InputMethod::activeWindowChanged, this, moved);
    }
    panel();
}

std::optional<double> BoardStage::keysTopFor(KWin::LogicalOutput *output, const KWin::EffectWindow *window) const
{
    const auto top = everywhere() ? m_effect->inputPanelTopForCardStage(output) : std::nullopt;
    return top && m_effect->keyboardTypesIntoForCardStage(window) ? top : std::nullopt;
}

bool BoardStage::boardUnder(QPointF at) const
{
    // What lies over the Board there, a panel, a menu or a dialog, takes its
    // own press.
    if (m_effect->isPanelPoint(at)) return false;
    const KWin::Window *top = KWin::input()->findToplevel(at);
    const KWin::EffectWindow *window = top ? top->effectWindow() : nullptr;
    return !window || window->isDesktop() || (m_drawn.contains(window) && !m_drawn.value(window).fills);
}

std::optional<BoardStage::Press> BoardStage::pressAt(QPointF at) const
{
    if (m_onNow.isEmpty() || !m_effect->m_desktopStage || !isOn(KWin::effects->screenAt(at.toPoint()))) return std::nullopt;
    Press press;
    if (m_carry || !boardUnder(at)) return press;
    // The outer gutter comes first, as it does for the press: the line of a
    // column partly shown stands within reach of it.
    // The edge of one alone in its view comes before either.
    press.line = m_effect->m_desktopStage->boardLineAt(at, true);
    if (press.line != 0) return press;
    const int side = m_effect->m_desktopStage->boardGutterSide(at);
    if (side == 0) press.line = m_effect->m_desktopStage->boardLineAt(at);
    if (side != 0 && m_effect->m_desktopStage->boardCanPage(at, side)) press.side = side;
    return press;
}

BoardStage::~BoardStage()
{
    QDBusConnection::sessionBus().unregisterObject(QStringLiteral("/Kadunce/Board"));
}

QString BoardStage::refusal(const KWin::LogicalOutput *output) const
{
    if (!output) return QStringLiteral("no such display");
    if (m_anyDisplay && !m_effect->m_cardOutputName.isEmpty()) return QString();
    if (output->name().startsWith(QStringLiteral("eDP"))) return QStringLiteral("refused: built-in panel");
    if (output->name() == m_effect->m_cardOutputName) return QStringLiteral("refused: primary card display");
    if (m_effect->m_cardOutputName.isEmpty()) return QStringLiteral("refused: no primary display yet");
    return QString();
}

bool BoardStage::everywhere() const
{
    return m_anyDisplay && switchedOn() && DesktopStageController::boardWholeViews();
}

Board::Books::Opens BoardStage::opensOn(const KWin::LogicalOutput *output) const
{
    if (!output || !everywhere()) return Board::Books::Opens::AsFits;
    const auto size = output->geometry().size();
    const bool beside = m_effect->sizingFor(output) == DisplaySizing::Connected
        || (m_effect->chosenSizingFor(output).isEmpty() && size.height() > size.width());
    return beside ? Board::Books::Opens::Beside : Board::Books::Opens::Alone;
}

bool BoardStage::isOn(const KWin::LogicalOutput *output) const
{
    return output && m_onNow.contains(output->name()) && refusal(output).isEmpty();
}

// The group's other keys say how a Board works, not where one is.
static bool namesDisplay(const QString &key)
{
    return key != QLatin1String("WholeViews") && key != QLatin1String("AnyDisplay") && key != QLatin1String("Always");
}

bool BoardStage::always(const KSharedConfig &config)
{
    return config.group(BoardGroup).readEntry("Always", true);
}

bool BoardStage::anySwitchedOn(const KSharedConfig &config)
{
    const KConfigGroup group = config.group(BoardGroup);
    const QStringList names = group.keyList();
    return always(config) || std::any_of(names.cbegin(), names.cend(), [&](const QString &name) { return namesDisplay(name) && group.readEntry(name, false); });
}

void BoardStage::reload()
{
    const KSharedConfigPtr config = KSharedConfig::openConfig(QStringLiteral("kaduncerc"));
    config->reparseConfiguration();
    const KConfigGroup group = config->group(BoardGroup);
    const KConfigGroup displays = config->group(BoardDisplaysGroup);
    const bool wasOn = switchedOn();
    m_switchedOn.clear();
    m_always = always(*config);
    m_anyDisplay = m_always || group.readEntry("AnyDisplay", true);
    for (const QString &name : group.keyList())
        if (namesDisplay(name) && group.readEntry(name, false)) m_switchedOn.insert(name, displays.readEntry(name, QString()));
    QSet<QString> now;
    for (const KWin::LogicalOutput *output : KWin::effects->screens()) {
        if (!output) continue;
        bool on = m_always ? m_effect->isCardDisplay(output) : m_switchedOn.contains(output->name());
        if (!m_always && !on && !output->uuid().isEmpty())
            for (const QString &identity : std::as_const(m_switchedOn)) on = on || identity == output->uuid();
        if (on && !refusal(output).isEmpty()) {
            qInfo() << "Kadunce" << Revision << "Board stays off on" << output->name() << ":" << refusal(output);
            on = false;
        }
        if (on) now.insert(output->name());
    }
    const QSet<QString> was = m_onNow;
    // A window in the hand of a Board about to go is let go of first.
    if (m_carry && !now.contains(m_carry->output)) carryEnd(false);
    m_onNow = now;
    for (const QString &name : now - was) {
        qInfo() << "Kadunce" << Revision << "Board on for" << name;
        if (m_effect->m_currentSession) m_effect->forEachSession([&] { m_effect->m_desktopStage->boardSwitched(name, true); });
    }
    for (const QString &name : was - now) {
        qInfo() << "Kadunce" << Revision << "Board off for" << name;
        if (m_effect->m_currentSession) m_effect->forEachSession([&] { m_effect->m_desktopStage->boardSwitched(name, false); });
    }
    if (wasOn != switchedOn() && m_effect->m_currentSession)
        m_effect->forEachSession([&] { if (m_effect->m_cardStage) m_effect->m_cardStage->settleSpreadPair(); });
    if (!(now - was).isEmpty()) gatherSoon();
    if (!(was - now).isEmpty()) giveBackToCards();
    noteRails();
}

bool BoardStage::board(const QString &output) const
{
    return m_onNow.contains(output);
}

QString BoardStage::setBoard(const QString &outputName, bool on)
{
    KWin::LogicalOutput *output = KWin::effects->findScreen(outputName);
    if (output && output->name() != outputName) output = nullptr;
    const KSharedConfigPtr config = KSharedConfig::openConfig(QStringLiteral("kaduncerc"));
    config->reparseConfiguration();
    if (always(*config)) {
        const bool here = output && isOn(output);
        return on == here ? (on ? QStringLiteral("on") : QStringLiteral("off")) : QStringLiteral("refused: every display of cards has a Board");
    }
    if (on) {
        m_anyDisplay = config->group(BoardGroup).readEntry("AnyDisplay", m_anyDisplay);
        if (const QString refused = refusal(output); !refused.isEmpty()) return refused;
    }
    KConfigGroup group = config->group(BoardGroup);
    KConfigGroup displays = config->group(BoardDisplaysGroup);
    if (on) {
        group.writeEntry(outputName, true);
        if (output && !output->uuid().isEmpty()) displays.writeEntry(outputName, output->uuid());
    } else {
        // Known by its identity too: it may have been switched on while it
        // stood at another connector, under another name.
        const QString identity = output ? output->uuid() : QString();
        for (const QString &name : group.keyList()) {
            if (name != outputName && (identity.isEmpty() || displays.readEntry(name, QString()) != identity)) continue;
            group.deleteEntry(name);
            displays.deleteEntry(name);
        }
    }
    config->sync();
    reload();
    return on ? QStringLiteral("on") : QStringLiteral("off");
}

bool BoardStage::answerKey(int key, Qt::KeyboardModifiers modifiers, bool repeat)
{
    if (answerSpreadKey(key, modifiers, repeat)) return true;
    // Meta+Shift+Left and Right: the window in use trades places with its
    // neighbour on that side. Up gives it the whole screen, as its title bar
    // let go at the top edge does, and Down its place back. One with a
    // monitor's view to itself goes through the places there instead.
    const Qt::KeyboardModifiers swapKeys = Qt::MetaModifier | Qt::ShiftModifier;
    if ((modifiers & (swapKeys | Qt::ControlModifier | Qt::AltModifier)) == swapKeys && !m_onNow.isEmpty()
        && (key == Qt::Key_Left || key == Qt::Key_Right) && m_effect->m_desktopStage) {
        // In Spread, the card it stands on.
        KWin::EffectWindow *window = m_effect->windowForStackKeys();
        if (repeat) return m_effect->m_desktopStage->boardHoldsActive(window);
        placedByHand(window);
        if (m_effect->m_desktopStage->boardStepAlone(window, key == Qt::Key_Right ? Board::Side::Right : Board::Side::Left)) return true;
        return m_effect->m_desktopStage->boardSwapActive(window, key == Qt::Key_Right ? Board::Side::Right : Board::Side::Left);
    }
    if ((modifiers & (swapKeys | Qt::ControlModifier | Qt::AltModifier)) == swapKeys && !m_onNow.isEmpty()
        && (key == Qt::Key_Up || key == Qt::Key_Down) && m_effect->m_desktopStage) {
        const QPointer<KWin::EffectWindow> window = m_effect->windowForStackKeys();
        const QString held = window ? m_effect->m_desktopStage->boardHolding(window) : QString();
        if (held.isEmpty()) return false;
        if (repeat || m_effect->m_desktopStage->boardSpread(held)) return true;
        placedByHand(window);
        QTimer::singleShot(0, this, [this, window, up = key == Qt::Key_Up] {
            auto *stage = m_effect->m_desktopStage;
            const QString now = stage && window ? stage->boardHolding(window) : QString();
            if (now.isEmpty() || (up ? stage->boardTakeView(window) : stage->boardGiveViewBack(window))
                || stage->boardStepAlone(window, up ? Board::Side::Above : Board::Side::Below)) return;
            DesktopStageController::BoardAim whole;
            whole.kind = DesktopStageController::BoardAim::Kind::Whole;
            if (!up) stage->boardUnfill(now, window);
            else if (!stage->boardFills(window)) (void)stage->boardDrop(now, window, whole);
        });
        return true;
    }
    // Meta+Shift+B: side by side with the card beside it, or apart from the
    // one it shares its view with. In Spread, the card it stands on.
    if ((modifiers & (swapKeys | Qt::ControlModifier | Qt::AltModifier)) == swapKeys && !m_onNow.isEmpty()
        && key == Qt::Key_B && m_effect->m_desktopStage) {
        const QPointer<KWin::EffectWindow> window = m_effect->windowForStackKeys();
        if (!window || m_effect->m_desktopStage->boardHolding(window).isEmpty()) return false;
        placedByHand(window);
        if (!repeat)
            QTimer::singleShot(0, this, [this, window] {
                if (window && m_effect->m_desktopStage) (void)m_effect->m_desktopStage->boardPairOrPart(window);
            });
        return true;
    }
    return false;
}

void BoardStage::saysUnpaired(bool room)
{
    // The key did nothing, so the line says why, once.
    m_effect->sayOnContextLine(QStringLiteral("hint"), gestureRefusalText(room ? GestureRefusal::NoRoom : GestureRefusal::NoPartner));
}

bool BoardStage::step(const QString &which)
{
    static const QHash<QString, BoardStep> steps{{QStringLiteral("in"), BoardStep::In},
        {QStringLiteral("out"), BoardStep::Out}, {QStringLiteral("back"), BoardStep::Back},
        {QStringLiteral("alone"), BoardStep::Alone}};
    if (!steps.contains(which) || !m_effect->m_desktopStage) return false;
    return m_effect->m_desktopStage->boardStep(steps.value(which), KWin::effects->cursorPos());
}

QRectF BoardStage::drawnNow(const Drawn &drawn) const
{
    const QRectF placed = placedNow(drawn);
    return m_rises.isEmpty() ? placed : placed.translated(0.0, risenBy(drawn.window));
}

QRectF BoardStage::placedNow(const Drawn &drawn) const
{
    if (!travelling(drawn)) return drawn.waits && !drawn.covered && drawn.clock.isValid() ? Board::beforeItGrows(drawn.from, drawn.to, 1.0, false, drawn.own) : drawn.to;
    // A far slide starts gently too, so the columns it passes are seen to pass.
    const double t = QEasingCurve(drawn.travel > travelDuration() ? QEasingCurve::InOutCubic : QEasingCurve::OutCubic)
                         .valueForProgress(std::clamp(double(drawn.clock.elapsed()) / drawn.travel, 0.0, 1.0));
    if (drawn.waits) return Board::beforeItGrows(drawn.from, drawn.to, t, drawn.stays, drawn.own);
    return QRectF(drawn.from.topLeft() + (drawn.to.topLeft() - drawn.from.topLeft()) * t,
                  drawn.from.size() + (drawn.to.size() - drawn.from.size()) * t);
}

bool BoardStage::travelling(const Drawn &drawn) const
{
    return drawn.clock.isValid() && ((drawn.waits && drawn.stays) || drawn.clock.elapsed() < drawn.travel) && drawn.from != drawn.to;
}

bool BoardStage::inPlace(const Drawn &drawn, const QRectF &frame) const
{
    // Its frame is already where it goes while its picture still slides there.
    if (travelling(drawn)) return false;
    if (standsAt(frame, drawn.to)) return true;
    // One that keeps a smaller size of its own is drawn as it is, sharp and
    // where it takes its clicks, not stretched over its place.
    // KWin may leave it anywhere in that place, as one sized in steps.
    return !drawn.spread && !drawn.resizing && !frame.isEmpty()
        && drawn.to.adjusted(-1.5, -1.5, 1.5, 1.5).contains(frame);
}

int BoardStage::travelFor(double distance, double screen)
{
    // A screenful takes the usual time; each one more, a little longer, so a
    // jump across the Board reads as the Board moving and not as a cut.
    constexpr double Longest = 520.0;
    const double beyond = screen > 0.0 ? std::max(0.0, distance / screen - 1.0) : 0.0;
    return qRound(std::min(Longest, travelDuration() * (1.0 + 0.5 * beyond)));
}

void BoardStage::show(const QString &output, const QList<BoardDrawn> &drawn, bool settleAfter)
{
    // Every window of one move takes the same time, so they go as one sheet.
    double furthest = 0.0;
    for (const BoardDrawn &next : drawn) {
        const auto found = m_drawn.constFind(next.window.data());
        if (found != m_drawn.cend()) furthest = std::max(furthest, std::abs(next.screen.x() - placedNow(*found).x()));
    }
    const KWin::LogicalOutput *screen = KWin::effects->findScreen(output);
    const int travel = travelFor(furthest, screen ? outputRect(screen).width() : 0.0);
    const bool lands = std::any_of(drawn.cbegin(), drawn.cend(), [this](const BoardDrawn &next) {
        const auto found = m_drawn.constFind(next.window.data());
        return m_landed && next.window == m_landed && !next.behind && found != m_drawn.cend() && !standsAt(placedNow(*found), next.screen);
    });
    bool seenOthers = false;
    for (const BoardDrawn &next : drawn) {
        KWin::EffectWindow *window = next.window.data();
        if (!window || window->isDeleted()) continue;
        auto found = m_drawn.find(window);
        QRectF from;
        if (found != m_drawn.end()) {
            from = placedNow(*found);
        } else {
            from = QRectF(window->frameGeometry());
            if (!onAnyDisplay(from)) from = next.screen;
        }
        Drawn entry = found != m_drawn.end() ? *found : Drawn{};
        entry.asleep.reset();
        entry.window = window;
        entry.output = output;
        const bool stood = found != m_drawn.end() && !found->spread && (found->ownScale || found->cropped
            || (found->tier == Board::Tier::Live && !travelling(*found) && inPlace(*found, QRectF(window->frameGeometry()))));
        entry.ownScale = false;
        entry.covered = lands && next.behind && !next.spread && found != m_drawn.end() && !found->behind && !found->spread;
        // One cut as its view goes by leaves so too.
        const bool cuts = next.tier == Board::Tier::Live || (next.tier == Board::Tier::Parked && found != m_drawn.end() && found->cropped);
        entry.cropped = stood && cuts && !next.spread && !next.fills
            && (found->cropped || (next.screen.size() - from.size()).width() != 0.0 || (next.screen.size() - from.size()).height() != 0.0);
        seenOthers = seenOthers || found == m_drawn.end() || (found->tier == Board::Tier::Parked) != (next.tier == Board::Tier::Parked);
        entry.tier = next.tier;
        entry.from = from;
        entry.to = next.screen;
        setBar(entry, next.bar);
        entry.spread = next.spread;
        entry.fills = next.fills;
        entry.shortForKeys = next.shortForKeys;
        entry.behind = next.behind;
        entry.peeks = next.peeks;
        entry.front = next.front;
        if (next.frame != entry.frame) {
            const QSizeF now = QRectF(window->frameGeometry()).size();
            if (next.frame.size() != entry.frame.size() && next.frame.size() != now) {
                entry.before = now;
                QElapsedTimer since;
                since.start();
                entry.resizing = since;
            }
            if (next.frame.size() != entry.frame.size()) entry.again = 0;
            entry.frame = next.frame;
            if (next.tier == Board::Tier::Live && !next.spread) m_again.start();
        }
        entry.own = QRectF(window->frameGeometry()).size();
        const bool larger = Board::grows(from.size(), next.screen.size());
        const bool drawsLater = larger && Board::grows(entry.own, next.frame.size()) && next.tier == Board::Tier::Live && !next.behind && !next.spread;
        const bool still = entry.cropped && entry.resizing;
        // One let go by the hand goes to its place at once, no larger than its
        // window. The one it is set down in front of slides under it as it is:
        // grown, it would stand out beside that one and then be gone.
        const bool letGo = m_landed && next.window == m_landed && found != m_drawn.end();
        entry.stays = drawsLater && still && !letGo && entry.resizing->elapsed() < StaysWithinMs;
        entry.waits = (drawsLater && (still || letGo || entry.waits)) || (larger && entry.covered);
        entry.cropped = entry.cropped || (larger && entry.covered);
        if (next.tier != Board::Tier::Parked) entry.asked = {};
        entry.travel = travel;
        entry.clock.start();
        m_drawn.insert(window, entry);
        watch(window);
    }
    // The panels name what a display shows, which paging changes.
    if (seenOthers && !std::exchange(m_viewTold, true))
        QTimer::singleShot(0, this, [this] {
            m_viewTold = false;
            Q_EMIT m_effect->workspaceContextChanged();
        });
    if (settleAfter) {
        QTimer *&timer = m_settles[output];
        if (!timer) {
            timer = new QTimer(this);
            timer->setSingleShot(true);
            connect(timer, &QTimer::timeout, this, [this, output] {
                if (m_effect->m_desktopStage) m_effect->m_desktopStage->boardSettle(output);
            });
        }
        timer->start(travel + 16);
    }
    m_frames.start();
    noteSpread();
    noteRails();
    repaint(Repaint::Show);
}

void BoardStage::place(const QList<BoardDrawn> &drawn, bool travel)
{
    homeStands(travel);
    for (const BoardDrawn &next : drawn) {
        auto found = m_drawn.find(next.window.data());
        if (found == m_drawn.end()) continue;
        // Moved on while still on its way, it goes on from as far along.
        const bool slides = next.spread && found->spread && next.screen.size() == found->to.size();
        const bool goesOn = !travel && ((m_carry && m_carry->up) || slides) && travelling(*found);
        if (goesOn) found->from = QRectF(found->from.topLeft() + next.screen.topLeft() - found->to.topLeft(), found->from.size());
        else found->from = travel ? placedNow(*found) : next.screen;
        found->to = next.screen;
        found->waits = false;
        setBar(*found, next.bar);
        found->spread = next.spread;
        found->behind = next.behind;
        found->peeks = next.peeks;
        found->front = next.front;
        if (travel) {
            found->covered = found->ownScale = false;
            found->travel = travelDuration();
            found->clock.start();
        }
    }
    if (travel) m_frames.start();
    noteSpread();
    noteRails();
    repaint(Repaint::Show);
}

void BoardStage::watch(KWin::EffectWindow *window)
{
    if (m_watched.contains(window)) return;
    m_watched.insert(window);
    const QPointer<KWin::EffectWindow> guarded(window);
    connect(window, &KWin::EffectWindow::windowFrameGeometryChanged, this, [this, guarded] {
        if (guarded) frameChanged(guarded.data());
    });
    // Resized by its own edge, it goes back to its place's size, unless it
    // sizes itself; the line between two windows is what changes a place.
    connect(window, &KWin::EffectWindow::windowFinishUserMovedResized, this, [this, guarded] {
        const auto found = guarded ? m_drawn.constFind(guarded.data()) : m_drawn.cend();
        if (found == m_drawn.cend()) return;
        if (std::abs(guarded->frameGeometry().width() - found->frame.width()) > 1.5 || std::abs(guarded->frameGeometry().height() - found->frame.height()) > 1.5)
            noteOwnFrame(guarded, true);
        QTimer::singleShot(0, this, [this, output = found->output] {
            if (m_effect->m_desktopStage) m_effect->m_desktopStage->boardSettle(output);
        });
    });
    connect(window, &QObject::destroyed, this, [this, window] {
        m_watched.remove(window);
        m_ownSizes.remove(window);
        if (m_landed == window) m_landed = nullptr;
        m_drawn.remove(window);
        m_icons.remove(window);
        m_names.remove(window);
    });
}

bool BoardStage::staysPut(const KWin::EffectWindow *window) const
{
    const auto found = m_drawn.constFind(window);
    return found != m_drawn.cend() && found->waits && found->stays
        && Board::beforeItGrows(found->from, found->to, 1.0, true).topLeft() == found->from.topLeft();
}

void BoardStage::goOn(Drawn &drawn, bool grows)
{
    drawn.from = placedNow(drawn);
    drawn.stays = false;
    if (grows) {
        drawn.waits = false;
        drawn.cropped = drawn.cropped || drawn.tier == Board::Tier::Live;
    }
    if (!drawn.clock.isValid()) return;
    drawn.travel = travelDuration();
    drawn.clock.start();
    if (!m_frames.isActive()) m_frames.start();
}

void BoardStage::frameChanged(KWin::EffectWindow *window)
{
    auto found = m_drawn.find(window);
    if (found == m_drawn.end() || !window->window()) return;
    const QRectF frame(window->frameGeometry());
    if (found->sent && found->sentTo && found->output == found->sentTo->name()) found->sent.reset();
    // KWin's key or menu took it to another display and it is there, before
    // the display it left has let go of it.
    if (auto *there = window->screen(); there && !found->sent && !found->stayed && there->name() != found->output && window->window()->moveResizeOutput() == there
        && !displaysJustChanged() && !carries(window) && !window->isUserMove() && !window->isUserResize() && QRectF(there->geometry()).contains(frame.center())) noteSent(window, there);
    if (found->tier == Board::Tier::Parked && onAnyDisplay(frame) && !onAnyDisplay(found->frame) && !leaving(window)
        && !(m_effect->m_desktopStage && m_effect->m_desktopStage->handsOver(window))) {
        // Something other than the Board moved a parked window onto a
        // display, as KWin does with one that has drawn a new size: it goes
        // back where it was parked, moved only.
        qInfo() << "Kadunce" << Revision << "Board parked" << logNameOf(window) << "was moved to" << frame
                << "; parked again at" << found->frame.topLeft();
        window->window()->move(found->frame.topLeft());
        return;
    }
    noteOwnFrame(window);
    if (found->resizing && frame.size() == found->frame.size()) {
        qInfo().nospace() << "Kadunce " << Revision << " Board " << logNameOf(window) << " drew its new size "
                          << frame.size() << " " << found->resizing->elapsed() << " ms after it was asked";
        found->resizing.reset();
    } else if (found->resizing && frame.size() != found->before) {
        // It answered with a size of its own, as a terminal keeps whole rows.
        qInfo() << "Kadunce" << Revision << "Board" << logNameOf(window) << "answers with" << frame.size() << "of the"
                << found->frame.size() << "it was asked";
        found->resizing.reset();
        m_again.start();
    }
    // However late, it grows from where it is.
    if (found->waits && !found->covered && Board::grows(found->own, frame.size())) goOn(*found, true);
    if (m_effect->m_desktopStage) m_effect->m_desktopStage->boardNeedGrew(window);
    // Only where it was drawn and where it stands now needs drawing again.
    repaint(Repaint::FrameChanged, frame.united(drawnNow(*found)));
}

void BoardStage::askAgain()
{
    constexpr int Times = 3;
    bool more = false;
    QList<QPointer<KWin::EffectWindow>> asked;
    for (Drawn &drawn : m_drawn) {
        KWin::EffectWindow *window = drawn.window.data();
        if (!window || window->isDeleted() || !window->window() || drawn.tier != Board::Tier::Live || drawn.spread || drawn.fills
            || window->window()->requestedMaximizeMode() == KWin::MaximizeFull || window->window()->isRequestedFullScreen()
            || drawn.behind || window->isUserMove() || window->isUserResize() || carries(window) || leaving(window)) continue;
        const QSizeF size = QRectF(window->frameGeometry()).size();
        if (std::abs(size.width() - drawn.frame.width()) < 1.5 && std::abs(size.height() - drawn.frame.height()) < 1.5) continue;
        // Its own new size, which its place is about to be given.
        if (const auto own = ownSize(window); own && *own == size) continue;
        if (drawn.again >= Times) {
            // Drawn as it stands from now on, where it takes its clicks.
            if (drawn.resizing) repaint(Repaint::FrameChanged, drawn.to);
            drawn.resizing.reset();
            continue;
        }
        ++drawn.again;
        more = true;
        qInfo() << "Kadunce" << Revision << "Board asks" << logNameOf(window) << "again for" << drawn.frame.size() << "; it stands at"
                << size << "try" << drawn.again;
        asked.append(window);
    }
    // Asked once the list is read: an answer can change it.
    for (const auto &window : std::as_const(asked)) {
        const auto found = window ? m_drawn.constFind(window.data()) : m_drawn.cend();
        if (found == m_drawn.cend() || !window->window()) continue;
        const QRectF frame = found->frame;
        window->window()->moveResize(KWin::RectF(frame));
        if (window && window->window()) window->window()->move(frame.topLeft());
    }
    if (more) m_again.start();
}

void BoardStage::tick()
{
    tendHeldRoom();
    m_rooms.removeIf([](const Room &room) { return !room.card || (!room.wanted && room.given() <= 0.0); });
    const bool leaves = leavingStirs();
    const bool notes = notesStir();
    const bool stirs = spreadStirs() || barsStir() || leaves || notes;
    notePointed();
    const bool leans = carryTuck();
    // The row under the hand: on its way out or in, and sliding.
    const bool zooms = carryZooms(), slides = carrySlides();
    QList<QPair<QPointer<KWin::EffectWindow>, QPointF>> left;
    for (Drawn &drawn : m_drawn) {
        if (!drawn.waits || !drawn.stays || (drawn.resizing && drawn.resizing->elapsed() < StaysWithinMs)) continue;
        left.append({drawn.window, drawn.frame.topLeft()});
        goOn(drawn, false);
    }
    // Moved once the list is read: a move can change it. Not one on its way to
    // another display, which would then draw its new size here and stay.
    for (const auto &[window, to] : std::as_const(left))
        if (window && !window->isDeleted() && window->window() && !leaving(window)) window->window()->move(to);
    const bool moving = asleepComesIn() || carryStirs() || leans || zooms || slides || stirs || std::any_of(m_rooms.cbegin(), m_rooms.cend(), [](const Room &room) { return room.given() != (room.wanted ? 1.0 : 0.0) || room.resizes(); })
        || std::any_of(m_drawn.cbegin(), m_drawn.cend(), [this](const Drawn &d) { return travelling(d); });
    repaint(Repaint::Tick);
    if (!moving) m_frames.stop();
}

void BoardStage::forget(KWin::EffectWindow *window)
{
    if (m_landed == window) m_landed = nullptr;
    forgetOpenedFrom(window);
    if (window->isDeleted()) leavesSpread(window);
    m_drawn.remove(window);
    m_icons.remove(window);
    m_names.remove(window);
    noteRails();
    repaint(Repaint::Forget);
}

void BoardStage::repaint(Repaint source, const QRectF &area)
{
    // Counted by what asked for it, and logged at most once a second when
    // kadunce.board.repaints is switched on (QT_LOGGING_RULES).
    if (KadunceBoardRepaints().isInfoEnabled()) {
        ++m_repaints[static_cast<int>(source)];
        if (!m_repaintClock.isValid()) m_repaintClock.start();
        if (m_repaintClock.elapsed() >= 1000) {
            qCInfo(KadunceBoardRepaints).nospace() << "Kadunce " << Revision << " Board asked for " << m_repaints[0] << " show, "
                                                  << m_repaints[1] << " frame, " << m_repaints[2] << " tick and " << m_repaints[3]
                                                  << " forget repaints in " << m_repaintClock.elapsed() << " ms";
            m_repaints.fill(0);
            m_repaintClock.restart();
        }
    }
    if (area.isEmpty())
        KWin::effects->addRepaintFull();
    else
        KWin::effects->addRepaint(KWin::Rect(area.toAlignedRect()));
}

bool BoardStage::sessionEnding() const
{
    return m_effect->m_sessionHold.ending();
}

bool BoardStage::holds(const KWin::EffectWindow *window) const
{
    const auto found = m_drawn.constFind(window);
    return found != m_drawn.cend() && !found->asleep;
}

bool BoardStage::parkedAtHome(const KWin::EffectWindow *window) const
{
    const auto found = m_drawn.constFind(window);
    const auto *client = window ? window->window() : nullptr;
    return parked(window) && client && client->moveResizeOutput() && client->moveResizeOutput()->name() == found->output;
}

bool BoardStage::sizesItself(const KWin::EffectWindow *window) const
{
    return m_effect->sizesItselfForCardStage(window);
}

std::optional<QSizeF> BoardStage::ownSize(const KWin::EffectWindow *window) const
{
    // One that cannot be resized is fitted by the sizes it allows.
    const auto known = m_ownSizes.constFind(window);
    if (known == m_ownSizes.cend() || !known->hasSize() || !sizesItself(window) || DesktopStageController::keepsOneSize(window)) return std::nullopt;
    return QSizeF(known->width, known->height);
}

void BoardStage::learnOwnSize(const KWin::EffectWindow *window, const WindowPlace &before)
{
    if (!window || !window->window() || m_ownSizes.contains(window) || !sizesItself(window)) return;
    const KWin::RectF own = before.floating() ? before.geometry : before.floatingGeometry;
    OwnSizeRecord record;
    record.seen = true;
    record.fill = CardStageController::ownFillOf(window->window());
    record.width = own.width();
    record.height = own.height();
    record.changedAt = -OwnSizeSettleMs - 1;
    m_ownSizes.insert(window, record);
}

void BoardStage::sizingChanged(KWin::EffectWindow *window)
{
    m_ownSizes.remove(window);
    const auto found = m_drawn.constFind(window);
    if (found == m_drawn.cend()) return;
    QTimer::singleShot(0, this, [this, output = found->output] {
        if (m_effect->m_desktopStage) m_effect->m_desktopStage->boardSettle(output);
    });
}

void BoardStage::noteOwnFrame(KWin::EffectWindow *window, bool byHand)
{
    const auto known = m_ownSizes.find(window);
    const auto found = m_drawn.constFind(window);
    if (known == m_ownSizes.end() || found == m_drawn.cend() || !window->window() || !sizesItself(window)) return;
    const OwnFill fill = CardStageController::ownFillOf(window->window());
    const QRectF frame(window->frameGeometry());
    // What the Board asked for, or has yet to be answered, is no size of its own.
    const bool answers = found->resizing || (std::abs(frame.width() - found->frame.width()) < 1.5 && std::abs(frame.height() - found->frame.height()) < 1.5);
    if (fill == OwnFill::None && known->fill == OwnFill::None
        && (found->tier != Board::Tier::Live || found->spread || found->behind || found->fills || carries(window)
            || window->isUserMove() || window->isUserResize() || (answers && !byHand))) return;
    if (!m_ownClock.isValid()) m_ownClock.start();
    const QSizeF had(known->width, known->height);
    noteOwnSize(*known, fill, {frame.x(), frame.y(), frame.width(), frame.height()}, m_ownClock.elapsed(), byHand);
    if (fill != OwnFill::None || QSizeF(known->width, known->height) == had) return;
    qInfo() << "Kadunce" << Revision << "Board stands" << logNameOf(window) << "at its own size" << frame.size();
    // Once it has finished, for one that sizes itself step by step.
    QTimer::singleShot(ownSizeWaitMs(*known, m_ownClock.elapsed()), this, [this, output = found->output] {
        if (m_effect->m_desktopStage) m_effect->m_desktopStage->boardSettle(output);
    });
}

bool BoardStage::heldAsCard(const KWin::EffectWindow *window) const
{
    return m_effect->stageHolding(window) != nullptr;
}

bool BoardStage::parked(const KWin::EffectWindow *window) const
{
    const auto found = m_drawn.constFind(window);
    return found != m_drawn.cend() && found->tier == Board::Tier::Parked;
}

bool BoardStage::asked(const KWin::EffectWindow *window, QSizeF size) const
{
    const auto found = m_drawn.constFind(window);
    return found != m_drawn.cend() && found->asked == size;
}

void BoardStage::ask(const KWin::EffectWindow *window, QSizeF size)
{
    const auto found = m_drawn.find(window);
    if (found != m_drawn.end()) found->asked = size;
}

bool BoardStage::asItIs(const Drawn &drawn)
{
    return !drawn.spread && drawn.window && (drawn.fills || drawn.window->isUserResize());
}

bool BoardStage::standsLive(const KWin::EffectWindow *window) const
{
    const auto found = m_drawn.constFind(window);
    return found != m_drawn.cend() && found->tier == Board::Tier::Live && !found->spread && !found->fills && !found->behind;
}

bool BoardStage::transforms(const KWin::EffectWindow *window) const
{
    if (fading(window)) return true;
    const auto found = m_drawn.constFind(window);
    if (found == m_drawn.cend()) return false;
    if (!carries(window) && asItIs(*found)) return false;
    return carries(window) || inRoom(window, found->to) || found->spread || found->tier != Board::Tier::Live || travelling(*found) || !inPlace(*found, QRectF(window->frameGeometry()));
}

bool BoardStage::drawnElsewhere(const KWin::EffectWindow *lead) const
{
    const auto found = m_drawn.constFind(lead);
    if (found == m_drawn.cend() || found->asleep || !lead->isOnCurrentDesktop()) return false;
    if (carries(lead)) return true;
    if (asItIs(*found) || (standsLive(lead) && m_effect->bentoMotionRect(found->window))) return false;
    return found->spread || found->behind || found->tier != Board::Tier::Live
        || (travelling(*found) && !standsAt(QRectF(lead->frameGeometry()), drawnNow(*found)));
}

bool BoardStage::drawsWhole(const KWin::EffectWindow *window) const
{
    if (fading(window)) return KWin::effects->isOpenGLCompositing();
    const auto found = m_drawn.constFind(window);
    return found != m_drawn.cend() && (found->spread || (found->barLeaves && barShown(*found) > 0.0) || carries(window)) && KWin::effects->isOpenGLCompositing();
}

std::optional<bool> BoardStage::paintWindow(const KWin::RenderTarget &renderTarget,
                                            const KWin::RenderViewport &viewport, KWin::EffectWindow *window,
                                            int mask, const KWin::Region &deviceRegion, KWin::WindowPaintData &data)
{
    const Leaving *leaves = leavingOf(window);
    const auto drawn = m_drawn.find(window);
    const Drawn *found = leaves ? &leaves->drawn : drawn == m_drawn.end() ? nullptr : &*drawn;
    if (!found || !window->window()) return std::nullopt;
    if (leaves) {
        const double left = leaves->shown();
        if (left <= 0.0) return true;
        data.multiplyOpacity(left);
    }
    // Its Stack shown under a held title bar is drawn as a pane's is.
    if (m_effect->m_stackScrub.active() && m_effect->m_stackScrubPane && !m_effect->m_stackScrubPane->isDeleted() && (window == m_effect->m_stackScrubPane || m_effect->m_stackScrubShown.contains(window))) return std::nullopt;
    // A Board window is drawn on its own display only.
    // In hand it is drawn wherever the hand is.
    if (m_effect->m_paintingOutput && m_effect->m_paintingOutput->name() != found->output && !carries(window)) return true;
    const bool carried = carries(window);
    // Out of sight in its Stack; a card that has left it stands for itself.
    if (!carried && found->bar && !found->bar->shows() && (found->barLeaves ? found->behind : found->spread)) return true;
    const bool covered = found->covered && found->clock.isValid() && found->clock.elapsed() < found->travel;
    const double shown = !found->behind || covered || (found->barLeaves && barShown(*found) > 0.0) ? 1.0 : peekShown(*found);
    if (shown <= 0.0) return true;
    if (shown < 1.0) data.multiplyOpacity(shown);
    if (found->asleep) data.multiplyOpacity(asleepShown(*found));
    // The window in hand follows it, even once the view has paged its place
    // away, and stays readable; the marks are drawn over it.
    if (!carried && asItIs(*found)) return std::nullopt;
    // Let go of a line, it travels as a layout's pane (animateBentoLayout).
    if (!carried && standsLive(window) && m_effect->bentoMotionRect(window)) return std::nullopt;
    QRectF box = leaves ? leaves->now() : carried ? carriedBox() : found->behind ? peekBox(*found) : drawnNow(*found);
    if (!carried && !covered && !found->spread && found->tier == Board::Tier::Parked && !travelling(*found)) return true;
    if (!carried && !found->spread && found->tier == Board::Tier::Icon && !travelling(*found)) {
        drawIcon(renderTarget, viewport, window, box);
        return true;
    }
    const QRectF frame(window->frameGeometry());
    if (frame.width() <= 0.0 || frame.height() <= 0.0) return true;
    if (const auto card = barred(*found, box)) return paintBarred(renderTarget, viewport, window, mask, deviceRegion, data, *found, *card);
    const bool roomed = !carried && inRoom(window, box);
    if (!carried && !roomed && found->tier == Board::Tier::Live && ((travelling(*found) && standsAt(frame, box)) || inPlace(*found, frame))) return std::nullopt;
    // The window's whole frame is fitted into its box. A picture keeps its
    // window's shape, centred in its place.
    double sx = box.width() / frame.width();
    double sy = box.height() / frame.height();
    // So does a card in Spread whose window has not drawn its place's shape.
    const bool otherShape = found->spread && std::abs(sx - sy) > 0.03 * std::max(sx, sy);
    const auto *row = otherShape && !carried && !roomed && m_effect->m_desktopStage ? m_effect->m_desktopStage->boardSpread(found->output) : nullptr;
    // One that keeps its own shape after all is shown whole again.
    constexpr qint64 RedrawsWithinMs = 1500;
    if (row && !leaves && m_effect->m_desktopStage->boardInHand(found->output)) drawn->reshaped.start();
    const bool reshaped = row && found->reshaped.isValid() && found->reshaped.elapsed() < RedrawsWithinMs;
    if (!reshaped && (found->tier == Board::Tier::Picture || otherShape)) {
        sx = sy = std::min(sx, sy);
        box = QRectF(box.center() - QPointF(frame.width() * sx, frame.height() * sy) / 2.0,
                     QSizeF(frame.width() * sx, frame.height() * sy));
    }
    const bool cropped = !carried && !roomed && found->cropped && !found->spread
        && (found->tier == Board::Tier::Live || found->tier == Board::Tier::Parked);
    if (cropped || reshaped) {
        sx = sy = reshaped ? row->scale() : 1.0;
        // It ends where its window does. In a row that parts, a place stands
        // open before its window has drawn it, and that room is the backing's.
        const QSizeF stands(frame.width() * sx, frame.height() * sy);
        box.setSize(Board::cardEnds(box.size(), stands, reshaped ? found->frame.size() * sx : stands));
        if (m_effect->m_destinationShader && (frame.width() * sx < box.width() - 0.5 || frame.height() * sy < box.height() - 0.5))
            paintCardBacking(m_effect->m_destinationShader.get(), renderTarget, viewport,
                deviceRegion & KWin::Region(viewport.mapToDeviceCoordinatesAligned(KWin::RectF(box))), box, float(data.opacity()));
    }
    data.setXScale(data.xScale() * sx);
    data.setYScale(data.yScale() * sy);
    // Making room for the window in hand, it keeps its scale and is cut.
    const auto room = roomed ? inRoom(window, box) : std::nullopt;
    if (room) box.translate(room->shift);
    data.setXTranslation(data.xTranslation() + box.x() - frame.x());
    data.setYTranslation(data.yTranslation() + box.y() - frame.y());
    KWin::Region clip = deviceRegion;
    const auto seen = room ? std::optional<QRectF>(room->seen) : cropped || reshaped ? std::optional<QRectF>(box) : std::nullopt;
    if (seen) {
        clip &= KWin::Region(viewport.mapToDeviceCoordinatesAligned(KWin::RectF(*seen)));
        m_effect->m_fanApertureWindow = window;
        m_effect->m_fanPaintSize = QSizeF(data.xScale(), data.yScale());
        m_effect->m_fanApertureOrigin = (seen->topLeft() - box.topLeft()) * viewport.scale();
        m_effect->m_fanApertureSize = seen->size() * viewport.scale();
        m_effect->m_fanApertureRadius = float(cardTuning().cornerRadius * viewport.scale());
    }
    const auto uncut = qScopeGuard([&] {
        if (!seen) return;
        m_effect->m_fanApertureWindow = nullptr;
        m_effect->m_fanPaintSize = {};
        m_effect->m_fanApertureOrigin = {};
        m_effect->m_fanApertureSize = {};
        m_effect->m_fanApertureRadius = 0.0F;
    });
    const bool done = painted([&] {
        return KWin::effects->paintWindow(renderTarget, viewport, window,
                                          mask | KWin::Effect::PAINT_WINDOW_TRANSFORMED, clip, data);
    });
    if (carried) drawCarriedEdge(renderTarget, viewport, deviceRegion, box);
    // In the row each keeps to its card, clear of the cards beside it.
    const QRectF whole = seen.value_or(box);
    return paintDialogs(renderTarget, viewport, window, box.topLeft(), std::min(sx, sy), data.opacity(),
        found->spread && !carried ? deviceRegion & KWin::Region(viewport.mapToDeviceCoordinatesAligned(KWin::RectF(whole))) : deviceRegion) && done;
}

void BoardStage::drawIcon(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
                          KWin::EffectWindow *window, const QRectF &box)
{
    constexpr int Side = 160;
    auto &texture = m_icons[window];
    if (!texture) {
        QImage image(Side, Side, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(255, 255, 255, 40));
        painter.drawRoundedRect(image.rect(), 24, 24);
        // The image has one pixel to a point, whatever the display's scale.
        const QPixmap icon = window->icon().pixmap(QSize(96, 96), 1.0);
        painter.drawPixmap(QPointF(Side - icon.width(), Side - icon.height()) / 2.0, icon);
        painter.end();
        texture = std::shared_ptr<KWin::GLTexture>(KWin::GLTexture::upload(image).release());
    }
    if (!texture) return;
    const double side = std::max(24.0, std::min({box.width(), box.height(), double(Side)}));
    KWin::ShaderBinder binder(KWin::ShaderTrait::MapTexture);
    auto *shader = KWin::ShaderManager::instance()->getBoundShader();
    auto matrix = viewport.projectionMatrix();
    matrix.scale(viewport.scale(), viewport.scale());
    matrix.translate(box.center().x() - side / 2.0, box.center().y() - side / 2.0);
    shader->setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, matrix);
    shader->setColorspaceUniforms(KWin::ColorDescription::sRGB, renderTarget.colorDescription(),
                                  KWin::RenderingIntent::Perceptual);
    const bool blended = glIsEnabled(GL_BLEND);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    texture->bind();
    texture->render(QSizeF(side, side));
    texture->unbind();
    if (!blended) glDisable(GL_BLEND);
}

QString BoardStage::rail(const QString &output) const
{
    if (!m_onNow.contains(output)) return cardRailState(output);
    return m_effect->m_desktopStage ? m_effect->m_desktopStage->boardRailState(output) : QString();
}

bool BoardStage::floatsOver(const KWin::EffectWindow *window, const QString &identity) const
{
    return isScreenshotTool(identity) && window->hasDecoration() && !window->keepAbove() && !window->isFullScreen()
        && window->screen() && isOn(window->screen())
        // Said as it opens: one already held as a card or in a place stays so.
        && !holds(window) && m_effect->m_cardStage->liveCardIndex(window) < 0 && !m_effect->sessionHolding(window);
}

bool BoardStage::slideTo(const QString &output, double offset, bool rest)
{
    if (!m_effect->callerMayDrive(this)) return false;
    if (!m_onNow.contains(output)) return cardSlideTo(output, offset, rest);
    return m_effect->m_desktopStage && !m_carry
        && m_effect->m_desktopStage->boardSlideTo(output, offset, rest);
}

bool BoardStage::goTo(const QString &output, int column)
{
    if (!m_effect->callerMayDrive(this)) return false;
    if (!m_onNow.contains(output)) return cardGoToColumn(output, column);
    return m_effect->m_desktopStage && !m_carry
        && m_effect->m_desktopStage->boardGoToColumn(output, column);
}

bool BoardStage::page(const QString &output, int direction)
{
    if (!m_effect->callerMayDrive(this)) return false;
    if (direction == 0) return false;
    if (!m_onNow.contains(output)) return cardPage(output, direction);
    if (!m_effect->m_desktopStage || m_carry) return false;
    // One screenful per slide, as for the wheel over the windows.
    if (m_frames.isActive()) return true;
    const KWin::LogicalOutput *screen = KWin::effects->findScreen(output);
    return screen && m_effect->m_desktopStage->boardPage(outputRect(screen).center(), direction);
}

void BoardStage::noteRails()
{
    // Told once a turn, however many changes made it.
    if (m_railsDue) return;
    m_railsDue = true;
    QTimer::singleShot(0, this, [this] {
        m_railsDue = false;
        QSet<QString> displays = m_onNow;
        for (const KWin::LogicalOutput *display : KWin::effects->screens()) displays.insert(display->name());
        for (auto told = m_railsTold.cbegin(); told != m_railsTold.cend(); ++told) displays.insert(told.key());
        for (const QString &output : std::as_const(displays)) {
            const QString now = rail(output);
            if (m_railsTold.value(output) == now) continue;
            m_railsTold.insert(output, now);
            Q_EMIT railChanged(output, now);
        }
    });
}

QString BoardStage::boardState() const
{
    QJsonArray out;
    const QRectF visits = m_visitor && m_visitorLight && m_visitorLight->shows() > 0.0F
        ? (m_visitor->aim.lands.isEmpty() ? m_visitor->aim.named : m_visitor->aim.lands) : QRectF();
    for (const Drawn &drawn : m_drawn) {
        if (!drawn.window) continue;
        const QRectF frame(drawn.window->frameGeometry());
        const QRectF now = inPlace(drawn, frame) ? frame : drawnNow(drawn);
        // What is left of it to see while it makes room.
        const auto room = inRoom(drawn.window, now);
        const QRectF seen = room ? room->seen : now;
        out.append(QJsonObject{{QStringLiteral("window"), logNameOf(drawn.window)},
            {QStringLiteral("id"), drawn.window->internalId().toString(QUuid::WithoutBraces)},
            {QStringLiteral("output"), drawn.output},
            {QStringLiteral("screenOutput"), drawn.window->screen() ? drawn.window->screen()->name() : QString()},
            {QStringLiteral("tier"), QString::fromLatin1(tierName(drawn.tier))},
            {QStringLiteral("fills"), drawn.fills},
            {QStringLiteral("spread"), drawn.spread}, {QStringLiteral("asleep"), drawn.asleep != nullptr},
            {QStringLiteral("behind"), drawn.behind},
            {QStringLiteral("peeks"), drawn.peeks},
            {QStringLiteral("bar"), drawn.bar && !drawn.barLeaves && drawn.spread ? QJsonValue(QJsonObject{{QStringLiteral("rung"), drawn.bar->rung},
                {QStringLiteral("height"), drawn.bar->height}, {QStringLiteral("place"), drawn.bar->place}, {QStringLiteral("of"), drawn.bar->of},
                {QStringLiteral("more"), drawn.bar->more}, {QStringLiteral("held"), drawn.bar->held}, {QStringLiteral("edge"), drawn.bar->edge},
                {QStringLiteral("pointed"), m_pointed == drawn.window}}) : QJsonValue()},
            {QStringLiteral("stack"), int(m_effect->m_desktopStage ? m_effect->m_desktopStage->boardBehind(drawn.window).size() + 1 : 1)},
            {QStringLiteral("drawn"), QJsonArray{now.x(), now.y(), now.width(), now.height()}},
            {QStringLiteral("seen"), QJsonArray{seen.x(), seen.y(), seen.width(), seen.height()}},
            {QStringLiteral("frame"), QJsonArray{frame.x(), frame.y(), frame.width(), frame.height()}},
            {QStringLiteral("hand"), carries(drawn.window) ? QJsonValue(QJsonArray{carriedBox().x(), carriedBox().y(), carriedBox().width(), carriedBox().height()}) : QJsonValue()},
            {QStringLiteral("lit"), carries(drawn.window) && m_carry->light.shows() > 0.0F && m_carry->aim.kind != DesktopStageController::BoardAim::Kind::None
                && (!m_carry->up || !m_carry->aim.after || m_carry->aim.lands.isEmpty() || m_effect->m_desktopStage->boardParted(drawn.output))},
            // The place lit for it on another display.
            {QStringLiteral("place"), !visits.isEmpty() && m_visitor->window == drawn.window
                ? QJsonValue(QJsonArray{visits.x(), visits.y(), visits.width(), visits.height()}) : QJsonValue()},
            {QStringLiteral("notesStay"), m_notesStay.value(drawn.output).cards.contains(drawn.window)},
            {QStringLiteral("active"), KWin::effects->activeWindow() == drawn.window}});
    }
    return QString::fromUtf8(QJsonDocument(out).toJson(QJsonDocument::Compact));
}
}
