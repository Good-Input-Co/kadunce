/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <input.h>
#include <input_event.h>

#include <QPointF>

#include <cmath>
#include <functional>

namespace Kadunce
{
// The Board's own pointer input, ahead of windows: Meta with the wheel over a
// Board display pages it a screenful at a time. A plain or Ctrl wheel stays
// the app's. Passive while no display has its Board on.
class BoardInput final : public KWin::InputEventFilter
{
public:
    // Whether `at` is on a display whose Board is on.
    std::function<bool(QPointF)> onBoard;
    // One screenful: +1 next, -1 previous. Returns whether it was taken.
    std::function<bool(QPointF, int)> page;

    BoardInput()
        : InputEventFilter(KWin::InputFilterOrder::ScreenEdge)
    {
        KWin::input()->installInputEventFilter(this);
    }
    ~BoardInput() override
    {
        if (KWin::input()) KWin::input()->uninstallInputEventFilter(this);
    }

    bool pointerAxis(KWin::PointerAxisEvent *event) override
    {
        const Qt::KeyboardModifiers held = event->modifiers & (Qt::MetaModifier | Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier);
        if (held != Qt::MetaModifier || event->orientation != Qt::Vertical) {
            m_turned = 0.0;
            return false;
        }
        if (!onBoard || !onBoard(event->position)) return false;
        // A notch is 120; a touchpad's fine steps add up to one.
        m_turned += event->deltaV120 != 0 ? event->deltaV120 / 120.0 : event->delta / 15.0;
        if (std::abs(m_turned) < 1.0) return true;
        const int direction = m_turned > 0.0 ? 1 : -1;
        m_turned = 0.0;
        if (page) (void)page(event->position, direction);
        return true;
    }

private:
    double m_turned = 0.0;
};
}
