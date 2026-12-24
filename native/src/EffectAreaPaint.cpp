/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// Pictures and recordings of an area: each display in it painted as its own.
#include "EffectInternal.h"

namespace Kadunce
{

// One display's part of an area, painted: its stage, its clip and what has
// been drawn on it this frame are the effect's own for as long as this lives.
class Effect::AreaPaint::Painting
{
public:
    Painting(Effect *effect, Part &part, const KWin::RenderViewport &viewport, const KWin::Region &deviceRegion)
        : m_effect(effect)
        , m_part(part)
        , m_scope(effect, effect->m_currentSession,
                  effect->isCardDisplay(part.output) ? effect->stageKeyFor(part.output) : effect->m_scopedKey)
        // Rounded, so two displays side by side share an edge and never a pixel.
        , m_region(deviceRegion & KWin::Region(viewport.mapToDeviceCoordinates(
              KWin::RectF(part.output->geometryF())).rounded()))
    {
        effect->m_paintingOutput = part.output;
        effect->m_paintingRegion = m_region;
        swapDrawn();
    }
    ~Painting()
    {
        swapDrawn();
        m_effect->m_paintingOutput = nullptr;
    }
    Painting(const Painting &) = delete;
    Painting &operator=(const Painting &) = delete;

    [[nodiscard]] const KWin::Region &region() const { return m_region; }

private:
    void swapDrawn()
    {
        std::swap(m_effect->m_heldBoxDrawnOn, m_part.heldBoxDrawnOn);
        std::swap(m_effect->m_placeMapDrawnOn, m_part.placeMapDrawnOn);
        std::swap(m_effect->m_placementDrawnOn, m_part.placementDrawnOn);
        std::swap(m_effect->m_settingsFrostDrawnOn, m_part.settingsFrostDrawnOn);
        std::swap(m_effect->m_signInGlassDrawnOn, m_part.signInGlassDrawnOn);
        std::swap(m_effect->m_stackHoldCentre, m_part.stackHoldCentre);
    }

    Effect *m_effect;
    Part &m_part;
    SessionScope m_scope;
    KWin::Region m_region;
};

std::unique_ptr<Effect::AreaPaint> Effect::AreaPaint::of(const KWin::ScreenPrePaintData &data)
{
    if (!data.view || !data.screen) return nullptr;
    // A display's own view is snapped to its pixels, so it may stand a
    // fraction of a point off the display's geometry.
    const QRectF shown(data.view->viewport());
    const QRectF display(data.screen->geometryF());
    if (std::abs(shown.left() - display.left()) < 1.0 && std::abs(shown.top() - display.top()) < 1.0
        && std::abs(shown.right() - display.right()) < 1.0 && std::abs(shown.bottom() - display.bottom()) < 1.0)
        return nullptr;
    auto area = std::make_unique<AreaPaint>();
    area->view = qobject_cast<KWin::SceneView *>(data.view);
    for (KWin::LogicalOutput *output : KWin::effects->screens())
        if (QRectF(output->geometryF()).intersects(shown)) area->parts.append(Part{output});
    return area;
}

bool Effect::AreaPaint::paintScreen(Effect *effect, const KWin::RenderTarget &renderTarget,
    const KWin::RenderViewport &viewport, int mask, const KWin::Region &deviceRegion, KWin::LogicalOutput *screen)
{
    // What a display's own frames keep for its next one is not an area's to change.
    const auto kept = qScopeGuard([effect, frost = effect->m_frostDrawn, detach = effect->m_detachShownOn] {
        effect->m_frostDrawn = frost;
        effect->m_detachShownOn = detach;
    });
    effect->m_paintingOutput = nullptr;
    if (!painted([&] { return KWin::effects->paintScreen(renderTarget, viewport, mask, deviceRegion, screen); }))
        return false;
    for (Part &part : parts) {
        const Painting painting(effect, part, viewport, deviceRegion);
        if (!effect->paintOverScene(renderTarget, viewport, painting.region(), part.output)) return false;
    }
    return true;
}

bool Effect::AreaPaint::paintWindow(Effect *effect, const KWin::RenderTarget &renderTarget,
    const KWin::RenderViewport &viewport, KWin::EffectWindow *window, int mask,
    const KWin::Region &deviceRegion, const KWin::WindowPaintData &data)
{
    for (Part &part : parts) {
        const Painting painting(effect, part, viewport, deviceRegion);
        if (painting.region().isEmpty()) continue;
        KWin::WindowPaintData own = data;
        if (!painted([&] { return effect->paintWindow(renderTarget, viewport, window, mask, painting.region(), own); }))
            return false;
    }
    return true;
}
} // namespace Kadunce
