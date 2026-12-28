/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// A finger on a Board display's Spread, by the measures of a row of cards
// (RowTravel.h, SpreadStroke.h): a card thrown up closes its app, one pulled
// down leaves its Stack or its view, and a Board let go while sliding coasts.
#include "BoardStage.h"

#include "ActiveSlide.h"
#include "DesktopStageController.h"
#include "EffectInternal.h"
#include "LogName.h"
#include "PaneLeaving.h"
#include "RowTravel.h"

#include <core/output.h>
#include <effect/effecthandler.h>
#include <window.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace Kadunce
{
namespace
{
// How long a thrown app has to close before its card comes back, and how long
// after it was asked before what it draws counts as a question of its own.
constexpr int CloseWaitMs = 2000;
constexpr int QuestionWaitMs = 400;
// A Board that would take less than this to coast to its rest, or more, glides
// there instead, in seconds.
constexpr double CoastShortest = 0.15;
constexpr double CoastLongest = 1.0;
}

void BoardStage::turnFollows(QPointF from, double by)
{
    auto *stage = m_effect->m_desktopStage;
    const KWin::LogicalOutput *output = KWin::effects->screenAt(from.toPoint());
    if (!m_turn) {
        if (!stage || !output || !stage->boardUsesViews(output->name())) return;
        m_turn = Turn{output->name(), stage->boardOffset(output->name()), QRectF(output->geometry()).width()};
    }
    if (stage) (void)stage->boardSlideTo(m_turn->output, m_turn->offset - std::clamp(by, -m_turn->width, m_turn->width), false);
}

void BoardStage::turnEnds(int side, double by, double speed)
{
    auto *stage = m_effect->m_desktopStage;
    const std::optional<Turn> turn = std::exchange(m_turn, std::nullopt);
    if (!turn || !stage) return;
    const double inward = -side * by, quick = -side * speed;
    const bool turns = inward > 0.0 && activeSlideCommits(inward / turn->width, quick * 1000.0 / turn->width);
    (void)stage->boardSlideTo(turn->output, turns ? stage->boardOffsetBeside(turn->output, turn->offset, side) : turn->offset, true);
    if (!turns) return;
    stage->boardTurned(turn->output);
    noteRails();
}

bool BoardStage::riseBegins(QPointF at)
{
    KWin::LogicalOutput *output = KWin::effects->screenAt(at.toPoint());
    if (!everywhere() || m_carry || !output || !m_effect->m_desktopStage) return false;
    KWin::EffectWindow *window = m_effect->m_desktopStage->boardSpreadWindowAt(output->name(), at);
    if (!window || !m_drawn.contains(window)) return false;
    m_rises.removeIf([window](const Rise &rise) { return rise.window == window; });
    m_effect->m_desktopStage->boardRaise(window);
    Rise rise;
    rise.window = window;
    rise.parts = m_effect->m_desktopStage->boardCanPart(window);
    m_rises.append(rise);
    return true;
}

void BoardStage::riseMoves(double travel)
{
    for (Rise &rise : m_rises)
        if (rise.phase == Rise::Phase::Held) rise.y = liftShown(travel, rise.parts);
    KWin::effects->addRepaintFull();
}

void BoardStage::riseEnds(double speed)
{
    for (Rise &rise : m_rises) {
        if (rise.phase != Rise::Phase::Held) continue;
        rise.phase = Rise::Phase::Returning;
        rise.speed = speed * 1000.0;
        const QPointer<KWin::EffectWindow> window = rise.window;
        if (!window || window->isDeleted()) break;
        const LiftOutcome outcome = liftOutcome(rise.y, speed, rise.parts);
        if (outcome == LiftOutcome::PullOut) {
            // On the next turn, never inside the input filter's own callback.
            QTimer::singleShot(0, this, [this, window] {
                if (window && m_effect->m_desktopStage) (void)m_effect->m_desktopStage->boardPart(window);
                placedByHand(window);
            });
        } else if (outcome == LiftOutcome::Close) {
            QTimer::singleShot(0, this, [this, window, speed] {
                if (window && !window->isDeleted()) throwCard(window, speed * 1000.0);
            });
        }
        break;
    }
    m_frames.start();
}

void BoardStage::throwCard(KWin::EffectWindow *window, double speed)
{
    auto rise = std::find_if(m_rises.begin(), m_rises.end(), [window](const Rise &r) { return r.window == window; });
    if (rise == m_rises.end()) rise = m_rises.insert(m_rises.end(), Rise{});
    rise->window = window;
    rise->phase = Rise::Phase::Thrown;
    rise->speed = std::min(speed, -CloseThrowSpeed);
    rise->asked.start();
    qInfo() << "Kadunce" << Revision << "Board card thrown up:" << logNameOf(window);
    connect(window, &KWin::EffectWindow::windowDamaged, this, [this](KWin::EffectWindow *drawn) {
        for (Rise &r : m_rises)
            if (r.window == drawn && r.asked.isValid() && !r.drew.isValid()) r.drew.start();
    });
    m_frames.start();
    window->closeWindow();
}

bool BoardStage::thrownAway(const KWin::EffectWindow *window) const
{
    return std::any_of(m_rises.cbegin(), m_rises.cend(), [window](const Rise &rise) {
        return rise.window == window && rise.phase == Rise::Phase::Thrown && rise.gone;
    });
}

double BoardStage::Leaving::shown() const
{
    return held ? paneLeavingOpacity(double(since.elapsed()), double(motion(PaneLeavingDuration)), false) : 0.0;
}

QRectF BoardStage::Leaving::now() const
{
    return box.translated(0.0, speed * double(since.elapsed()) / 1000.0);
}

void BoardStage::leavesSpread(KWin::EffectWindow *window)
{
    const auto rise = std::find_if(m_rises.cbegin(), m_rises.cend(), [window](const Rise &r) { return r.window == window; });
    const auto drawn = m_drawn.constFind(window);
    const bool thrown = rise != m_rises.cend() && rise->phase == Rise::Phase::Thrown;
    if (drawn != m_drawn.cend() && drawn->spread && !carries(window) && motion(PaneLeavingDuration) > 1) {
        Leaving card{nullptr, *drawn, drawnNow(*drawn), thrown ? rise->speed : 0.0, {}};
        // Past the edge already, or out of sight in its Stack, it only stays so.
        if (!(thrown && rise->gone) && !drawn->behind) card.held = std::make_unique<KWin::EffectWindowDeletedRef>(window);
        // Nothing keeps such a one, so a sleeping card's own hold goes now:
        // let go of later, it would name a window KWin has freed.
        if (!card.held) card.drawn.asleep.reset();
        card.since.start();
        // KDE's closing animation would shrink it, and fade it on its own.
        window->setData(KWin::WindowClosedGrabRole, QVariant::fromValue(static_cast<void *>(m_effect)));
        qInfo() << "Kadunce" << Revision << "Board card leaves Spread:" << logNameOf(window) << "from" << card.box
                << (thrown ? "going up" : "where it stood");
        m_leaving.push_back(std::move(card));
        m_frames.start();
    }
    m_rises.removeIf([window](const Rise &r) { return r.window == window; });
}

const BoardStage::Leaving *BoardStage::leavingOf(const KWin::EffectWindow *window) const
{
    const auto found = std::find_if(m_leaving.cbegin(), m_leaving.cend(),
                                    [window](const Leaving &card) { return window && card.drawn.window == window; });
    return found == m_leaving.cend() ? nullptr : &*found;
}

bool BoardStage::leavingStirs()
{
    for (Leaving &card : m_leaving) {
        if (!card.held || card.shown() > 0.0) continue;
        card.drawn.asleep.reset();
        card.held.reset();
    }
    std::erase_if(m_leaving, [](const Leaving &card) { return !card.drawn.window; });
    return std::any_of(m_leaving.cbegin(), m_leaving.cend(), [](const Leaving &card) { return card.held != nullptr; });
}

double BoardStage::risenBy(const KWin::EffectWindow *window) const
{
    for (const Rise &rise : m_rises)
        if (rise.window == window) return rise.y;
    return 0.0;
}

void BoardStage::coastFrom(QPointF at, double speed)
{
    const KWin::LogicalOutput *output = KWin::effects->screenAt(at.toPoint());
    auto *stage = m_effect->m_desktopStage;
    if (!output || !stage) return;
    speed *= 1000.0;
    const bool slow = !everywhere() || std::abs(speed) < RowCoastRelease || travelDuration() <= 1;
    const double glide = slow ? 0.0 : speed * std::abs(speed) / (2.0 * RowFriction);
    const double left = stage->boardToRest(output->name(), glide);
    double slowing = RowFriction;
    if (slow || left != 0.0) {
        const double seconds = slow ? 0.0 : 2.0 * left / speed;
        if (seconds < CoastShortest || seconds > CoastLongest) {
            (void)stage->boardSlideSpread(output->name(), left, true);
            return;
        }
        slowing = speed * speed / (2.0 * std::abs(left));
    }
    m_coast = Coast{output->name(), speed, slowing};
    m_stirred.start();
    m_frames.start();
}

bool BoardStage::coastStops()
{
    const bool fast = m_coast && std::abs(m_coast->speed) > RowCatchSpeed;
    m_coast.reset();
    return fast;
}

bool BoardStage::spreadStirs()
{
    if (m_rises.isEmpty() && !m_coast) return false;
    const double seconds = m_stirred.isValid() ? std::clamp(double(m_stirred.restart()) / 1000.0, 0.0, 0.05) : 0.0;
    if (!m_stirred.isValid()) m_stirred.start();
    if (m_coast) {
        const double was = m_coast->speed;
        m_coast->speed = was > 0.0 ? std::max(0.0, was - m_coast->slowing * seconds) : std::min(0.0, was + m_coast->slowing * seconds);
        // At the Board's end, or slowed to nothing, it rests.
        const QString on = m_coast->output;
        if (!m_effect->m_desktopStage || (seconds > 0.0 && !m_effect->m_desktopStage->boardSlideSpread(m_coast->output, (was + m_coast->speed) / 2.0 * seconds))
            || m_coast->speed == 0.0) m_coast.reset();
        if (!m_coast && m_effect->m_desktopStage)
            (void)m_effect->m_desktopStage->boardSlideSpread(on, m_effect->m_desktopStage->boardToRest(on, 0.0), true);
    }
    const bool still = travelDuration() <= 1;
    QList<QPointer<KWin::EffectWindow>> asks;
    for (Rise &rise : m_rises) {
        const auto found = m_drawn.constFind(rise.window.data());
        if (!rise.window || rise.window->isDeleted() || (found == m_drawn.cend() && rise.phase != Rise::Phase::Thrown)) {
            // Closed or gone from the Board: its rise goes below.
            rise.gone = true;
            continue;
        }
        if (rise.phase == Rise::Phase::Returning) {
            if (still) rise.y = rise.speed = 0.0;
            else springToward(rise.y, rise.speed, 0.0, LiftSpring, seconds);
        } else if (rise.phase == Rise::Phase::Thrown) {
            const double away = found == m_drawn.cend() ? 0.0 : placedNow(*found).height() + 4000.0;
            if (!rise.gone) rise.y += rise.speed * seconds;
            if (still || rise.y < -away || (found != m_drawn.cend() && placedNow(*found).bottom() + rise.y < 0.0)) rise.gone = true;
            const bool question = rise.window->findModal()
                || (rise.gone && rise.drew.isValid() && rise.asked.elapsed() >= QuestionWaitMs);
            if (!question && rise.asked.elapsed() < CloseWaitMs) continue;
            // It drops back from above, and comes forward to be answered.
            qInfo() << "Kadunce" << Revision << "Board card came back:" << logNameOf(rise.window)
                    << (question ? "it asked a question" : "it did not close");
            if (question) asks.append(rise.window);
            rise = Rise{rise.window, found == m_drawn.cend() ? 0.0 : -placedNow(*found).bottom(), 0.0, false, Rise::Phase::Returning, false, {}, {}};
        }
    }
    m_rises.removeIf([](const Rise &rise) {
        return !rise.window || rise.window->isDeleted()
            || (rise.gone && rise.phase != Rise::Phase::Thrown)
            || (rise.phase == Rise::Phase::Returning && std::abs(rise.y) < 1.0 && std::abs(rise.speed) < 20.0);
    });
    for (const auto &window : std::as_const(asks))
        QTimer::singleShot(0, this, [this, window] { if (window) called(window); });
    if (m_rises.isEmpty() && !m_coast) m_stirred.invalidate();
    return !m_rises.isEmpty() || m_coast;
}
}
