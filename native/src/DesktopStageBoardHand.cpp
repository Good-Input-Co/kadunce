/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// A card lifted in a Board's Spread, and the row it was lifted out of. The
// row stands as it did while the hand is on its way, so what a card is let go
// over is what the person saw there. Where the hand rests, the rest part for
// the card. The place it left stays open too, so it can always go back, and
// closes up once the card is let go elsewhere. The Board itself changes only
// then.
#include "DesktopStageInternal.h"

#include "BoardStage.h"
#include "PanePlaces.h"

namespace Kadunce
{
namespace
{
// Let go this near where it was picked up, a card goes back to its place.
constexpr double HomeReach = 28.0;
// Moved this far to a side, it is meant for a side.
constexpr double AsideReach = 56.0;
// Pulled well down, so far, the row goes out and comes back up around the hand
// wherever that is by then: from there on only its place as shown is home.
constexpr double PulledBeyond = 0.35;
// The outer part of a card where one run of books ends: a card let go there
// stands between the two, and one let go nearer the middle joins it.
constexpr double SeamShare = 0.15;

bool standsSo(const Board::Layout &row, const Board::Layout &other)
{
    const QList<Board::Slot> one = row.placed(), two = other.placed();
    return std::equal(one.cbegin(), one.cend(), two.cbegin(), two.cend(), [](const Board::Slot &a, const Board::Slot &b) {
        return a.window == b.window && std::abs(a.rect.x() - b.rect.x()) + std::abs(a.rect.y() - b.rect.y())
            + std::abs(a.rect.width() - b.rect.width()) + std::abs(a.rect.height() - b.rect.height()) < 1.0;
    });
}
}

DesktopStageController::BoardOnDisplay DesktopStageController::boardAsShown(const BoardOnDisplay &board)
{
    if (!board.hand || !board.spread) return board;
    BoardOnDisplay shown = board;
    shown.layout = board.hand->row;
    shown.shelf.reset();
    shown.hand.reset();
    return shown;
}

bool DesktopStageController::boardTakeUp(const QString &key, KWin::EffectWindow *window, QPointF from)
{
    auto board = m_boards.find(key);
    const Board::WindowId id = m_boardIds.value(window, Board::NoWindow);
    if (board == m_boards.end() || !board->spread || !board->layout.books() || !board->layout.contains(id)) return false;
    BoardInHand hand;
    hand.id = id;
    hand.of = board->row().windows();
    hand.row = board->row();
    hand.from = from;
    hand.scale = board->spread->scale();
    hand.was = *board->spread;
    hand.rest = hand.was.centre();
    hand.home = board->spread->cardAt(hand.row, hand.row.rectOf(hand.row.placeOf(id))).center().x();
    board->hand = hand;
    boardPlaceAll(key, true);
    return true;
}

bool DesktopStageController::boardHosts(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    return board != m_boards.cend() && board->hand && board->hand->guest;
}

bool DesktopStageController::boardHost(const QString &key)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end() || !board->spread || !board->layout.books() || board->windows.isEmpty()) return false;
    if (board->hand) return board->hand->guest;
    BoardInHand hand;
    hand.guest = true;
    hand.of = board->row().windows();
    hand.row = board->row();
    hand.scale = board->spread->scale();
    hand.was = *board->spread;
    hand.rest = hand.was.centre();
    hand.slid = true;
    board->hand = hand;
    return true;
}

void DesktopStageController::boardSeeOff(const QString &key)
{
    if (!boardHosts(key)) return;
    auto board = m_boards.find(key);
    const bool parted = !board->hand->open.isNull() || board->hand->along != 0.0 || board->rungs;
    if (board->spread) *board->spread = board->spread->shifted(-board->hand->along);
    board->hand.reset();
    if (parted) boardPlaceAll(key, true);
}

