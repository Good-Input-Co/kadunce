/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// Drawing the windows minimized off a Board in its Spread, dimmed as a
// sleeping card is (CARD-LIFECYCLE.md § Sleeping). KWin draws no minimized
// window by itself: each is held drawn while Spread shows it.
#include "BoardStage.h"
#include "CardTuning.h"
#include "EffectInternal.h"

#include <core/output.h>
#include <effect/effecthandler.h>
#include <window.h>

namespace Kadunce
{
QList<KWin::EffectWindow *> BoardStage::asleepOn(const KWin::LogicalOutput *output) const
{
    QList<KWin::EffectWindow *> asleep;
    for (KWin::EffectWindow *window : KWin::effects->stackingOrder()) {
        if (!window || window->isDeleted() || !window->window() || !window->isMinimized() || !window->isOnCurrentDesktop()
            || window->window()->moveResizeOutput() != output || !m_effect->isApplicationWindow(window) || Effect::isDependentWindow(window)) continue;
        asleep.append(window);
    }
    return asleep;
}

void BoardStage::keepAsleep(const QString &output, const QList<BoardDrawn> &asleep, double pulled)
{
    const auto shown = [&](const KWin::EffectWindow *window) {
        return std::any_of(asleep.cbegin(), asleep.cend(), [window](const BoardDrawn &next) { return next.window == window; });
    };
    m_drawn.removeIf([&](const auto &entry) { return entry->asleep && entry->output == output && !shown(entry.key()); });
    for (const BoardDrawn &next : asleep) {
        KWin::EffectWindow *window = next.window;
        auto found = m_drawn.find(window);
        if (found == m_drawn.end() || !found->asleep) {
            Drawn entry;
            entry.window = window;
            entry.output = output;
            entry.from = entry.to = next.screen;
            entry.asleep = std::make_shared<KWin::EffectWindowVisibleRef>(window, KWin::EffectWindow::PAINT_DISABLED_BY_MINIMIZE);
            // Under a finger it comes in as far as Spread has opened.
            if (pulled >= 1.0) entry.cameIn.start();
            found = m_drawn.insert(window, entry);
            watch(window);
        }
        found->pulled = pulled;
    }
}

double BoardStage::asleepShown(const Drawn &drawn) const
{
    const double in = drawn.cameIn.isValid() ? std::min(1.0, double(drawn.cameIn.elapsed()) / std::max(1, travelDuration())) : 1.0;
    const std::optional<bool> chosen = cardTuning().sleepingDimmed;
    const bool dimmed = chosen ? *chosen : !m_effect->contextLineClaimed(KWin::effects->findScreen(drawn.output));
    return in * drawn.pulled * (dimmed ? Effect::SleepingCardOpacity : 1.0);
}

bool BoardStage::asleepComesIn() const
{
    return std::any_of(m_drawn.cbegin(), m_drawn.cend(), [](const Drawn &drawn) {
        return drawn.asleep && drawn.cameIn.isValid() && drawn.cameIn.elapsed() < travelDuration();
    });
}

void BoardStage::dropAsleep(KWin::EffectWindow *window)
{
    // Before KWin frees it: what holds it drawn names it.
    const auto found = m_drawn.constFind(window);
    if (found == m_drawn.cend() || !found->asleep) return;
    const QString output = found->output;
    m_drawn.erase(found);
    QTimer::singleShot(0, this, [this, output] {
        if (m_effect->m_desktopStage && m_effect->m_desktopStage->boardSpread(output)) m_effect->m_desktopStage->boardPlaceAll(output, true);
    });
}
}
