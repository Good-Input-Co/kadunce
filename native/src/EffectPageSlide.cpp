/* SPDX-License-Identifier: GPL-2.0-or-later */

// Paging between a Single pair and the card beside it slides, as paging
// between two cards does: what was shown leaves by the side the row steps
// away from, and what is chosen comes in from the other, one display's
// width and a gutter apart. Nothing else of the row is drawn meanwhile, so
// the pass through Spread that the change makes is never seen.
#include "EffectInternal.h"
#include "ActiveSlide.h"
#include <algorithm>

namespace Kadunce
{

void Effect::startPageSlide(int side)
{
    m_pageSlide.reset();
    KWin::LogicalOutput *tablet = tabletOutput();
    if (!tablet || side == 0 || motion(ActiveSlideDuration) <= 1) {
        qInfo() << "Kadunce" << Revision << "pages without a slide:" << (!tablet ? "no tablet" : side == 0 ? "no side" : "motion is off");
        return;
    }
    PageSlide slide;
    slide.output = tablet;
    slide.side = side > 0 ? 1 : -1;
    QList<KWin::EffectWindow *> shown = m_desktopStage->panesOn(tablet);
    if (shown.isEmpty() && selectedWindow()) shown.append(selectedWindow());
    for (KWin::EffectWindow *window : shown) {
        if (!window || window->isDeleted()) continue;
        slide.leaving.append(window);
        slide.keep.emplace_back(window, KWin::EffectWindow::PAINT_DISABLED
            | KWin::EffectWindow::PAINT_DISABLED_BY_MINIMIZE | KWin::EffectWindow::PAINT_DISABLED_BY_DESKTOP);
    }
    if (slide.leaving.isEmpty()) return;
    slide.clock.start();
    qInfo() << "Kadunce" << Revision << "pages" << (slide.side < 0 ? "left" : "right") << "with a slide;"
            << slide.leaving.size() << "windows leave";
    m_pageSlide.emplace(std::move(slide));
    KWin::effects->addRepaintFull();
}

bool Effect::stepPageSlide()
{
    if (!m_pageSlide) return false;
    if (!m_pageSlide->output || m_pageSlide->clock.elapsed() >= motion(ActiveSlideDuration)) {
        m_pageSlide.reset();
        KWin::effects->addRepaintFull();
        return false;
    }
    return true;
}

bool Effect::pageSlideShows(KWin::EffectWindow *window) const
{
    if (!m_pageSlide || !window) return false;
    return m_pageSlide->leaving.contains(window) || window == selectedWindow()
        || (m_pageSlide->output && m_desktopStage->panesOn(m_pageSlide->output.data()).contains(window));
}

std::optional<bool> Effect::paintPageSlide(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
    KWin::EffectWindow *window, int mask, const KWin::Region &deviceRegion, KWin::WindowPaintData &data)
{
    if (!m_pageSlide || !window || !m_paintingOutput || m_paintingOutput != m_pageSlide->output) return std::nullopt;
    const bool card = m_cardStage->liveCardIndex(window) >= 0 || m_desktopStage->managesWindow(window);
    const bool leaving = m_pageSlide->leaving.contains(window);
    if (!card && !leaving) return std::nullopt;
    if (!leaving && !pageSlideShows(window)) return true;
    if (!m_pageSlide->traced.contains(window)) {
        m_pageSlide->traced.append(window);
        qInfo() << "Kadunce" << Revision << "slide draws" << logNameOf(window) << (leaving ? "leaving" : "arriving")
                << "at" << m_pageSlide->clock.elapsed() << "ms of" << motion(ActiveSlideDuration);
    }
    const double t = std::clamp(double(m_pageSlide->clock.elapsed()) / std::max(1, motion(ActiveSlideDuration)), 0.0, 1.0);
    const double pitch = m_paintingOutput->geometry().width() + ActiveSlideGap;
    const double eased = easeOutCubic(t);
    const double shift = leaving ? -m_pageSlide->side * pitch * eased : m_pageSlide->side * pitch * (1.0 - eased);
    data.setXTranslation(data.xTranslation() + shift);
    const auto clip = deviceRegion
        & KWin::Region(viewport.mapToDeviceCoordinatesAligned(KWin::RectF(m_paintingOutput->geometry())));
    return painted([&] { return KWin::effects->paintWindow(renderTarget, viewport, window,
        mask | PAINT_WINDOW_TRANSFORMED, clip, data); });
}

} // namespace Kadunce
