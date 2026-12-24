/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// A Board window given back to the Plasma desktop, by the keys or let go at
// the display's bottom edge: it floats over the Board, which does not gather
// it again until its title bar is taken and let go somewhere else, or it is
// minimized and woken.
#include "BoardCarry.h"
#include "BoardInput.h"
#include "BoardStage.h"

#include "DesktopStageController.h"
#include "EffectInternal.h"

#include <core/output.h>
#include <effect/effecthandler.h>
#include <input.h>
#include <touch_input.h>
#include <window.h>

namespace Kadunce
{
namespace
{
// As near the bottom edge as a layout's pane is let go (CARD-LIFECYCLE.md §10).
constexpr double BottomReach = 24.0;

bool atBottom(const KWin::LogicalOutput *output, QPointF at)
{
    return output && QRectF(output->geometry()).contains(at) && at.y() >= double(output->geometry().bottom()) - BottomReach;
}
}

bool BoardStage::isLoose(const KWin::EffectWindow *window) const
{
    if (!window || !window->window() || !m_effect->m_desktopStage) return false;
    const auto *output = window->window()->moveResizeOutput();
    return output && isOn(output) && std::any_of(m_loose.cbegin(), m_loose.cend(), [&](const Loose &loose) {
        return loose.window == window;
    }) && m_effect->m_desktopStage->boardHolding(window).isEmpty();
}

bool BoardStage::staysLoose(KWin::EffectWindow *window)
{
    if (!isLoose(window)) return false;
    auto loose = std::find_if(m_loose.begin(), m_loose.end(), [&](const Loose &one) { return one.window == window; });
    if (!std::exchange(loose->taken, false) || atBottom(window->window()->moveResizeOutput(), loose->letGo)) return true;
    m_loose.erase(loose);
    return false;
}

void BoardStage::looseTaken(KWin::EffectWindow *window)
{
    if (!isLoose(window)) return;
    const auto *touch = KWin::input() ? KWin::input()->touch() : nullptr;
    const bool touched = touch && touch->touchPointCount() > 0;
    for (Loose &loose : m_loose)
        if (loose.window == window) loose.taken = true;
    connect(window, &KWin::EffectWindow::windowFinishUserMovedResized, this, [this, touched](KWin::EffectWindow *moved) {
        for (Loose &loose : m_loose)
            if (loose.window == moved) loose.letGo = touched && KWin::input()->touch() ? KWin::input()->touch()->position() : KWin::effects->cursorPos();
        gatherSoon();
    }, Qt::SingleShotConnection);
}

QRectF BoardStage::looseBox(const KWin::EffectWindow *window, KWin::LogicalOutput *output, QPointF at) const
{
    // Its own size, as it was before the Board, under the hand and above the dock.
    const QRectF area = m_effect->nativeLandingAreaForOutput(output);
    QSizeF size = m_effect->m_desktopStage->boardSizeBefore(window);
    if (size.isEmpty()) size = QRectF(window->frameGeometry()).size();
    size.setWidth(std::clamp(size.width(), 200.0, std::max(200.0, area.width() * .8)));
    size.setHeight(std::clamp(size.height(), 150.0, std::max(150.0, area.height() * .8)));
    QRectF box(QPointF(at.x() - size.width() / 2, area.bottom() - 10.0 - size.height()), size);
    box.moveLeft(std::clamp(box.left(), area.left(), area.right() - box.width()));
    return box;
}

bool BoardStage::aimsAtDesktop()
{
    auto *output = m_carry->fromSpread || m_carry->asked ? nullptr : KWin::effects->findScreen(m_carry->output);
    if (!m_carry->window || !atBottom(output, m_carry->now)) return false;
    m_carry->restsOn = Board::NoWindow;
    m_carry->rest.stop();
    DesktopStageController::BoardAim aim;
    aim.kind = DesktopStageController::BoardAim::Kind::Desktop;
    aim.named = looseBox(m_carry->window, output, m_carry->now);
    m_carry->light.named(m_carry->aim, aim, m_carry->now);
    m_carry->aim = aim;
    if (!m_frames.isActive()) m_frames.start();
    aimRooms(m_carry->output, {});
    repaint(Repaint::Tick);
    return true;
}

std::optional<QRectF> BoardStage::desktopAimOn(const KWin::LogicalOutput *output) const
{
    if (!m_carry || !output || output->name() != m_carry->output || m_carry->aim.kind != DesktopStageController::BoardAim::Kind::Desktop
        || m_carry->light.shows() <= 0.0F) return std::nullopt;
    return m_carry->aim.named;
}

bool BoardStage::giveToDesktop(KWin::EffectWindow *window, std::optional<QPointF> at)
{
    auto *layouts = m_effect->m_desktopStage;
    const QString key = layouts && window && window->window() ? layouts->boardHolding(window) : QString();
    KWin::LogicalOutput *output = key.isEmpty() ? nullptr : KWin::effects->findScreen(key);
    if (!output) return false;
    const QPointer<KWin::EffectWindow> guarded = window;
    const QRectF area = m_effect->nativeLandingAreaForOutput(output);
    const QRectF box = looseBox(window, output, at.value_or(area.center()));
    Effect::SessionScope scope(m_effect, m_effect->m_scopedSession, m_effect->stageKeyOf(window));
    m_loose.removeIf([&](const Loose &loose) { return !loose.window || loose.window == window; });
    m_loose.append(Loose{window, false, {}});
    // Woken again, it is a window like any other.
    connect(window->window(), &KWin::Window::minimizedChanged, this, [this, guarded] {
        m_loose.removeIf([&](const Loose &loose) { return !loose.window || loose.window == guarded; });
    }, Qt::SingleShotConnection);
    (void)layouts->boardCloseSpread(key);
    layouts->releaseWindow(window);
    if (!guarded || guarded->isDeleted() || !guarded->window()) return true;
    KWin::Window *client = guarded->window();
    if (client->isFullScreen()) client->setFullScreen(false);
    if (client->maximizeMode() != KWin::MaximizeRestore) client->maximize(KWin::MaximizeRestore);
    // By the keys it keeps the place it had before the Board, where it fits.
    const QRectF own(client->moveResizeGeometry());
    const bool stands = !at && area.contains(own) && own.width() < area.width() * .95 && own.height() < area.height() * .95;
    if (!stands) client->moveResize(KWin::RectF(at ? box : box.translated(area.center() - box.center())));
    qInfo() << "Kadunce" << Revision << "Board on" << key << "gave" << logNameOf(guarded) << "to the desktop";
    // After the Board has settled on what it shows next.
    QTimer::singleShot(0, this, [guarded] {
        if (guarded && !guarded->isDeleted() && !guarded->isMinimized()) KWin::effects->activateWindow(guarded);
    });
    m_effect->observeCardOwnership();
    Q_EMIT m_effect->workspaceContextChanged();
    return true;
}
}