void DesktopStageController::boardKeepHand(BoardOnDisplay &board)
{
    if (!board.hand) return;
    // Others came or went meanwhile: the row as it now is.
    const auto anew = [&board] {
        board.hand->of = board.row().windows();
        board.hand->row = board.row();
        if (board.hand->taken) (void)board.hand->row.remove(board.hand->id);
        board.hand->open.reset();
        board.hand->parted = false;
        board.hand->closes = 0.0;
    };
    if (board.hand->guest) {
        if (!board.spread) board.hand.reset();
        else if (board.hand->of != board.row().windows()) anew();
        return;
    }
    if (!board.spread || !board.layout.contains(board.hand->id)) {
        // The row it had pulled out comes back to the size it was.
        if (board.spread) {
            board.spread->zoomTo(board.row(), board.hand->scale, board.layout.area().center());
            board.spread->follow(board.row());
        }
        board.hand.reset();
        return;
    }
    if (board.hand->of == board.row().windows()) return;
    anew();
    // There is no going back to where it was among others.
    board.hand->slid = true;
}

bool DesktopStageController::boardPartFor(const QString &key, const BoardAim &aim, std::optional<QPointF> at)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end() || !board->hand || !board->spread) return false;
    BoardInHand &hand = *board->hand;
    // On its way elsewhere, the row stands until it rests again.
    hand.parted = !aim.after.isNull();
    if (!hand.parted) return false;
    hand.closes = aim.closes;
    const bool rungs = boardOpenRungs(*board, aim);
    if (standsSo(hand.row, *aim.after)) {
        if (rungs) boardPlaceAll(key, true);
        return true;
    }
    double along = aim.shift;
    // The place opens under the hand, not only beside it.
    const bool opens = aim.kind != BoardAim::Kind::Home && !aim.lands.isEmpty();
    if (at && opens) {
        constexpr double Within = 0.35;
        const double off = at->x() - aim.lands.center().x(), reach = aim.lands.width() * Within;
        along -= (off - std::clamp(off, -reach, reach)) / board->spread->scale();
    }
    hand.row = *aim.after;
    hand.open = opens ? QSharedPointer<const BoardAim>::create(aim) : nullptr;
    hand.along += along;
    *board->spread = board->spread->shifted(along);
    boardPlaceAll(key, true);
    return boardParted(key);
}

bool DesktopStageController::boardParted(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    return board != m_boards.cend() && board->hand && board->hand->parted;
}

double DesktopStageController::boardFarthest(const BoardOnDisplay &board)
{
    // As far out as shows the whole row, card and all, and no further.
    return std::min(board.hand->scale, std::max(Board::Spread::whole(board.row()), Board::Spread::Farthest));
}

double DesktopStageController::boardSmallTop(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend() || !board->hand) return 0.0;
    const QRectF area = board->layout.area();
    return area.center().y() - area.height() / 2.0 * boardFarthest(*board);
}

double DesktopStageController::boardFoot(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend() || !board->hand) return 0.0;
    const QRectF area = board->layout.area();
    return area.center().y() + area.height() / 2.0 * board->hand->scale;
}

bool DesktopStageController::boardOpenAt(const QString &key, const BoardAim &aim) const
{
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend() || !board->hand || !board->hand->open || !aim.after) return false;
    // After one card or before the next, it is the same place.
    return aim.kind != BoardAim::Kind::Swap && aim.kind != BoardAim::Kind::Stack && standsSo(board->hand->row, *aim.after);
}

bool DesktopStageController::boardInHand(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    return board != m_boards.cend() && board->hand;
}

Board::Layout DesktopStageController::BoardInHand::resting(const BoardOnDisplay &board) const
{
    Board::Layout rests = board.row();
    if (taken) (void)rests.remove(id);
    return rests;
}

bool DesktopStageController::boardCanSlideHand(const QString &key, int direction) const
{
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend() || !board->hand || !board->spread) return false;
    // From where the row stands with no place opened in it.
    return board->spread->shifted(board->hand->rest - board->spread->centre()).room(board->hand->resting(*board), direction)
        * board->spread->scale() > 0.5;
}

bool DesktopStageController::boardSlideHand(const QString &key, double distance)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end() || !board->hand || !board->spread || distance == 0.0) return false;
    BoardInHand &hand = *board->hand;
    const int direction = distance > 0.0 ? 1 : -1;
    const Board::Layout rests = hand.resting(*board);
    const Board::Spread stood = board->spread->shifted(hand.rest - board->spread->centre());
    const double by = std::min(std::abs(distance) / stood.scale(), stood.room(rests, direction));
    if (by <= 0.0) return false;
    // A place that had opened closes up, gliding; the row slides on under it.
    const bool closes = !standsSo(hand.row, rests);
    const double was = board->spread->centre();
    hand.row = rests;
    hand.open.reset();
    hand.parted = false;
    hand.closes = 0.0;
    hand.rest = stood.centre() + direction * by;
    hand.along += hand.rest - was;
    hand.slid = true;
    *board->spread = board->spread->shifted(hand.rest - was);
    board->rungs.reset();
    boardPlaceAll(key, closes);
    return true;
}

