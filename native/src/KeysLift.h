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
// Room above docked keys for a window that holds no place on the Board or
// among the cards: one that fills the screen, by its maximize button or full
// screen, and a dialog. KWin's own lift is off while Kadunce runs
// (KeyboardOverlayPolicy.h), and a card's place gives way only for a card.
// One that fills ends at the keys and fills again once they are gone; a dialog
// moves up as far as it must, shorter only where there is no room for it, and
// goes back where it was. Floating keys
// take no room, so nothing moves for them.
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
    void look()
    {
        KWin::InputMethod *method = KWin::kwinApp()->inputMethod();
        KWin::Window *target = method ? method->activeWindow() : nullptr;
        if (target && (target->isDeleted() || !target->isClient() || target->isDesktop() || target->isDock()
                || target->isPopupWindow())) target = nullptr;
        const std::optional<double> top = target && keysTop ? keysTop(target) : std::nullopt;
        if (m_lifted && (!top || m_lifted != target)) giveBack();
        // A card is followed too: it can fill the screen while the keys are up.
        follow(top ? target : nullptr);
        if (!top || target->isInteractiveMove() || target->isInteractiveResize()
            || !(fills(target) || target->isDialog() || target->isTransient())
            || (sizesItself && sizesItself(target))) return;
        // What was asked for, since an application may answer with another size.
        const KWin::RectF now = target->moveResizeGeometry();
        if (now.bottom() <= *top) return;
        const bool filling = fills(target);
        if (m_lifted != target || m_filled != filling) {
            m_lifted = target;
            m_filled = filling;
            m_was = now;
        }
        const double ceiling = target->isRequestedFullScreen() ? target->output()->geometryF().top() : workArea(target->output()).top();
        const double least = std::max(1.0, target->minSize().height());
        const double room = std::max(*top - ceiling, least);
        const double height = filling ? room : std::min(now.height(), room);
        double y = filling ? ceiling : std::max(ceiling, *top - height);
        if (y + height > *top) {
            // It can't be that short: the line typed on is what stays in view.
            const KWin::RectF line = method->cursorRectangle();
            const double foot = line.height() > 0.0 ? line.bottom() - target->frameGeometry().top() : height;
            y -= std::clamp(y + foot - *top, 0.0, y + height - *top);
        }
        m_lift = KWin::RectF(now.left(), y, now.width(), height);
        if (m_lift == now) return;
        qInfo() << "Kadunce makes room for the keys under" << logNameOf(target->effectWindow()) << "from" << now << "to" << m_lift;
        target->moveResize(m_lift);
    }
    void giveBack()
    {
        KWin::Window *window = m_lifted;
        m_lifted.clear();
        follow(nullptr);
        if (!window || window->isDeleted()) return;
        // Filling no longer, or moved since: whoever did that placed it.
        if (fills(window) != m_filled || window->moveResizeGeometry() != m_lift) return;
        const KWin::RectF back = !m_filled ? m_was
            : window->isRequestedFullScreen() ? KWin::RectF(window->output()->geometryF())
            : window->requestedMaximizeMode() == KWin::MaximizeFull ? workArea(window->output())
            : KWin::RectF(m_was.left(), workArea(window->output()).top(), m_was.width(), workArea(window->output()).height());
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
    KWin::RectF m_was;
    KWin::RectF m_lift;
    bool m_filled = false;
};
} // namespace Kadunce
