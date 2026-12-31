/* SPDX-License-Identifier: GPL-2.0-or-later */
// An application another program carries over a Board (REQUESTS.md), as the
// dock does with one pulled up out of its row. It is named the same places a
// window in hand is, by the same map (BoardCarry.cpp), and let go there it
// takes the place: a window already open at once, one just started as it opens.

#include "BoardCarry.h"
#include "BoardInput.h"
#include "BoardStage.h"
#include "EffectInternal.h"
#include "LogPlace.h"

#include <core/output.h>
#include <effect/effecthandler.h>
#include <window.h>

namespace Kadunce
{
namespace
{
// A requester that says nothing for this long is not carrying any more.
constexpr int QuietMs = 30000;
// The longest an application still starting is waited for.
constexpr int StartsWithinMs = 60000;
}

BoardStage::Asked BoardStage::askedFor(const QStringList &applicationIds, const QString &windowId)
{
    Asked asked;
    asked.application = PendingLaunch::make(applicationIds, QStringLiteral("carry"));
    QString requested = windowId.trimmed();
    requested.remove(QLatin1Char('{')).remove(QLatin1Char('}'));
    asked.running = !requested.isEmpty();
    if (!asked.running) return asked;
    for (auto *candidate : KWin::effects->stackingOrder())
        if (candidate && !candidate->isDeleted() && candidate->window()
            && windowIdentity(candidate).compare(requested, Qt::CaseInsensitive) == 0) asked.window = candidate;
    return asked;
}

void BoardStage::carryApplication(const QStringList &applicationIds, const QString &windowId)
{
    if (!m_effect->callerMayDrive(this)) return;
    if (m_carry && m_carry->asked) endAsked(false);
    m_askEscaped = false;
    m_asked = askedFor(applicationIds, windowId);
}

void BoardStage::noteNeed(const KWin::EffectWindow *window, QSizeF need)
{
    m_needs.insert(applicationIdentity(window), need);
}

KWin::EffectWindow *BoardStage::carriedAs() const
{
    if (!m_carry || !m_carry->window || !m_carry->asked || !m_effect->m_desktopStage)
        return m_carry ? m_carry->window.data() : nullptr;
    KWin::EffectWindow *front = m_effect->m_desktopStage->boardFrontOf(m_carry->window);
    return front ? front : m_carry->window.data();
}

std::optional<PlacementAimKind> BoardStage::aimAsked(QPointF at)
{
    if (m_askEscaped) return PlacementAimKind::None;
    KWin::LogicalOutput *output = KWin::effects->screenAt(at.toPoint());
    const bool mine = output && isOn(output) && QRectF(output->geometry()).contains(at) && m_effect->m_desktopStage;
    // An empty Board has no places to name: the application opens there.
    if (!mine || m_effect->m_desktopStage->boardCards(output->name(), nullptr).isEmpty()) {
        endAsked(false);
        return std::nullopt;
    }
    if (at.y() >= QRectF(output->geometry()).bottom() - PlacementDockBand) {
        endAsked(false);
        return PlacementAimKind::None;
    }
    if (m_carry && !m_carry->asked) return PlacementAimKind::None;
    if (m_carry && m_carry->output != output->name()) endAsked(false);
    if (!m_carry) {
        m_carry = std::make_unique<BoardCarry>();
        m_marks = {};
        m_carry->asked = true;
        m_carry->running = m_asked.running && m_asked.window;
        m_carry->window = m_asked.window;
        m_carry->output = output->name();
        m_carry->contact = m_carry->now = at;
        if (m_asked.application) {
            m_carry->name = m_asked.application->identities.first();
            for (auto need = m_needs.cbegin(); !m_carry->running && need != m_needs.cend(); ++need)
                if (m_asked.application->matches(need.key())) m_carry->need = need.value();
        }
        m_carry->edge.setSingleShot(true);
        connect(&m_carry->edge, &QTimer::timeout, this, [this] { carryPage(); });
        m_carry->rest.setSingleShot(true);
        connect(&m_carry->rest, &QTimer::timeout, this, [this] { carryAim(); });
        m_carry->quiet.setSingleShot(true);
        m_carry->quiet.setInterval(QuietMs);
        // Queued: it ends the carry that holds the timer.
        connect(&m_carry->quiet, &QTimer::timeout, this, [this, over = m_carry.get()] {
            if (m_carry.get() == over) endAsked(false);
        }, Qt::QueuedConnection);
        qInfo() << "Kadunce" << Revision << "Board on" << m_carry->output << "is asked for a place for" << m_carry->name
                << (m_carry->running ? "already open" : "not open yet") << "least size" << m_carry->need;
    }
    m_carry->quiet.start();
    carryMove(at);
    return m_carry && m_carry->aim.kind != DesktopStageController::BoardAim::Kind::None ? PlacementAimKind::Place
                                                                                         : PlacementAimKind::None;
}

QRectF BoardStage::sideOf(const DesktopStageController::BoardAim &aim)
{
    QRectF place = aim.card;
    switch (aim.side) {
    case Board::Side::Left: place.setRight(place.center().x() - RoomSeam); break;
    case Board::Side::Right: place.setLeft(place.center().x() + RoomSeam); break;
    case Board::Side::Above: place.setBottom(place.center().y() - RoomSeam); break;
    case Board::Side::Below: place.setTop(place.center().y() + RoomSeam); break;
    }
    return place;
}

std::optional<QRectF> BoardStage::askedPlace() const
{
    using Kind = DesktopStageController::BoardAim::Kind;
    const KWin::LogicalOutput *output = m_carry && m_carry->asked && m_effect->m_desktopStage ? screenNamed(m_carry->output) : nullptr;
    if (!output || m_carry->aim.kind == Kind::None) return std::nullopt;
    // What lights there once the hand rests, though it may not have yet.
    const auto &aim = m_carry->aim;
    QRectF place = sideOf(aim);
    if (aim.rung) place = m_effect->m_desktopStage->boardOpenRung(m_carry->output);
    else if (aim.kind == Kind::Swap || aim.kind == Kind::Stack) place = aim.card;
    else if (aim.kind == Kind::Whole || aim.kind == Kind::Desktop || aim.kind == Kind::Stand) place = aim.named;
    else if (!aim.lands.isEmpty()) place = aim.lands;
    else if (aim.kind == Kind::Alone || aim.kind == Kind::Edge) place = aim.named;
    place = place.intersected(QRectF(output->geometry()));
    return place.isEmpty() ? std::nullopt : std::optional(place);
}

bool BoardStage::openBeside(const QStringList &applicationIds)
{
    m_beside.reset();
    auto application = PendingLaunch::make(applicationIds, QStringLiteral("beside"));
    const KWin::LogicalOutput *output = KWin::effects->activeScreen();
    if (!application || !output || !isOn(output) || !m_effect->m_desktopStage) return false;
    m_beside = Beside{std::move(*application), m_effect->m_desktopStage->boardSpreadSelected(output->name()), {}};
    m_beside->since.start();
    return true;
}

// A window the Board has not taken by then is not placed by its card later on.
constexpr int OpenedKeptMs = 5000;

void BoardStage::openedFrom(const KWin::EffectWindow *window, KWin::EffectWindow *card, OpenedFrom::Lands lands)
{
    forgetOpenedFrom(window);
    m_openedFrom.append({window, card, lands, {}});
    m_openedFrom.last().since.start();
}

void BoardStage::forgetOpenedFrom(const KWin::EffectWindow *window)
{
    m_openedFrom.removeIf([window](const Opened &one) { return !one.window || !one.card || one.window == window || one.since.hasExpired(OpenedKeptMs); });
}

std::optional<BoardStage::Opened> BoardStage::takeOpenedFrom(const KWin::EffectWindow *window, bool inFront)
{
    const auto kept = std::find_if(m_openedFrom.cbegin(), m_openedFrom.cend(), [window](const Opened &one) { return window && one.window == window; });
    if (kept == m_openedFrom.cend() || (kept->lands == OpenedFrom::Lands::InFront) != inFront) return std::nullopt;
    const Opened from = *kept;
    const bool late = !from.card || from.card->isDeleted() || from.since.hasExpired(OpenedKeptMs);
    forgetOpenedFrom(window);
    return late ? std::nullopt : std::optional(from);
}

std::optional<BoardStage::Beside> BoardStage::takeBeside(const KWin::EffectWindow *window)
{
    if (const auto from = takeOpenedFrom(window, false))
        return Beside{{}, from->card, {}, from->lands == OpenedFrom::Lands::Alone ? Board::Books::Opens::Apart : Board::Books::Opens::Beside};
    if (!m_beside || m_beside->since.elapsed() > Effect::PlacementLaunchTimeoutMs
        || !m_beside->application.matches(applicationIdentity(window))) return std::nullopt;
    return std::exchange(m_beside, std::nullopt);
}

void BoardStage::endAsked(bool commit)
{
    if (!m_carry || !m_carry->asked) return;
    settleRooms(commit);
    if (!commit) seeOffGuest();
    m_carry.reset();
    repaint(Repaint::Tick);
}

void BoardStage::dropAsked()
{
    m_askEscaped = false;
    endAsked(false);
}

bool BoardStage::escapeAsked()
{
    if (!(m_carry && m_carry->asked) && !m_effect->m_placementAim) return false;
    qInfo() << "Kadunce" << Revision << "Escape: the application carried from elsewhere goes nowhere";
    m_effect->clearPlacementAim();
    m_askEscaped = true;
    return true;
}

void BoardStage::letGoAsked(const QStringList &applicationIds, const QString &windowId)
{
    m_letGo.reset();
    m_asked = {};
    if (!m_carry || !m_carry->asked || m_carry->aim.kind == DesktopStageController::BoardAim::Kind::None) return;
    Placed placed{askedFor(applicationIds, windowId), m_carry->output, m_carry->aim, {}};
    placed.since.start();
    qInfo() << "Kadunce" << Revision << "Board on" << placed.output << "lets go of" << applicationIds << "at" << logPlace(m_carry->now);
    m_letGo = placed;
    if (placed.what.running) {
        endAsked(bool(placed.what.window));
        return;
    }
    // Its neighbour keeps the room it made while the application starts.
    m_roomHeld = std::any_of(m_rooms.cbegin(), m_rooms.cend(), [](const Room &room) { return room.wanted; });
    if (!m_roomHeld) {
        endAsked(false);
        return;
    }
    seeOffGuest();
    m_carry.reset();
    repaint(Repaint::Tick);
    if (!placed.what.application) return;
    m_start.begin(*placed.what.application, [this] {
        qInfo() << "Kadunce" << Revision << "the application let go opened no window; the card has its place again";
        closeHeldRoom(false);
    });
    // One that only brings a window forward has answered with it.
    m_answers = std::make_unique<QObject>();
    for (KWin::EffectWindow *window : KWin::effects->stackingOrder()) {
        if (!m_effect->isApplicationWindow(window) || !window->window() || !placed.what.application->matches(applicationIdentity(window))
            || (standsLive(window) && window->screen() && window->screen()->name() == placed.output)) continue;
        const auto answered = [this, client = window->window()] {
            // Next turn: this may be what is being called from.
            if (client->isActive() || client->isDemandingAttention())
                QTimer::singleShot(0, m_answers.get(), [this] { closeHeldRoom(false); });
        };
        connect(window->window(), &KWin::Window::activeChanged, m_answers.get(), answered);
        connect(window->window(), &KWin::Window::demandsAttentionChanged, m_answers.get(), answered);
    }
}

void BoardStage::closeHeldRoom(bool commit)
{
    m_start.end();
    m_answers.reset();
    if (std::exchange(m_roomHeld, false)) settleRooms(commit);
}

bool BoardStage::stillStarting() const
{
    return m_roomHeld && m_placed && m_start.starting() && m_placed->since.elapsed() < StartsWithinMs;
}

void BoardStage::tendHeldRoom()
{
    if (!m_roomHeld) return;
    // Another carry asks for its own room.
    if (m_carry) {
        m_roomHeld = false;
        m_start.end();
        m_answers.reset();
    } else if ((!m_letGo && !m_placed) || std::any_of(m_rooms.cbegin(), m_rooms.cend(), [this](const Room &room) {
                 const auto card = m_drawn.constFind(room.card.data());
                 return room.wanted && (card == m_drawn.cend() || card->spread || card->tier != Board::Tier::Live); })) closeHeldRoom(false);
}

bool BoardStage::pressInHeldRoom(QPointF at)
{
    const Placed *placed = m_placed ? &*m_placed : nullptr;
    const KWin::LogicalOutput *output = KWin::effects->screenAt(at.toPoint());
    if (!m_roomHeld || !placed || !output || output->name() != placed->output || !boardUnder(at)) return false;
    bool behind = false;
    for (const Drawn &drawn : std::as_const(m_drawn)) {
        if (!drawn.window || drawn.output != placed->output || !standsLive(drawn.window)) continue;
        const QRectF box = drawnNow(drawn);
        const auto left = inRoom(drawn.window, box);
        // Seen where it stands, it takes its own.
        if ((left ? left->shift.isNull() && left->seen.contains(at) : box.contains(at))) return false;
        behind = behind || box.contains(at);
    }
    if (behind) closeHeldRoom(false);
    return behind;
}

void BoardStage::forgetLaunch()
{
    m_placed.reset();
    closeHeldRoom(false);
}

void BoardStage::forgetAsked()
{
    const auto was = std::exchange(m_letGo, std::nullopt);
    closeHeldRoom(false);
    // Its neighbour made room for it, and takes its whole place again.
    if (was && m_effect->m_desktopStage) m_effect->m_desktopStage->boardPlaceAll(was->output, true);
}

bool BoardStage::landAsked(KWin::EffectWindow *window, KWin::LogicalOutput *output)
{
    // A window already open is let go now; one just started was let go before.
    const auto was = std::exchange(m_letGo ? m_letGo : m_placed, std::nullopt);
    closeHeldRoom(window && output && was && output->name() == was->output);
    if (!was || !m_effect->m_desktopStage) return false;
    const Placed &placed = *was;
    DesktopStageController &desktop = *m_effect->m_desktopStage;
    if (!window || !window->window() || !output || output->name() != placed.output || !isOn(output)) {
        desktop.boardPlaceAll(placed.output, true);
        return false;
    }
    if (placed.landed) return true;
    if (desktop.boardHolding(window) == placed.output && !window->isMinimized()) {
        // One that waits in a Stack comes to its front, and the Stack goes whole.
        if (desktop.boardFrontOf(window)) (void)desktop.boardCallForward(window);
        const bool done = desktop.boardDrop(placed.output, window, placed.aim);
        placedByHand(window);
        if (done) KWin::effects->activateWindow(window);
        // Refused after all, its neighbour takes its whole place again.
        else desktop.boardPlaceAll(placed.output, true);
        return done;
    }
    // From its icon, or from another display, it lands as it arrives.
    m_visitor = Visitor{window, placed.output, placed.aim, {}, {}};
    m_visitor->since.start();
    if (window->isMinimized()) window->unminimize();
    if (window->screen() != output) sendAway(window, output);
    KWin::effects->activateWindow(window);
    return true;
}
}
