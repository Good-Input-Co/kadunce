/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once
// The pointer, kept above what Kadunce paints over the scene.
#include "PaintResult.h"
#include <core/output.h>
#include <core/rendertarget.h>
#include <core/renderviewport.h>
#include <main.h>
#include <scene/itemrenderer.h>
#include <scene/scene.h>
#include <scene/workspacescene.h>

namespace Kadunce
{
// The renderer that draws a view's scene. From KWin 6.8 each render device has its own; earlier KWin has one.
template<typename SceneT, typename View>
KWin::ItemRenderer *sceneRenderer(SceneT *scene, View *view)
{
    if constexpr (requires { scene->renderer(view->renderDevice()); }) return scene->renderer(view->renderDevice());
    else return scene->renderer();
}

// Draws the pointer again over what Kadunce painted after the scene, so no
// label, note or outline ever covers it. KWin draws the pointer inside the
// scene when it has no cursor plane, such as with a software cursor, and then
// anything an effect paints after the scene lands on top of it. The pointer
// is drawn again only where Kadunce painted, `overlaid` in logical pixels, and
// only when KWin composited it into this display's scene, so a pointer on its
// own hardware plane, or one nothing covered, is never doubled. False when drawing failed and painting is to stop.
inline bool paintPointerAbove(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
                       const KWin::Region &deviceRegion, KWin::LogicalOutput *screen,
                       const QList<QRectF> &overlaid, KWin::SceneView *areaView)
{
    if (overlaid.isEmpty()) return true;
    auto *scene = KWin::kwinApp() ? KWin::kwinApp()->scene() : nullptr;
    KWin::Item *pointer = scene ? scene->cursorItem() : nullptr;
    if (!screen || !pointer || !pointer->isVisible()) return true;
    const KWin::RectF bounds = pointer->mapToScene(pointer->boundingRect());
    if (bounds.isEmpty() || !QRectF(bounds).intersects(QRectF(screen->geometry()))) return true;
    KWin::Region covered;
    for (const QRectF &rect : overlaid) {
        const QRectF under = rect.intersected(QRectF(bounds));
        if (!under.isEmpty()) covered |= KWin::Region(viewport.mapToDeviceCoordinatesAligned(KWin::RectF(under)));
    }
    if (covered.isEmpty()) return true;
    // An area's own view says whether it takes the pointer; a picture without one never gains it here.
    if (areaView && !areaView->shouldRenderItem(pointer)) return true;
    KWin::SceneView *drawnIn = areaView;
    if (!drawnIn) for (KWin::RenderView *view : scene->views()) {
        auto *sceneView = qobject_cast<KWin::SceneView *>(view);
        if (!sceneView || sceneView->logicalOutput() != screen) continue;
        // On its own plane for any view of this display: not in the scene.
        if (!sceneView->shouldRenderItem(pointer)) return true;
        if (!drawnIn) drawnIn = sceneView;
    }
    if (!drawnIn) return true;
    KWin::ItemRenderer *renderer = sceneRenderer(scene, drawnIn);
    if (!renderer) return true;
    const KWin::Region region = deviceRegion & covered;
    if (region.isEmpty()) return true;
    return painted([&] {
        return renderer->renderItem(renderTarget, viewport, pointer, KWin::Scene::PAINT_SCREEN_TRANSFORMED,
            region, KWin::WindowPaintData{},
            [drawnIn](KWin::Item *item) { return !drawnIn->shouldRenderItem(item); },
            [](KWin::Item *) { return false; });
    });
}
} // namespace Kadunce
