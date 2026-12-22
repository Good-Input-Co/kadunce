/* SPDX-License-Identifier: GPL-2.0-or-later */
// CARD-LIFECYCLE.md §4, Spread: on a display sized Single, the two panes of a
// live layout stand in Spread as one entry, side by side as the display shows
// them, so a pair reads as it stood. Paging, shoulders and the row's ends
// count the pair as one step. kaduncerc [Spread] PairsAsOne=false brings back
// each pane as a card of its own.

#include "CardStageController.h"
#include "CardStageInternal.h"
#include "SpreadPairs.h"

#include <KConfigGroup>
#include <KSharedConfig>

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
    const bool on = config->group(QStringLiteral("Spread")).readEntry("PairsAsOne", true);
    if (said != int(on)) {
        said = int(on);
        qInfo() << "Kadunce" << Revision << "Spread shows a Single pair as" << (on ? "one entry" : "two cards")
                << "(kaduncerc [Spread] PairsAsOne =" << on << ")";
    }
    return on;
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
    // A pane fronting a Stack keeps today's row: its Stack stands around it.
    if (m_workspace.stackSizeForId(left) != 1 || m_workspace.stackSizeForId(right) != 1) {
        qInfo() << "Kadunce" << Revision << "Spread shows the pair as two cards: a pane fronts a Stack";
        return;
    }
    if (!m_workspace.join(left, right)) {
        qInfo() << "Kadunce" << Revision << "Spread could not join the pair: its cards do not stand side by side";
        return;
    }
    qInfo() << "Kadunce" << Revision << "Spread shows the Single pair as one entry:"
            << logNameOf(m_workspace.windowForId(left)) << "and" << logNameOf(m_workspace.windowForId(right));
}

KWin::Rect CardStageController::pairPaneTarget(const KWin::EffectWindow *window, const KWin::Rect &place) const
{
    const int id = liveCardIndex(window) + 1;
    if (id <= 0 || place.width() <= 0 || !m_workspace.joinedForId(id)) return place;
    const auto share = bentoProjectionRect(window);
    if (!share) return place;
    const QRectF pane = pairPaneRect(QRectF(place), *share);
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
        const QRectF pane(pairPaneTarget(m_workspace.windowForId(member), whole));
        return std::max({pane.left() - x, x - pane.right(), 0.0});
    };
    const auto pair = m_workspace.stackMembersForId(id);
    return pair.size() == 2 && away(id) <= away(pair.front() == id ? pair.back() : pair.front());
}

int CardStageController::partPairUnderHand(int entryId)
{
    if (!m_workspace.joinedForId(entryId)) return entryId;
    int half = entryId;
    for (const int member : m_workspace.stackMembersForId(entryId))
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
    for (const int member : m_workspace.stackMembersForId(id)) {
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
    if (joined) (void)m_workspace.selectCard(heldId);
    qInfo() << "Kadunce" << Revision << (joined ? "closed the Single pair again" : "could not close the Single pair again");
}
}