QRectF DesktopStageController::boardHomePlace(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend() || !board->hand || !board->spread || board->hand->guest || board->hand->taken) return {};
    const Board::Layout &row = board->hand->row;
    const Board::WindowId held = row.contains(Board::Layout::Vacant) ? Board::Layout::Vacant : board->hand->id;
    return row.contains(held) ? board->spread->cardAt(row, row.rectOf(row.placeOf(held))) : QRectF();
}

double DesktopStageController::boardPull(const QString &key, double out, QPointF about)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end() || !board->hand || !board->spread) return 1.0;
    BoardInHand &hand = *board->hand;
    const Board::Layout &layout = board->row();
    const double far = boardFarthest(*board);
    const double scale = hand.scale * std::pow(far / hand.scale, std::clamp(out, 0.0, 1.0));
    hand.pulled = hand.pulled || out > PulledBeyond;
    hand.aside = hand.aside || std::abs(about.x() - hand.from.x()) > AsideReach;
    if (std::abs(scale - board->spread->scale()) > 1e-6) {
        const double was = board->spread->centre(), before = board->spread->scale();
        board->spread->zoomTo(layout, scale, about);
        // On its way out it comes to stand as a row that far out does, all of
        // it in sight where it fits.
        if (scale < before) board->spread->towardsSettled(layout, std::clamp(out, 0.0, 1.0));
        hand.rest += board->spread->centre() - was;
        boardPlaceAll(key, false);
    }
    return board->spread->scale() / hand.scale;
}

void DesktopStageController::boardLetGo(const QString &key, LetGo how, QPointF at)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end() || !board->hand) return;
    const BoardInHand hand = *std::exchange(board->hand, std::nullopt);
    board->rungs.reset();
    if (!board->spread) return;
    if (how == LetGo::Returns) {
        const Board::WindowId selected = board->spread->selected;
        board->spread = hand.was;
        board->spread->selected = selected;
        return;
    }
    // The row as it stands is what the Board now becomes, back at the size
    // it was, the landing staying where it is.
    *board->spread = board->spread->shifted(how == LetGo::Leaves ? hand.rest - board->spread->centre() : hand.closes);
    board->spread->zoomTo(board->row(), hand.scale, at);
    // Back in its place, that is what it comes to rest around.
    if (how == LetGo::Home) (void)board->spread->reveal(board->row(), hand.id);
}

