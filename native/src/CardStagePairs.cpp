/* SPDX-License-Identifier: GPL-2.0-or-later */
// CARD-LIFECYCLE.md §4, Spread: on a display sized Single, the two panes of a
// live layout stand in Spread as one entry, side by side as the display shows
// them, so a pair reads as it stood. Paging, shoulders and the row's ends
// count the pair as one step. kaduncerc [Spread] PairsAsOne=false brings back
// each pane as a card of its own.

#include "BoardStage.h"
#include "CardStageController.h"
#include "CardStageInternal.h"
#include "SpreadPairs.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QEasingCurve>

#include <algorithm>

namespace Kadunce
{

bool CardStageController::pairsAsOne() const
{
    // Read as Spread opens, and kept while a card is carried through it.
    static int said = -1;
    if (said >= 0 && m_cardGrabActive) return said == 1;
    const KSharedConfigPtr config = KSharedConfig::openConfig(QStringLiteral("kaduncerc"));
    config->reparseConfiguration();
    const bool on = config->group(QStringLiteral("Spread")).readEntry("PairsAsOne", BoardStage::anySwitchedOn(*config));
    if (said != int(on)) {
        said = int(on);
        qInfo() << "Kadunce" << Revision << "Spread shows a Single pair as" << (on ? "one entry" : "two cards")
                << "(kaduncerc [Spread] PairsAsOne =" << on << ")";
    }
    return on;
}

void CardStageController::partJoinedCards(const QList<int> &keep)
{
    for (int id = 1; id <= m_workspace.windows().size(); ++id) {
        if (!m_workspace.joinedForId(id)) continue;
        const auto faces = m_workspace.entryFacesForId(id);
        const bool kept = std::any_of(faces.cbegin(), faces.cend(), [&](int face) {
            return std::any_of(keep.cbegin(), keep.cend(), [&](int own) { return m_workspace.sameStack(face, own); });
        });
        if (!kept) (void)m_workspace.unjoin(id);
    }
}

void CardStageController::settleSpreadPair()
{
    if (pairsAsOne()) joinSpreadPair();
    else partJoinedCards({});
}

void CardStageController::joinSpreadPair()
{
    if (!m_bentoProjectionSession || m_presentation != CardPresentation::Spread || m_host->connectedForCardStage()
        || !pairsAsOne()) return;
    const auto &session = *m_bentoProjectionSession;
    if (session.panes.size() != 2 || session.rects.size() != 2) return;
    QList<int> ids;
    for (const auto &member : session.panes) {
        const int id = liveCardIndex(member.window) + 1;
        if (id <= 0 || member.window->isMinimized()) return;
        ids.append(id);
    }
    const auto &a = session.rects[0];
    const auto &b = session.rects[1];
    const bool firstLeads = std::abs(a.x - b.x) > 1e-3 ? a.x < b.x : a.y < b.y;
    const int left = firstLeads ? ids[0] : ids[1];
    const int right = firstLeads ? ids[1] : ids[0];
    partJoinedCards(ids);
    // A pane fronting a Stack is a half with its Stack behind it.
    if (!m_workspace.join(left, right)) {
        qInfo() << "Kadunce" << Revision << "Spread could not join the pair: its cards do not stand side by side";
        return;
    }
    qInfo() << "Kadunce" << Revision << "Spread shows the Single pair as one entry:"
            << logNameOf(m_workspace.windowForId(left)) << "and" << logNameOf(m_workspace.windowForId(right));
}

const KWin::EffectWindow *CardStageController::paneOfHalf(const KWin::EffectWindow *window) const
{
    if (inProjectedLayout(window)) return window;
    for (auto *member : stackFrontToBack(window))
        if (inProjectedLayout(member)) return member;
    return window;
}

std::optional<KWin::RectF> CardStageController::pairPlaceOf(const KWin::EffectWindow *card) const
{
    // The same pair joinSpreadPair makes one entry of; its Stacks are put
    // together before it is joined.
    if (!m_bentoProjectionSession || m_bentoProjectionSession->panes.size() != 2
        || m_host->connectedForCardStage() || !pairsAsOne()) return std::nullopt;
    const auto *pane = paneOfHalf(card);
    if (!pane || !inProjectedLayout(pane) || pane->isDeleted() || !pane->window() || pane->isMinimized())
        return std::nullopt;
    return pane->window()->moveResizeGeometry();
}

QList<QPointer<KWin::EffectWindow>> CardStageController::cardsOfHalf(const KWin::EffectWindow *card) const
{
    QList<QPointer<KWin::EffectWindow>> cards;
    if (!pairPlaceOf(card)) return cards;
    for (auto *member : stackFrontToBack(card)) cards.append(member);
    return cards;
}

void CardStageController::standOutOfHalf(const QList<QPointer<KWin::EffectWindow>> &cards)
{
    QList<QPointer<KWin::EffectWindow>> out;
    for (const auto &card : cards)
        if (card && !card->isDeleted() && !card->isMinimized() && !pairPlaceOf(card)) out.append(card);
    if (!out.isEmpty()) settleCardsInActivePlace(out);
}

KWin::Rect CardStageController::pairHalfTarget(const KWin::EffectWindow *window, const KWin::Rect &place) const
{
    const auto share = bentoProjectionRect(paneOfHalf(window));
    if (!share) return place;
    const QRectF pane = pairPaneRect(QRectF(place), *share);
    return KWin::Rect(qRound(pane.x()), qRound(pane.y()), qRound(pane.width()), qRound(pane.height()));
}

bool CardStageController::stepsInHalf(const KWin::EffectWindow *window) const
{
    const int id = liveCardIndex(window) + 1;
    return id > 0 && m_workspace.joinedForId(id) && m_workspace.stackSizeForId(id) > 1;
}

KWin::Rect CardStageController::pairPaneTarget(const KWin::EffectWindow *window, const KWin::Rect &place) const
{
    const int id = liveCardIndex(window) + 1;
    if (id <= 0 || place.width() <= 0 || !m_workspace.joinedForId(id)) return place;
    const int count = m_workspace.stackSizeForId(id);
    const int depth = (m_workspace.stackActivePositionForId(id) - m_workspace.stackPositionForId(id) + count) % count;
    const QRectF pane = pairStackRect(QRectF(pairHalfTarget(window, place)), depth, count);
    return KWin::Rect(qRound(pane.x()), qRound(pane.y()), qRound(pane.width()), qRound(pane.height()));
}

std::optional<CardStageController::PairDrop> CardStageController::pairDropAt(const QPointF &position) const
{
    auto *tablet = m_host->tabletOutputForCardStage();
    if (!m_cardGrabActive || !m_carry.moved || m_carry.inStack || !tablet
        || m_presentation != CardPresentation::Spread || m_host->connectedForCardStage() || !pairsAsOne())
        return std::nullopt;
    // A row the hand slides, out past where a centred card ends, offers no
    // side: its cards only pass by. Brought back over the card, it does.
    if (const auto frame = carryFrame(tablet); !frame || (m_carry.sliding
            && std::abs(position.x() - frame->centreX) > frame->width * m_carry.scale / 2.0)) return std::nullopt;
    auto *held = selectedWindow();
    const int heldId = liveCardIndex(held) + 1;
    const auto ofLayout = [this](KWin::EffectWindow *card) {
        const auto stack = stackFrontToBack(card);
        return inProjectedLayout(card)
            || std::any_of(stack.cbegin(), stack.cend(), [this](auto *member) { return inProjectedLayout(member); });
    };
    if (heldId <= 0 || ofLayout(held)) return std::nullopt;
    for (const auto &item : m_carry.items) {
        const int id = m_workspace.idAtOffset(item.entry - m_workspace.selectedIndex());
        auto *card = m_workspace.windows().value(id - 1).data();
        // A Stack is one half as a lone card is; a layout's own cards are not.
        if (!card || card == held || m_workspace.joinedForId(id) || card->isMinimized() || ofLayout(card)) continue;
        const QRectF drawn(previewTargetForWindow(tablet, card));
        // Only the centred entry takes a pair: the row closes up under the
        // held card, so whichever entry is centred has both thirds on screen.
        const double middle = QRectF(tablet->geometry()).center().x();
        if (middle < drawn.left() || middle > drawn.right() || !drawn.contains(position)) continue;
        const PairThird third = pairThirdAt(position.x(), drawn);
        if (third != PairThird::Left && third != PairThird::Right) return std::nullopt;
        return PairDrop{card, third == PairThird::Right, pairThirdRect(drawn, third)};
    }
    return std::nullopt;
}

void CardStageController::offerRoom(KWin::EffectWindow *partner, bool right)
{
    if (!m_cardGrabActive) return;
    const double wanted = right ? 1.0 : -1.0;
    bool known = false;
    for (RoomGiven &room : m_rooms) {
        const bool here = partner && room.card == partner;
        room.wanted = here ? wanted : 0.0;
        known = known || here;
    }
    if (partner && !known) m_rooms.append({partner, 0.0, wanted});
    if (std::any_of(m_rooms.cbegin(), m_rooms.cend(), [](const auto &room) { return room.given != room.wanted; }))
        m_carry.animating = true;
}

double CardStageController::roomGiven(const KWin::EffectWindow *window) const
{
    if (m_rooms.isEmpty() || !window || window->isDeleted()) return 0.0;
    double open = 1.0;
    if (!m_cardGrabActive) {
        const int duration = motion(RoomCloseDuration);
        if (!m_roomsClosing.isValid() || m_presentation != CardPresentation::Spread
            || m_roomsClosing.elapsed() >= duration) return 0.0;
        open = 1.0 - QEasingCurve(QEasingCurve::OutCubic).valueForProgress(double(m_roomsClosing.elapsed()) / duration);
    }
    const int id = liveCardIndex(window) + 1;
    for (const RoomGiven &room : m_rooms) {
        const int giver = room.card ? liveCardIndex(room.card) + 1 : 0;
        if (id > 0 && giver > 0 && (id == giver || m_workspace.model().sameStack(id, giver))) return room.given * open;
    }
    return 0.0;
}

std::optional<QRectF> CardStageController::carryGapBox(KWin::LogicalOutput *output) const
{
    const auto frame = carryFrame(output);
    if (!m_cardGrabActive || !m_carry.moved || m_carry.inStack || m_carry.sliding || !frame
        || !m_cardGrabDestinationOutput.isEmpty() || m_presentation != CardPresentation::Spread
        || m_carry.aim.kind != CarryAim::Kind::Gap || m_carry.candidate.kind != CarryAim::Kind::Gap) return std::nullopt;
    // Between the cards either side of the gap as they part, each keeping the
    // row's own spacing; past the row's end, beside its last card.
    const int items = int(m_carry.items.size());
    const int gap = m_carry.gap;
    if (items == 0 || gap < 0 || gap > items) return std::nullopt;
    const double beside = (1.0 + m_carry.gapWidth) * frame->pitch;
    const double before = gap > 0 ? carryItemPosition(gap - 1, frame->pitch) : carryItemPosition(0, frame->pitch) - beside;
    const double after = gap < items ? carryItemPosition(gap, frame->pitch) : before + beside;
    const double width = (after - before - 2.0 * frame->pitch + frame->width) * m_carry.scale;
    if (width < frame->width * m_carry.scale * 0.1) return std::nullopt;
    // Past either end the row has no far side, so it stays with the hand.
    double centre = (before + after) / 2.0;
    const double held = carryRowAt(QRectF(cardGrabTarget()).translated(m_cardGrabOffset).center().x(), *frame);
    if (gap == items) centre = std::max(centre, held);
    else if (gap == 0) centre = std::min(centre, held);
    const double centreX = frame->centreX + (centre - m_carry.position) * m_carry.scale;
    const double height = frame->height * m_carry.scale;
    return QRectF(centreX - width / 2.0, frame->centreY - height / 2.0, width, height);
}

bool CardStageController::pairHalfUnderHand(const KWin::EffectWindow *window) const
{
    // By the pair's still places: the half that rises would else reach further.
    auto *tablet = m_host->tabletOutputForCardStage();
    const int id = liveCardIndex(window) + 1;
    const auto frame = carryFrame(tablet);
    const int item = carryItemOf(window);
    if (id <= 0 || !frame || item < 0) return false;
    const double centreX = frame->centreX + (carryItemPosition(item, frame->pitch) - m_carry.position) * m_carry.scale;
    const double width = frame->width * m_carry.scale;
    const KWin::Rect whole(qRound(centreX - width / 2.0), 0, qRound(width), qRound(frame->height * m_carry.scale));
    const double x = (m_cardGrabStart + m_cardGrabOffset).x();
    const auto away = [&](int member) {
        const QRectF pane(pairHalfTarget(m_workspace.windowForId(member), whole));
        return std::max({pane.left() - x, x - pane.right(), 0.0});
    };
    const auto pair = m_workspace.entryFacesForId(id);
    const auto half = m_workspace.stackMembersForId(id);
    const bool left = std::find(half.cbegin(), half.cend(), pair.front()) != half.cend();
    return pair.size() == 2 && away(id) <= away(left ? pair.back() : pair.front());
}

int CardStageController::partPairUnderHand(int entryId)
{
    if (!m_workspace.joinedForId(entryId)) return entryId;
    int half = entryId;
    for (const int member : m_workspace.entryFacesForId(entryId))
        if (pairHalfUnderHand(m_workspace.windowForId(member))) half = member;
    (void)m_workspace.unjoin(half);
    return half;
}

QRectF CardStageController::pairLabelPlace(KWin::LogicalOutput *output, const KWin::EffectWindow *window,
                                           const QRectF &drawn) const
{
    const int id = liveCardIndex(window) + 1;
    if (id <= 0 || !output || !m_workspace.joinedForId(id)) return drawn;
    QRectF whole = drawn;
    for (const int member : m_workspace.entryFacesForId(id)) {
        const auto other = m_workspace.windowForId(member);
        if (other && other != window) whole = whole.united(QRectF(previewTargetForWindow(output, other)));
    }
    return whole;
}

void CardStageController::closePairAgain(KWin::EffectWindow *held, KWin::EffectWindow *partner, bool heldLeft)
{
    const int heldId = liveCardIndex(held) + 1;
    const int partnerId = liveCardIndex(partner) + 1;
    if (heldId <= 0 || partnerId <= 0) return;
    const bool joined = heldLeft ? m_workspace.join(heldId, partnerId) : m_workspace.join(partnerId, heldId);
    // In use is the held half, showing the front its Stack now has.
    if (joined) (void)m_workspace.selectCard(liveCardIndex(stackFrontToBack(held).value(0, held)) + 1);
    qInfo() << "Kadunce" << Revision << (joined ? "closed the Single pair again" : "could not close the Single pair again");
}
}
