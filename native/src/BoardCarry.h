/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "DesktopStageController.h"

#include <QPointF>
#include <QPointer>
#include <QString>
#include <QTimer>

namespace Kadunce
{
// A Board window carried by its title bar onto the Board's place map
// (BoardCarry.cpp): KWin's own move is ended at once, the window follows the
// hand, and the card under it shows its five places. Letting go does it.
struct BoardCarry {
    QPointer<KWin::EffectWindow> window;
    QString output;
    // Where the view stood when it was taken up.
    double offset = 0.0;
    QPointF contact;
    QPointF now;
    // Where it was drawn when taken up; it follows the hand from there.
    QRectF lifted;
    DesktopStageController::BoardAim aim;
    // Held near the display's left or right edge, the view pages that way.
    QTimer edge;
    int edgeDirection = 0;
    // Lifted in Spread, by any part of its card.
    bool fromSpread = false;
};
}