DesktopStageController::BoardAim DesktopStageController::boardAimInHand(const BoardOnDisplay &board, const Board::Arrival &coming,
                                                                       QPointF at, const BoardAim &previous) const
{
    using Kind = BoardAim::Kind;
    const BoardInHand &hand = *board.hand;
    BoardAim aim;
    // What is under the hand is told from the row as it is drawn. What it
    // would do there, from the Board without the card.
    const BoardOnDisplay row = boardAsShown(board);
    Board::Layout closed = board.layout;
    (void)closed.remove(coming.window);
    const auto shows = [&](BoardAim &found, const Board::Layout &after, double seam, double lands) {
        found.after = QSharedPointer<const Board::Layout>::create(after);
        found.closes = 0.0;
        found.shift = standsSo(row.layout, after) ? 0.0 : lands - seam;
        const Board::Spread there = row.spread->shifted(found.shift);
        found.lands = found.named = there.cardAt(after, after.rectOf(after.placeOf(coming.window)));
    };
    // Near where it was picked up it goes back to its place, until the row
    // has gone out with it.
    const QPointF gone = at - hand.from;
    // Its place stands open where the row now has it, else where it was.
    const auto home = [&] {
        BoardAim back;
        back.kind = Kind::Home;
        back.target = coming.window;
        const Board::NodeId open = row.layout.placeOf(row.layout.contains(Board::Layout::Vacant) ? Board::Layout::Vacant : coming.window);
        const double seam = open != Board::NoNode ? row.layout.rectOf(open).center().x()
            : row.spread->centre() + (hand.home - board.layout.area().center().x()) / row.spread->scale();
        shows(back, board.row(), seam, board.row().rectOf(board.row().placeOf(coming.window)).center().x());
        return back;
    };
    if (!hand.guest && !hand.slid && !hand.pulled && std::hypot(gone.x(), gone.y()) <= HomeReach) return home();
    struct Found { Board::Slot slot; QRectF card; double away; };
    std::optional<Found> found;
    for (const Board::Slot &slot : row.layout.placed()) {
        const QRectF card = row.onScreen(slot.rect);
        const double across = std::max({card.left() - at.x(), at.x() - card.right(), 0.0});
        const double down = std::max({card.top() - at.y(), at.y() - card.bottom(), 0.0});
        const double away = across * 1000.0 + down;
        if (!found || away < found->away) found = Found{slot, card, away};
    }
    if (!found) return aim;
    const QRectF card = found->card;
    if (found->slot.window == Board::Layout::Vacant) return home();
    if (found->slot.window == coming.window) {
        // The place that is open: its own, or the one it last rested over.
        if (!hand.open) return home();
        aim = *hand.open;
        shows(aim, row.layout, 0.0, 0.0);
        aim.closes = hand.closes;
        return aim;
    }
    const Board::Books &books = *closed.books();
    // Lifted straight up over the card it shared a book with, or pushed down
    // over it, the hand is off its middle only for where it took hold: that
    // names no side, and no gap opens beside the two.
    const auto left = board.layout.books() ? board.layout.books()->find(coming.window) : std::nullopt;
    const auto stood = left ? board.layout.books()->find(found->slot.window) : std::nullopt;
    const bool straight = !hand.guest && !hand.aside && !hand.slid && stood && stood->view == left->view && stood->book == left->book;
    const Board::Side near = at.x() < card.center().x() ? Board::Side::Left : Board::Side::Right;
    const double x = straight ? card.center().x() : std::clamp(at.x(), card.left() + 1.0, card.right() - 1.0);
    const auto lands = [&](BoardAim &one) {
        Board::Layout after = closed;
        const Board::Books before = books;
        (void)after.add(coming, one.target);
        after.update(coming.window, QString(), coming.minimum);
        if (!after.landFrom(before, coming, [&](Board::Layout &layout) { return boardLand(layout, coming.window, one); })) return false;
        after.layAsleep(board.sleepers);
        // Where it stood all along, it goes home.
        if (!hand.guest && !hand.taken && standsSo(after, board.row())) {
            one = home();
            return true;
        }
        // Its old place stays open beside the new one, where both fit.
        const double closes = after.rectOf(after.placeOf(coming.window)).center().x();
        if (!hand.guest && !hand.taken) {
            Board::Layout open = board.layout;
            open.vacate(coming.window);
            const Board::Books held = *open.books();
            (void)open.add(coming, one.target);
            open.update(coming.window, QString(), coming.minimum);
            if (open.landFrom(held, coming, [&](Board::Layout &layout) { return boardLand(layout, coming.window, one); })) {
                open.layAsleep(board.sleepers);
                after = open;
            }
        }
        const QRectF beside = found->slot.rect, own = after.rectOf(after.placeOf(coming.window));
        const bool across = Board::axisOf(one.side) == Board::Axis::Across;
        shows(one, after, !across ? beside.center().x() : near == Board::Side::Left ? beside.left() : beside.right(), own.center().x());
        one.closes = closes - own.center().x();
        return true;
    };
    aim.card = aim.named = card;
    if (!closed.contains(found->slot.window)) {
        // One minimized is joined by nothing: on the side of it the hand is,
        // it goes between the nearest two that are not, or beside the last.
        const auto nearest = [&](Board::Side side) {
            Board::WindowId next = Board::NoWindow;
            double away = 0.0;
            for (const Board::Slot &slot : row.layout.placed()) {
                const double off = (slot.rect.center().x() - found->slot.rect.center().x()) * (side == Board::Side::Left ? -1.0 : 1.0);
                if (off <= 0.0 || !closed.contains(slot.window) || (next != Board::NoWindow && off >= away)) continue;
                next = slot.window;
                away = off;
            }
            return next;
        };
        const Board::WindowId before = nearest(Board::Side::Left), next = nearest(Board::Side::Right);
        const bool left = next == Board::NoWindow || (before != Board::NoWindow && near == Board::Side::Left);
        aim.target = left ? before : next;
        aim.side = left ? Board::Side::Right : Board::Side::Left;
        aim.kind = before != Board::NoWindow && next != Board::NoWindow && closed.viewOf(before) == closed.viewOf(next) ? Kind::Beside : Kind::Alone;
        return aim.target != Board::NoWindow && lands(aim) ? aim : BoardAim{};
    }
    if (const auto rung = boardAimRung(board, closed, coming, found->slot.window, at, false)) return *rung;
    const auto stands = books.find(found->slot.window);
    if (!stands) return aim;
    const Board::BookList &run = books.views()[stands->view].books;
    aim.target = found->slot.window;
    const auto beside = [&](Kind kind, Board::Side side) {
        BoardAim one = aim;
        one.kind = kind;
        one.side = side;
        return lands(one) ? one : BoardAim{};
    };
    // Where a run ends, a view of its own between the two; past either end of
    // the Board it goes on with the row there, unless windows open alone.
    const bool leads = near == Board::Side::Left;
    const bool ends = leads ? stands->book == 0 : stands->book == run.size() - 1;
    const bool last = ends && (leads ? stands->view == 0 : stands->view == books.views().size() - 1);
    const double from = leads ? x - card.left() : card.right() - x;
    const bool held = previous.kind == Kind::Alone && previous.target == aim.target && previous.side == near;
    // While the row slides under a hand near the side, whatever part of a card
    // is there was not chosen: it goes next to that one, and shares no view
    // with it where it can have its own.
    const BoardStage *stage = m_host->boardStage();
    const bool slides = stage && !hand.guest && stage->turnsRow();
    if (ends && (slides || from <= SeamShare * card.width() + (held ? PanePlaceSettle : 0.0))) {
        const bool alone = !last || run.size() == 1 || books.opens() == Board::Books::Opens::Alone;
        return beside(alone ? Kind::Alone : Kind::Edge, near);
    }
    // Above or below the row, only how far along it the hand is counts.
    const bool over = at.y() >= card.top() && at.y() <= card.bottom();
    const double y = over ? std::clamp(at.y(), card.top() + 1.0, card.bottom() - 1.0) : card.center().y();
    aim.place = panePlaceAt(BentoRect{card.x(), card.y(), card.width(), card.height()}, x, y,
                            previous.target == aim.target ? previous.place : std::nullopt);
    if (!aim.place) return {};
    // Between two that share theirs it goes beside one, and no other moves out.
    if (slides)
        aim.place = near == Board::Side::Left ? PanePlace::Left : PanePlace::Right;
    // One taken out of a Stack has no place to trade: it goes in front.
    if (*aim.place == PanePlace::Middle && hand.taken) {
        if (auto rung = boardAimRung(board, closed, coming, aim.target, at, true)) {
            rung->place = aim.place;
            return *rung;
        }
        aim.place = near == Board::Side::Left ? PanePlace::Left : PanePlace::Right;
    }
    if (*aim.place == PanePlace::Middle) {
        aim.kind = Kind::Swap;
        // It takes no place between others: the row as it stands on the
        // Board, that card staying under the hand. Where it would stand
        // higher, lower or taller its middle would not, and the row stands.
        const QRectF beside = found->slot.rect;
        QRectF own = beside;
        for (const Board::Slot &slot : board.row().placed()) {
            if (slot.window == aim.target) own = slot.rect;
        }
        const bool same = std::abs(own.top() - beside.top()) + std::abs(own.height() - beside.height()) < 1.0;
        const Board::Layout &all = same ? board.row() : row.layout;
        if (!same) own = beside;
        const double under = row.spread->centre() + (at.x() - all.area().center().x()) / row.spread->scale();
        aim.after = QSharedPointer<const Board::Layout>::create(all);
        aim.shift = standsSo(row.layout, all) ? 0.0 : own.left() + (under - beside.left()) * own.width() / beside.width() - under;
        return aim;
    }
    if (*aim.place == PanePlace::Top || *aim.place == PanePlace::Bottom) {
        const BoardAim one = beside(Kind::Beside, *aim.place == PanePlace::Top ? Board::Side::Above : Board::Side::Below);
        if (one.kind != Kind::None) return one;
    }
    const BoardAim one = beside(Kind::Beside, near);
    return one.kind != Kind::None ? one : beside(Kind::Edge, near);
}
}
