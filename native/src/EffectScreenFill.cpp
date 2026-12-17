/* SPDX-License-Identifier: GPL-2.0-or-later */

// A window leaving maximized or full screen is drawn square until KDE's own
// animation of that change has run.
#include "EffectInternal.h"

namespace Kadunce
{

// KDE's own animation of a window leaving the maximized or full-screen state
// cross-fades the picture it had into the one it draws now, and that fade is
// painted only into the frame on screen: a copy taken of the window while it
// runs holds the old picture alone, fitted to the new size. The trim is such a
// copy, and is taken again only when the application next draws. So a window
// that has just stopped filling the screen is drawn as KWin draws it, square
// and without the keyboard's outline (also drawn from such a copy), until that
// animation has run, and then from a fresh copy.
namespace {
constexpr int ScreenFillLeaveHoldMs = 250 + 50;
}

void Effect::noteScreenFill(KWin::EffectWindow *window)
{
    const KWin::Window *client = window ? window->window() : nullptr;
    if (!client) return;
    const bool fills = client->maximizeMode() == KWin::MaximizeFull || window->isFullScreen();
    const auto seen = m_fillSeen.constFind(window);
    const bool left = seen != m_fillSeen.cend() && *seen && !fills;
    m_fillSeen.insert(window, fills);
    if (!left) return;
    m_fillLeft[window].start();
    // Trimmed again, from a fresh copy, once the animation is over.
    const int hold = motion(ScreenFillLeaveHoldMs);
    QTimer::singleShot(hold + 16, this, [this, guarded = QPointer<KWin::EffectWindow>(window)] {
        if (!guarded || guarded->isDeleted()) return;
        KWin::effects->addRepaint(guarded->expandedGeometry().toAlignedRect());
    });
}

bool Effect::leavingScreenFill(const KWin::EffectWindow *window) const
{
    const auto left = m_fillLeft.constFind(window);
    return left != m_fillLeft.cend() && left->isValid() && left->elapsed() < motion(ScreenFillLeaveHoldMs);
}

} // namespace Kadunce
