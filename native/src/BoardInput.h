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
    // A window carried by its title bar onto the Board's map: the hand
    // moves, then lets go (true) or Escape puts it back (false).
    bool carrying = false;
    std::function<void(QPointF)> carryMove;
    std::function<void(bool)> carryEnd;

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

    // While carrying, the hand's motion is the Board's, so the title bar does
    // not start a move again; its lift still reaches the window that took the
    // press, so nothing is left held.
    bool pointerMotion(KWin::PointerMotionEvent *event) override
    {
        if (!carrying) return false;
        if (carryMove) carryMove(event->position);
        return true;
    }
    bool pointerButton(KWin::PointerButtonEvent *event) override
    {
        if (!carrying || m_touch) return false;
        if (event->button == Qt::LeftButton && event->state == KWin::PointerButtonState::Released) finish(true);
        return false;
    }
    bool touchMotion(KWin::TouchMotionEvent *event) override
    {
        if (!carrying || event->id < 0) return false;
        m_touch = true;
        if (carryMove) carryMove(event->pos);
        return true;
    }
    bool touchUp(KWin::TouchUpEvent *event) override
    {
        if (carrying && event->id >= 0) finish(true);
        return false;
    }
    bool keyboardKey(KWin::KeyboardKeyEvent *event) override
    {
        if (!carrying || event->key != Qt::Key_Escape) return false;
        if (event->state == KWin::KeyboardKeyState::Pressed) finish(false);
        return true;
    }

private:
    void finish(bool commit)
    {
        carrying = false;
        m_touch = false;
        if (carryEnd) carryEnd(commit);
    }
    bool m_touch = false;
    double m_turned = 0.0;
};
}
