// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "LogName.h"

#include <core/output.h>
#include <effect/effectwindow.h>
#include <inputmethod.h>
#include <main.h>
#include <window.h>
#include <workspace.h>

#include <QDebug>
#include <QObject>
#include <QPointer>
#include <QTimer>

#include <algorithm>
#include <functional>
#include <optional>

namespace Kadunce
{
// Room above docked keys for a window that fills the screen, by its maximize
// button or full screen. It holds no place on the Board or among the cards, so
// no place gives way for it, and KWin's own lift is off while Kadunce runs
// (KeyboardOverlayPolicy.h). It ends at the keys and fills again once they are
// gone, whether they type into it or into a dialog of its own, which goes where
// its application does (BoardDialogs.cpp). Floating keys take no room, so
// nothing moves for them.
class KeysLift final : public QObject
{
public:
    // Where docked keys begin while they type into this window.
    std::function<std::optional<double>(KWin::Window *)> keysTop;
    // The work area with what a panel lent the keys left out.
    std::function<KWin::RectF(KWin::LogicalOutput *)> workArea;
    // Its size is its own, as a game's is.
    std::function<bool(KWin::Window *)> sizesItself;

    explicit KeysLift(QObject *parent = nullptr)
        : QObject(parent)
    {
        // Asked for once the keys rest, as the Board's cards are.
        constexpr int KeysRestMs = 90;
        m_rest.setSingleShot(true);
        m_rest.setInterval(KeysRestMs);
        connect(&m_rest, &QTimer::timeout, this, [this] { look(); });
    }
    ~KeysLift() override { giveBack(); }

    void lookSoon() { m_rest.start(); }

private:
    static bool fills(const KWin::Window *window)
    {
        return window->isRequestedFullScreen() || (window->requestedMaximizeMode() & KWin::MaximizeVertical);
    }
    // The window typed into, or the application whose dialog that is.
    static KWin::Window *typedInto()
    {
        const KWin::InputMethod *method = KWin::kwinApp()->inputMethod();
        KWin::Window *window = method ? method->activeWindow() : nullptr;
        for (int steps = 0; window && !fills(window) && window->transientFor() && steps < 8; ++steps) window = window->transientFor();
        return window && !window->isDeleted() && window->isClient() && !window->isDesktop() && !window->isDock() ? window : nullptr;
    }
    void look()
    {
        KWin::Window *target = typedInto();
        const std::optional<double> top = target && keysTop ? keysTop(target) : std::nullopt;
        if (m_lifted && (!top || m_lifted != target)) giveBack();
        // Keys on their way out still count until they are gone, and nothing
        // says when that is.
        if (top && !KWin::kwinApp()->inputMethod()->isVisible()) lookSoon();
        // A card is followed too: it can fill the screen while the keys are up.
        follow(top ? target : nullptr);
        if (!top || !fills(target) || target->isInteractiveMove() || target->isInteractiveResize()
            || (sizesItself && sizesItself(target))) return;
        // What was asked for, since an application may answer with another size.
        const KWin::RectF now = target->moveResizeGeometry();
        if (now.bottom() <= *top) return;
        const double ceiling = areaOf(target).top();
        const double height = std::max(*top - ceiling, std::max(1.0, target->minSize().height()));
        double y = ceiling;
        if (y + height > *top) {
            // It can't be that short: the line typed on is what stays in view.
            const KWin::RectF line = KWin::kwinApp()->inputMethod()->cursorRectangle();
            const double foot = line.height() > 0.0 ? line.bottom() - target->frameGeometry().top() : height;
            y -= std::clamp(y + foot - *top, 0.0, y + height - *top);
        }
        const KWin::RectF room(now.left(), y, now.width(), height);
        if (room == now) return;
        m_lifted = target;
        qInfo() << "Kadunce makes room for the keys under" << logNameOf(target->effectWindow()) << "from" << now << "to" << room;
        target->moveResize(room);
        // An application that takes only whole lines rounds what it is asked.
        m_room = target->moveResizeGeometry();
    }
    KWin::RectF areaOf(KWin::Window *window) const
    {
        return window->isRequestedFullScreen() ? KWin::RectF(window->output()->geometryF()) : workArea(window->output());
    }
    void giveBack()
    {
        KWin::Window *window = m_lifted;
        m_lifted.clear();
        follow(nullptr);
        // Filling no longer, or moved since: whoever did that placed it.
        if (!window || window->isDeleted() || !fills(window) || window->moveResizeGeometry() != m_room) return;
        KWin::RectF back = areaOf(window);
        if (!window->isRequestedFullScreen() && window->requestedMaximizeMode() != KWin::MaximizeFull) {
            // Only as tall as the screen, it keeps its own width.
            back.setLeft(m_room.left());
            back.setWidth(m_room.width());
        }
        qInfo() << "Kadunce gives the room of the keys back to" << logNameOf(window->effectWindow()) << "at" << back;
        window->moveResize(back);
    }
    // KWin lays a filling window out again whenever a panel comes or goes.
    void follow(KWin::Window *window)
    {
        if (m_followed == window) return;
        disconnect(m_moves);
        m_followed = window;
        if (window) m_moves = connect(window, &KWin::Window::frameGeometryChanged, this, [this] { lookSoon(); });
    }

    QTimer m_rest;
    QPointer<KWin::Window> m_lifted;
    QPointer<KWin::Window> m_followed;
    QMetaObject::Connection m_moves;
    KWin::RectF m_room;
};
} // namespace Kadunce
