/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// The icon a dock carries (docs/REQUESTS.md): a small window of the dock's
// own, known by its title, that goes with the hand while an application is
// carried. The glass over the place it aims at lies under it. It is in no
// one's row, and Escape puts it back.
#include "BoardStage.h"
#include "EffectInternal.h"

namespace Kadunce
{
bool Effect::isCarriedIcon(const KWin::EffectWindow *window)
{
    return window && window->isTooltip() && !window->isDeleted() && window->caption() == QLatin1String("Shuffle carried icon");
}

bool Effect::cancelCarriedIcon()
{
    const auto stack = KWin::effects->stackingOrder();
    if (std::none_of(stack.cbegin(), stack.cend(), [](const KWin::EffectWindow *window) { return isCarriedIcon(window); })) return false;
    // The aim goes at once; the dock takes its icon home on being told.
    if (m_board) (void)m_board->escapeAsked();
    qInfo() << "Kadunce" << Revision << "Escape: the dock's icon goes home";
    Q_EMIT carryCancelled();
    return true;
}

QList<double> Effect::placementAim()
{
    if (!callerMayDrive()) return {};
    const auto board = m_board ? m_board->askedPlace() : std::nullopt;
    if (!board && !m_placementPreview) return {};
    const QRectF place = board ? *board : QRectF(*m_placementPreview);
    return {place.x(), place.y(), place.width(), place.height()};
}

void Effect::drawPlacementPreview(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
                                  const KWin::Region &deviceRegion, KWin::LogicalOutput *screen)
{
    if (m_destinationShader && m_placementPreview && m_placementPreviewOutput == screen)
        drawDestinationOutline(renderTarget, viewport, deviceRegion, screen, QRectF(*m_placementPreview));
}

void Effect::layPlaceUnderIcon(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
                               const KWin::EffectWindow *window)
{
    // Drawn once a frame on each display, here or over the scene (paintOverScene).
    KWin::LogicalOutput *screen = m_paintingOutput;
    if (!screen || m_previewDesktop || m_placementDrawnOn == screen || !isCarriedIcon(window)) return;
    m_placementDrawnOn = screen;
    if (std::exchange(m_placeMapDrawnOn, screen) != screen) drawPlaceMap(renderTarget, viewport, m_paintingRegion, screen);
    drawPlacementPreview(renderTarget, viewport, m_paintingRegion, screen);
    if (m_board) m_board->drawMarks(renderTarget, viewport, m_paintingRegion, screen);
}
} // namespace Kadunce
