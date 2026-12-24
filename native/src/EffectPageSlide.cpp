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
    // it is carried, as bright as a pane under a card in hand on a monitor.
    if (window && window == m_carryPartner && m_carriedWindow && m_paintingOutput && isTabletOutput(m_paintingOutput)) {
        // Making room, or gliding back from it, it is drawn as a layout's
        // pane is, cropped by its box, and stands whole while the room is open.
        if (roomPreviewRect(window)) return std::nullopt;
        return painted([&] { return KWin::effects->paintWindow(renderTarget, viewport, window, mask, deviceRegion, data); });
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
    if (m_board && m_board->switchedOn() && carried && target && isTabletOutput(target) && !connectedForCardStage() && m_cardStage->isActive()
        && m_cardStage->activeCardIdentity() == carried && !m_desktopStage->hasSessionOnOutput(target->name())) {
        // One card for the whole carry, and the one either side pairs with:
        // what shows under the hand is what the drop names.
        partner = m_carryPartner && !m_carryPartner->isDeleted() ? m_carryPartner.data()
            : m_cardStage->partnerForSideSnap(carried, false, nullptr);
        if (!partner) partner = m_cardStage->partnerForSideSnap(carried, true, nullptr);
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
    m_carryMapOutput = target;
    m_carryPlacePane = partner;
    m_carryPlaceAcross = true;
    if (*place == PanePlace::Top || *place == PanePlace::Bottom) {
        // Picked up by its title bar the hand starts at the card's top, which
        // names nothing: a press held there and let go stacks nothing.
        if (panePlaceOuter({f.x(), f.y(), f.width(), f.height()}, contact.x(), contact.y())) {
            m_partnerMiddle.clear();
            return std::nullopt;
        }
        place = PanePlace::Middle;
    }
    m_carryPanePlace = place;
    if (*place == PanePlace::Middle) {
        // Held as over a pane (PaneStackAim.h): its ring fills however the
        // hand moves inside the middle (updateNativeCarryDestination).
        if (m_partnerMiddle != partner) qInfo() << "Kadunce" << Revision << "the Active card is over the middle of" << logNameOf(partner);
        m_partnerMiddle = partner;
        return std::nullopt;
    }
    m_partnerMiddle.clear();
    return *place == PanePlace::Left ? CarryEdge::Left : CarryEdge::Right;
}

// The middle's hold, the one every pane has: once its ring is full the card
// leans in, and let go it stacks.
void Effect::holdOverPartner(KWin::EffectWindow *partner, const QPointF &contact)
{
    if (!m_paneStackClock.isValid()) m_paneStackClock.start();
    const long long now = m_paneStackClock.elapsed();
    if (!m_paneStackAim.aim(QPointer<KWin::EffectWindow>(partner), now, contact)) {
        m_paneStackDwell.start(int(std::max(1LL, m_paneStackAim.remaining(now))));
        return;
    }
    m_paneStackDwell.stop();
    m_carryStackOnto = partner;
}

// Let go after resting on the middle of the card under it, the Active card
// joins that card's Stack in front and stays the Active card.
bool Effect::stackActiveCarryOnPartner(KWin::EffectWindow *window, KWin::LogicalOutput *output)
{
    const QPointer<KWin::EffectWindow> onto = m_partnerMiddle;
    m_partnerMiddle.clear();
    if (!window || !output || !onto || onto == window || onto->isDeleted()) return false;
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
