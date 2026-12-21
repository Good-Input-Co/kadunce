/* SPDX-License-Identifier: GPL-2.0-or-later */

// Paging between a Single pair and the card beside it slides, as paging
// between two cards does: what was shown leaves by the side the row steps
// away from, and what is chosen comes in from the other, one display's
// width and a gutter apart. Nothing else of the row is drawn meanwhile, so
// the pass through Spread that the change makes is never seen.
#include "EffectInternal.h"
#include "ActiveSlide.h"
#include <algorithm>
#include <QTimer>

namespace Kadunce
{
namespace
{
// How long the hand rests on the middle before letting go stacks there.
constexpr int PartnerMiddleRestMs = 450;
}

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
    if (window && window == m_carryPartner && m_carriedWindow) return true;
    if (!m_pageSlide || !window) return false;
    return m_pageSlide->leaving.contains(window) || window == selectedWindow()
        || (m_pageSlide->output && m_desktopStage->panesOn(m_pageSlide->output.data()).contains(window));
}

std::optional<bool> Effect::paintPageSlide(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
    KWin::EffectWindow *window, int mask, const KWin::Region &deviceRegion, KWin::WindowPaintData &data)
{
    // The card the Active card would pair or stack with shows under it while
    // it is carried, faint, as the card under the hand does on the Board.
    if (window && window == m_carryPartner && m_carriedWindow && m_paintingOutput && isTabletOutput(m_paintingOutput)) {
        // Making room, or gliding back from it, it is drawn as a layout's
        // pane is, cropped by its box, and stands whole while the room is open.
        if (const auto box = roomPreviewRect(window)) {
            const double full = std::max(1.0, double(window->frameGeometry().width()));
            data.multiplyOpacity(0.55 + 0.45 * std::clamp((full - box->width()) / (0.35 * full), 0.0, 1.0));
            return std::nullopt;
        }
        data.multiplyOpacity(0.55);
        return painted([&] { return KWin::effects->paintWindow(renderTarget, viewport, window,
            mask | PAINT_WINDOW_TRANSLUCENT, deviceRegion, data); });
    }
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

// The tablet's map of places for the Active card carried by its title bar:
// the card used before it shows under the hand with its places, as a card
// on the Board does. A tablet holds two windows side by side, so it offers
// only its middle, which stacks the card onto it once the hand has rested
// there, and its two sides, which pair the two as the screen's edges do.
std::optional<CarryEdge> Effect::aimActiveCarryMap(KWin::LogicalOutput *target, const QPointF &contact,
                                                   KWin::EffectWindow *beforePane, std::optional<PanePlace> beforePlace)
{
    KWin::EffectWindow *carried = m_carriedWindow;
    KWin::EffectWindow *partner = nullptr;
    if (carried && target && isTabletOutput(target) && !connectedForCardStage() && m_cardStage->isActive()
        && m_cardStage->activeCardIdentity() == carried && !m_desktopStage->hasSessionOnOutput(target->name())
        // A card of a Stack pairs with a partner the edge names from the
        // Stack's order, which this map would not show: it keeps the edges.
        && m_cardStage->stackFrontToBack(carried).size() < 2) {
        QString reason;
        partner = m_cardStage->partnerForSideSnap(carried, false, &reason);
    }
    if (!partner || partner == carried || partner->isDeleted() || partner->isMinimized()) {
        m_carryPartner.clear();
        m_partnerMiddle.clear();
        return std::nullopt;
    }
    m_carryPartner = partner;
    const QRectF f(partner->frameGeometry());
    auto place = panePlaceAt({f.x(), f.y(), f.width(), f.height()}, contact.x(), contact.y(),
                             beforePane == partner ? beforePlace : std::nullopt);
    if (!place) {
        m_partnerMiddle.clear();
        return std::nullopt;
    }
    if (*place == PanePlace::Top || *place == PanePlace::Bottom) place = PanePlace::Middle;
    m_carryMapOutput = target;
    m_carryPlacePane = partner;
    m_carryPanePlace = place;
    m_carryPlaceAcross = true;
    if (*place == PanePlace::Middle) {
        // Resting is the hand still: each move past a touch's slop starts it again.
        if (m_partnerMiddle != partner || QLineF(m_partnerMiddleAt, contact).length() > 12.0) {
            if (m_partnerMiddle != partner) qInfo() << "Kadunce" << Revision << "the Active card is over the middle of" << logNameOf(partner);
            m_partnerMiddle = partner;
            m_partnerMiddleAt = contact;
            m_partnerMiddleRest.start();
        }
        return std::nullopt;
    }
    m_partnerMiddle.clear();
    return *place == PanePlace::Left ? CarryEdge::Left : CarryEdge::Right;
}

// Let go after resting on the middle of the card under it, the Active card
// joins that card's Stack in front and stays the Active card.
bool Effect::stackActiveCarryOnPartner(KWin::EffectWindow *window, KWin::LogicalOutput *output)
{
    const QPointer<KWin::EffectWindow> onto = m_partnerMiddle;
    const bool rested = onto && m_partnerMiddleRest.isValid() && m_partnerMiddleRest.elapsed() >= PartnerMiddleRestMs;
    m_partnerMiddle.clear();
    if (!window || !output || !rested || onto == window || onto->isDeleted()) return false;
    if (!m_cardStage->stackCardOnto(window, onto)) {
        qInfo() << "Kadunce" << Revision << "could not stack" << logNameOf(window) << "onto" << logNameOf(onto.data());
        return false;
    }
    (void)m_cardStage->selectEntryOf(window);
    qInfo() << "Kadunce" << Revision << "stacks the Active card" << logNameOf(window) << "onto" << logNameOf(onto.data());
    glideIntoActive(window, output, carriedPose());
    return true;
}

} // namespace Kadunce
