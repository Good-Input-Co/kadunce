/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// The title bar of a Board's Stack held still: the Stack's title bars show, as
// they do over a layout's pane (EffectStacks.cpp). Drawn up or with a turn of
// the wheel its card passes those behind it, and goes in where it is let go.
#include "BoardCarry.h"
#include "BoardInput.h"
#include "BoardStage.h"

#include "DesktopStageController.h"
#include "EffectInternal.h"

namespace Kadunce
{
namespace
{
// KWin begins the move once the title bar was held or drawn a little; still
// this long after, it is held.
constexpr int StillMs = 200;
}

void BoardStage::armLadder()
{
    if (!m_carry || !m_carry->window || m_effect->m_desktopStage->boardBehind(m_carry->window).isEmpty()) return;
    m_carry->ladder = BoardCarry::Ladder::Armed;
    m_carry->hold.setSingleShot(true);
    m_carry->hold.setInterval(StillMs);
    connect(&m_carry->hold, &QTimer::timeout, this, [this] {
        if (m_carry && m_carry->ladder == BoardCarry::Ladder::Armed) showLadder(true);
    });
    m_carry->hold.start();
}

void BoardStage::showLadder(bool still)
{
    // Whatever the carry aimed at before the hold was told is withdrawn.
    m_carry->hold.stop();
    m_carry->rest.stop();
    m_carry->edge.stop();
    m_carry->edgeDirection = 0;
    m_carry->restsOn = Board::NoWindow;
    m_carry->aim = {};
    aimRooms(QString(), {});
    m_carry->ladder = still ? BoardCarry::Ladder::Still : BoardCarry::Ladder::Moves;
    m_carry->ladderFrom = m_carry->now;
    m_carry->travel = {};
    m_effect->endStackScrub();
    m_effect->m_stackScrubPane = m_carry->window;
    m_effect->m_stackScrub.begin(int(m_effect->m_desktopStage->boardBehind(m_carry->window).size()) + 1, 0, 0.0);
    if (auto *screen = m_carry->byFinger ? m_carry->window->screen() : nullptr)
        m_effect->m_stackScrub.step = stackScrubStepWithin(m_carry->ladderFrom.y() - screen->geometry().top(), m_effect->m_stackScrub.size);
    m_effect->refreshStackScrubShown();
    qInfo() << "Kadunce" << Revision << "Board on" << m_carry->output << "shows the Stack of" << logNameOf(m_carry->window)
            << "of" << m_effect->m_stackScrub.size;
    KWin::effects->addRepaintFull();
}

bool BoardStage::ladderShown() const
{
    return m_carry && (m_carry->ladder == BoardCarry::Ladder::Still || m_carry->ladder == BoardCarry::Ladder::Moves);
}

bool BoardStage::ladderHolds() const
{
    // A card closed meanwhile leaves nothing to order.
    return m_carry->window && !m_carry->window->isDeleted()
        && int(m_effect->m_desktopStage->boardBehind(m_carry->window).size()) + 1 == m_effect->m_stackScrub.size;
}

bool BoardStage::ladderFollows(QPointF at)
{
    if (!m_carry || m_carry->ladder == BoardCarry::Ladder::None) return false;
    if (m_carry->ladder == BoardCarry::Ladder::Armed) {
        if (QLineF(m_carry->contact, at).length() >= StackScrubSlop) {
            m_carry->ladder = BoardCarry::Ladder::None;
            m_carry->hold.stop();
        }
        return false;
    }
    if (!ladderHolds()) {
        foldLadder();
        return false;
    }
    // At the screen's edge the pointer stops; the hand's own travel counts on.
    const double down = at.y() - m_carry->ladderFrom.y();
    const QPointF gone(at.x() - m_carry->ladderFrom.x(), down > 0.0 ? down : std::min(down, m_carry->travel.y()));
    if (m_carry->ladder == BoardCarry::Ladder::Still) {
        switch (stackScrubStart(gone.x(), gone.y(), StackScrubHoldMs)) {
        case StackScrubStart::Undecided: return true;
        case StackScrubStart::Carry: foldLadder(); return false;
        case StackScrubStart::Scrub: m_carry->ladder = BoardCarry::Ladder::Moves;
        }
    }
    m_effect->m_stackScrub.follow(gone.y());
    m_effect->refreshStackScrubShown();
    KWin::effects->addRepaintFull();
    return true;
}

bool BoardStage::ladderTurns(double turned)
{
    if (!m_carry || m_carry->ladder == BoardCarry::Ladder::None) return false;
    if (!ladderShown()) showLadder(false);
    if (!ladderHolds()) {
        foldLadder();
        return true;
    }
    m_carry->ladder = BoardCarry::Ladder::Moves;
    m_carry->turned -= turned;
    const int notches = int(m_carry->turned);
    m_carry->turned -= notches;
    m_effect->m_stackScrub.wheel(notches, std::min(0.0, m_carry->travel.y()));
    m_effect->refreshStackScrubShown();
    KWin::effects->addRepaintFull();
    return true;
}

void BoardStage::foldLadder()
{
    m_carry->ladder = BoardCarry::Ladder::None;
    m_effect->endStackScrub();
}

bool BoardStage::ladderLetGo(bool commit)
{
    if (!ladderShown()) return false;
    const QPointer<KWin::EffectWindow> pane = m_carry->window;
    const int place = ladderHolds() ? m_effect->m_stackScrub.place : 0;
    foldLadder();
    // The card never left its place.
    m_carry->now = m_carry->contact;
    carryEnd(false);
    if (!commit || place <= 0 || !pane || pane->isDeleted()) return true;
    const QList<KWin::EffectWindow *> behind = m_effect->m_desktopStage->boardBehind(pane);
    if (!behind.isEmpty()) (void)m_effect->m_desktopStage->boardOrderStack(pane, stackScrubOrder(pane.data(), behind, place));
    return true;
}
}
