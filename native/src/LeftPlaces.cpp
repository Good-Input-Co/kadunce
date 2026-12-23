/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "LeftPlaces.h"

#include "Effect.h"
#include "EffectInternal.h"

#include <options.h>
#include <window.h>
#include <workspace.h>

#include <QPointer>

#include <algorithm>
#include <cmath>
#include <utility>

namespace Kadunce
{
namespace
{
constexpr double StepPx = 32.0;
// As many as step before the next begins at the spot again, a little aside.
constexpr int StepsInARow = 8;
}

void stepApart()
{
    // The lowest window of each spot, and how many stepped from it.
    QList<std::pair<KWin::Window *, int>> spots;
    const auto together = [](const KWin::Window *one, const KWin::Window *other) {
        if (one->isOnAllDesktops() || other->isOnAllDesktops()) return true;
        const auto desktops = one->desktops();
        return std::any_of(desktops.cbegin(), desktops.cend(), [other](auto *desktop) { return other->isOnDesktop(desktop); });
    };
    int stepped = 0;
    // From the lowest up: each further one stands lower and further right.
    const auto windows = KWin::workspace()->stackingOrder();
    for (KWin::Window *window : windows) {
        if (!window || window->isDeleted() || !window->isNormalWindow() || window->isInteractiveMove()
            || window->isRequestedFullScreen() || window->requestedMaximizeMode() != KWin::MaximizeRestore
            || window->requestedQuickTileMode() != KWin::QuickTileFlag::None) continue;
        const QRectF frame = window->moveResizeGeometry();
        const auto same = std::find_if(spots.begin(), spots.end(), [&](const auto &spot) {
            const QPointF at = QRectF(spot.first->moveResizeGeometry()).topLeft();
            return std::abs(at.x() - frame.x()) < 2.0 && std::abs(at.y() - frame.y()) < 2.0 && together(spot.first, window); });
        if (same == spots.end()) {
            spots.append({window, 0});
            continue;
        }
        const int at = ++same->second;
        const QPointF by((at % StepsInARow + at / StepsInARow) * StepPx, (at % StepsInARow) * StepPx);
        const QRectF room = KWin::workspace()->clientArea(KWin::PlacementArea, window);
        QRectF next = frame.translated(by);
        // One as large as the display gets smaller, so its buttons stay on it.
        const QSizeF least = QSizeF(window->minSize()).expandedTo(QSizeF(320.0, 240.0));
        if (next.right() > room.right()) next.setWidth(std::max(least.width(), room.right() - next.left()));
        if (next.bottom() > room.bottom()) next.setHeight(std::max(least.height(), room.bottom() - next.top()));
        window->moveResize(KWin::RectF(next));
        ++stepped;
    }
    if (stepped > 0) qInfo() << "Kadunce" << Revision << "steps" << stepped << "windows apart from the spot of others";
}

void forgetLeftPlaces()
{
    int kept = 0;
    const auto windows = KWin::workspace()->windows();
    QList<QPointer<KWin::Window>> all(windows.cbegin(), windows.cend());
    for (const QPointer<KWin::Window> &window : std::as_const(all)) {
        if (!window || window->isDeleted() || !window->isNormalWindow() || window->isInteractiveMove() || window->isInteractiveResize()) continue;
        const auto count = window->interactiveMoveResizeCount();
        // Taken by a hand and let go in the same moment, where it stands.
        window->performMousePressCommand(KWin::Options::MouseUnrestrictedMove, window->frameGeometry().center());
        if (window && window->isInteractiveMove()) window->endInteractiveMoveResize();
        if (window && window->interactiveMoveResizeCount() == count) ++kept;
    }
    qInfo() << "Kadunce" << Revision << "has KWin forget the places of" << all.size() << "windows with other displays;" << kept << "keep theirs";
}
}
