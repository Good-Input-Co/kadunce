/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "LeftPlaces.h"

#include "Effect.h"
#include "EffectInternal.h"

#include <core/output.h>
#include <placementtracker.h>
#include <virtualdesktops.h>
#include <window.h>
#include <workspace.h>

#include <QMap>
#include <QRegion>

#include <algorithm>
#include <cmath>
#include <utility>

namespace Kadunce
{
namespace
{
constexpr double StepPx = 32.0;
// As many as step before the next begins at the spot again, a little aside.
constexpr int StepsInARow = 8;
constexpr QSizeF LeastPx(320.0, 240.0);

// What KWin's PlacementTracker remembers has no other way in. Naming a private
// member is allowed where a template is instantiated, and nowhere else.
template<auto Tracker>
struct ReachWorkspace {
    friend KWin::PlacementTracker *trackerOf(KWin::Workspace &workspace) { return (workspace.*Tracker).get(); }
};
KWin::PlacementTracker *trackerOf(KWin::Workspace &workspace);
template struct ReachWorkspace<&KWin::Workspace::m_placementTracker>;

template<auto Places, auto Key>
struct ReachTracker {
    friend auto &placesOf(KWin::PlacementTracker &tracker) { return tracker.*Places; }
    friend const QString &keyOf(const KWin::PlacementTracker &tracker) { return tracker.*Key; }
};
auto &placesOf(KWin::PlacementTracker &tracker);
const QString &keyOf(const KWin::PlacementTracker &tracker);
template struct ReachTracker<&KWin::PlacementTracker::m_data, &KWin::PlacementTracker::m_currentKey>;

// KWin remembers a display that has gone in whole points, less than one of a
// fractional scale has, and leaves a window that reaches past them the size it
// had. The room ends short of that, by more than a size is rounded.
QRectF roomOf(KWin::clientAreaOption area, const KWin::LogicalOutput *output)
{
    return QRectF(KWin::workspace()->clientArea(area, output)).intersected(QRectF(output->geometry()).adjusted(0.0, 0.0, -1.0, -1.0));
}

// One reaching past the room gets smaller, so its buttons stay on the
// display; one that can't get so small stands further back instead.
QRectF within(const QRectF &room, QRectF at, QSizeF least)
{
    least = least.expandedTo(LeastPx);
    if (at.right() > room.right()) at.setWidth(std::max(least.width(), room.right() - at.left()));
    if (at.bottom() > room.bottom()) at.setHeight(std::max(least.height(), room.bottom() - at.top()));
    at.moveLeft(std::max(room.left(), std::min(at.left(), room.right() - at.width())));
    at.moveTop(std::max(room.top(), std::min(at.top(), room.bottom() - at.height())));
    return at;
}

bool largerThan(const QRectF &room, const QRectF &frame)
{
    return frame.width() > room.width() + 1.0 || frame.height() > room.height() + 1.0;
}

// No larger than the room, and in it.
QRectF fitted(const QRectF &room, QRectF frame, QSizeF least)
{
    frame.setSize(frame.size().boundedTo(room.size()).expandedTo(least.expandedTo(LeastPx)));
    frame.moveLeft(std::max(room.left(), std::min(frame.left(), room.right() - frame.width())));
    frame.moveTop(std::max(room.top(), std::min(frame.top(), room.bottom() - frame.height())));
    return frame;
}

// One that fills its display, or a part of it, is KWin's to size.
bool filling(const KWin::Window *window)
{
    return window->requestedMaximizeMode() != KWin::MaximizeRestore || window->isRequestedFullScreen()
        || window->requestedQuickTileMode() != KWin::QuickTileFlag::None;
}

// In the middle of the room, no larger than it, each further window a step
// lower and further right.
QRectF standsWhole(QSizeF size, QSizeF least, const QRectF &room, int before)
{
    size = size.boundedTo(room.size());
    const QPointF middle(room.x() + (room.width() - size.width()) / 2.0, room.y() + (room.height() - size.height()) / 2.0);
    const QPointF by((before % StepsInARow + before / StepsInARow % StepsInARow) * StepPx, (before % StepsInARow) * StepPx);
    return within(room, QRectF(middle + by, size), least);
}

// One out of sight takes no new size until it is shown: until then it is to
// stand whole at the size it has too. Not valid for one in sight.
QSizeF keptSize(const QRectF &room, const KWin::Window *window)
{
    const bool shown = !window->isMinimized() && window->isOnCurrentDesktop();
    return shown ? QSizeF() : QRectF(window->frameGeometry()).size().boundedTo(room.size());
}

// Where in the room the frame starts to be whole at that size as well.
QPointF holding(const QRectF &room, const QRectF &frame, QSizeF kept)
{
    return fitted(room, QRectF(frame.topLeft(), frame.size().expandedTo(kept)), QSizeF()).topLeft();
}

constexpr double JoinStep = 40.0;

// Whether the windows above it hide its whole title bar.
bool barCovered(const QRectF &room, const QRectF &frame, const QList<QRectF> &above)
{
    const QRect bar = QRectF(frame.left(), frame.top() + 4.0, frame.width(), 24.0).intersected(room).toAlignedRect();
    QRegion left(bar);
    for (const QRectF &other : above) left -= other.toAlignedRect();
    int seen = 0;
    for (const QRect &part : left) seen = std::max(seen, part.width());
    return seen < std::min(80, bar.width() / 2);
}

// The windows that had no place in view stand beside the one in use, in steps,
// each title bar in reach. Where that one leaves no room they stand in front
// of it, and it comes last unless it fills the display.
void joinInView(const QRectF &room, QList<KWin::Window *> windows, KWin::Window *front)
{
    constexpr double Useful = 0.3;
    QRectF free = room;
    if (front) {
        const QRectF at = filling(front) ? room : QRectF(front->moveResizeGeometry()).intersected(room);
        const QRectF beside[] = {QRectF(room.topLeft(), QPointF(at.left(), room.bottom())), QRectF(QPointF(at.right(), room.top()), room.bottomRight()),
                                 QRectF(room.topLeft(), QPointF(room.right(), at.top())), QRectF(QPointF(room.left(), at.bottom()), room.bottomRight())};
        double most = 0.0;
        for (const QRectF &part : beside) {
            if (part.width() < room.width() * Useful || part.height() < room.height() * Useful || part.width() * part.height() <= most) continue;
            most = part.width() * part.height();
            free = part;
        }
        if (most <= 0.0 && !filling(front)) windows.append(front);
    }
    // A step for the title bar of what stands there already.
    const double all = double(windows.size());
    const double step = std::min({JoinStep, free.width() * 0.4 / all, free.height() * 0.4 / all});
    for (qsizetype i = 0; i < windows.size(); ++i) {
        KWin::Window *window = windows.at(i);
        const QSizeF kept = keptSize(room, window);
        const double own = kept.isValid() ? std::min({step, (room.width() - kept.width()) / all, (room.height() - kept.height()) / all}) : step;
        const QPointF by(own * double(i + 1), own * double(i + 1));
        const QSizeF most(free.width() - step * all, free.height() - step * all);
        const QSizeF size = QRectF(window->moveResizeGeometry()).size().boundedTo(most).expandedTo(QSizeF(window->minSize()));
        QRectF frame = fitted(room, QRectF(free.topLeft() + by, size), QSizeF(window->minSize()));
        if (kept.isValid())
            frame.moveTopLeft(holding(room, frame, kept));
        window->moveResize(KWin::RectF(frame));
        KWin::workspace()->raiseWindow(window);
    }
    if (front && !filling(front)) KWin::workspace()->raiseWindow(front);
}
}

void stepApart()
{
    // The lowest window of each spot, and how many stepped from it.
    QList<std::pair<KWin::Window *, int>> spots;
    const auto together = [](const KWin::Window *one, const KWin::Window *other) {
        if (one->isOnAllDesktops() || other->isOnAllDesktops()) return true;
        const auto desktops = one->desktops();
        return std::any_of(desktops.cbegin(), desktops.cend(), [other](auto *desktop) { return other->isOnDesktop(desktop); });
    };
    int stepped = 0;
    // From the lowest up: each further one stands lower and further right.
    const auto windows = KWin::workspace()->stackingOrder();
    for (KWin::Window *window : windows) {
        if (!window || window->isDeleted() || !window->isNormalWindow() || window->isInteractiveMove() || filling(window)) continue;
        const QRectF frame = window->moveResizeGeometry();
        const auto same = std::find_if(spots.begin(), spots.end(), [&](const auto &spot) {
            const QPointF at = QRectF(spot.first->moveResizeGeometry()).topLeft();
            return std::abs(at.x() - frame.x()) < 2.0 && std::abs(at.y() - frame.y()) < 2.0 && together(spot.first, window); });
        if (same == spots.end()) {
            spots.append({window, 0});
            continue;
        }
        const int at = ++same->second;
        const QPointF by((at % StepsInARow + at / StepsInARow) * StepPx, (at % StepsInARow) * StepPx);
        const QRectF room = roomOf(KWin::PlacementArea, window->output());
        window->moveResize(KWin::RectF(within(room, frame.translated(by), QSizeF(window->minSize()))));
        ++stepped;
    }
    if (stepped > 0) qInfo() << "Kadunce" << Revision << "steps" << stepped << "windows apart from the spot of others";
}

LeftPlaces::LeftPlaces(QObject *parent, std::function<bool(KWin::Window *)> held)
    : QObject(parent)
    , m_held(std::move(held))
{
    // Said before the panels' room is worked out; it is read once that is done.
    connect(KWin::workspace(), &KWin::Workspace::aboutToRearrange, this, &LeftPlaces::look, Qt::QueuedConnection);
    connect(KWin::workspace(), &KWin::Workspace::outputsChanged, this, &LeftPlaces::look);
    look();
    // Each window's place with displays that are not there now.
    KWin::PlacementTracker &tracker = *trackerOf(*KWin::workspace());
    const QList<Display> displays = m_sets.value(keyOf(tracker));
    for (const auto &set : std::as_const(placesOf(tracker))) {
        for (auto place = set.cbegin(); place != set.cend(); ++place) {
            const QString uuid = place->outputUuid;
            if (std::none_of(displays.cbegin(), displays.cend(), [&uuid](const Display &each) { return each.uuid == uuid; })
                && !m_cameFrom[uuid].contains(place.key())) m_cameFrom[uuid].append(place.key());
        }
    }
}

void LeftPlaces::look()
{
    if (!KWin::workspace()) return;
    QList<Display> displays;
    for (KWin::LogicalOutput *output : KWin::workspace()->outputs())
        displays.append({output->uuid(), output->name(), roomOf(KWin::MaximizeArea, output)});
    KWin::PlacementTracker &tracker = *trackerOf(*KWin::workspace());
    const QString now = keyOf(tracker), before = std::exchange(m_seen, now);
    m_sets.insert(now, displays);
    if (before.isEmpty() || before == now) return;
    const QList<Display> had = m_sets.value(before);
    // With the lid shut a monitor that blinks as it wakes leaves its windows on
    // the device's own display for that moment. They waited there for the
    // monitor and do not come back to it when the lid opens.
    const auto waited = [&](KWin::Window *window) {
        return std::any_of(displays.cbegin(), displays.cend(), [&](const Display &each) {
            return std::none_of(had.cbegin(), had.cend(), [&each](const Display &one) { return one.uuid == each.uuid; })
                && m_cameFrom.value(each.uuid).contains(window); });
    };
    for (const Display &gone : had) {
        if (std::any_of(displays.cbegin(), displays.cend(), [&gone](const Display &each) { return each.uuid == gone.uuid; })) continue;
        m_leftWith.insert(gone.uuid, gone.name);
        auto &from = m_cameFrom[gone.uuid];
        from.clear();
        const auto &places = placesOf(tracker);
        const auto set = places.constFind(before);
        if (set == places.cend()) continue;
        for (auto place = set->cbegin(); place != set->cend(); ++place)
            if (place->outputUuid == gone.uuid && !m_held(place.key()) && !waited(place.key())) from.append(place.key());
    }
}

QList<KWin::Window *> LeftPlaces::takeCameFrom(const QString &uuid)
{
    QList<KWin::Window *> windows;
    for (const auto &window : m_cameFrom.take(uuid))
        if (window && !window->isDeleted()) windows.append(window);
    return windows;
}

void LeftPlaces::correct(const QHash<KWin::Window *, QString> &homes, bool held)
{
    // As the session ends each application keeps the place it had.
    if (KWin::effects->sessionState() != KWin::SessionState::Normal) return;
    look();
    KWin::PlacementTracker &tracker = *trackerOf(*KWin::workspace());
    auto &sets = placesOf(tracker);
    const QString now = keyOf(tracker);
    auto &here = sets[now];
    // In stacking order, so that the title bar of each stays in reach.
    const auto windows = KWin::workspace()->stackingOrder();
    const QList<Display> there = m_sets.value(now);
    // None is left where no display shows it, mostly beyond the one it is on,
    // or larger than that: on another workspace it kept the place it had on
    // the Board there, and KWin brings only an edge of such a one into view.
    // Those join the ones in view on their display.
    struct Joining { QRectF room; QList<KWin::Window *> windows; };
    QMap<std::pair<QString, KWin::VirtualDesktop *>, Joining> joining;
    const auto desktopOf = [](const KWin::Window *window) {
        const auto desktops = window->desktops();
        return desktops.isEmpty() ? KWin::VirtualDesktopManager::self()->currentDesktop() : desktops.first();
    };
    int outside = 0;
    for (KWin::Window *window : windows) {
        if (there.isEmpty() || !window || window->isDeleted() || !window->isNormalWindow()) continue;
        const QRectF frame = window->moveResizeGeometry();
        const auto shows = [&frame](const Display &each) {
            const QRectF part = each.room.intersected(frame);
            return part.width() * part.height();
        };
        auto on = std::max_element(there.cbegin(), there.cend(), [&shows](const Display &one, const Display &other) { return shows(one) < shows(other); });
        const bool seen = shows(*on) > 0.0;
        if (seen && (filling(window) || on->room.contains(frame.center()))) {
            if (filling(window)) continue;
            QRectF stands = largerThan(on->room, frame) ? fitted(on->room, frame, QSizeF(window->minSize())) : frame;
            // One that has the size asked of it stands where it was left.
            if (const QSizeF kept = keptSize(on->room, window); kept.width() > stands.width() + 1.0 || kept.height() > stands.height() + 1.0) stands.moveTopLeft(holding(on->room, stands, kept));
            if (stands != frame) window->moveResize(KWin::RectF(stands));
            continue;
        }
        if (!seen) {
            // On the one KWin has it on, the nearest, not only the first there is.
            const auto *output = window->moveResizeOutput();
            const auto near = std::find_if(there.cbegin(), there.cend(), [output](const Display &each) { return output && each.uuid == output->uuid(); });
            on = near == there.cend() ? there.cbegin() : near;
        }
        if (window->isMinimized() || filling(window)) {
            window->moveResize(KWin::RectF(standsWhole(frame.size(), QSizeF(window->minSize()), on->room, outside++)));
            continue;
        }
        Joining &group = joining[{on->uuid, desktopOf(window)}];
        group.room = on->room;
        group.windows.append(window);
    }
    // Let go by the Board, one behind the others has not been seen either.
    if (held)
        for (const Display &display : there)
            for (KWin::VirtualDesktop *desktop : KWin::VirtualDesktopManager::self()->desktops()) joining[{display.uuid, desktop}].room = display.room;
    for (auto group = joining.cbegin(); group != joining.cend(); ++group) {
        QList<KWin::Window *> standing;
        for (KWin::Window *window : windows)
            if (window && !window->isDeleted() && window->isNormalWindow() && !window->isMinimized() && !group->windows.contains(window)
                && desktopOf(window) == group.key().second
                && group->room.contains(QRectF(window->moveResizeGeometry()).center())) standing.append(window);
        // The one in use there keeps its place, over the rest.
        KWin::Window *front = standing.isEmpty() ? nullptr : standing.last();
        QList<KWin::Window *> joins = group->windows;
        QList<QRectF> above;
        const auto stay = standing;
        for (auto at = stay.crbegin(); held && at != stay.crend(); ++at) {
            const QRectF frame = (*at)->moveResizeGeometry();
            if (*at != front && !filling(*at) && barCovered(group->room, frame, above)) {
                joins.append(*at);
                standing.removeOne(*at);
            } else {
                above.append(frame);
            }
        }
        if (joins.isEmpty()) continue;
        // Nor may those that join hide one lower down than where they start.
        for (KWin::Window *window : std::as_const(standing))
            if (held && window != front && !filling(window) && window->moveResizeGeometry().top() > group->room.top() + JoinStep - 24.0) joins.append(window);
        joinInView(group->room, joins, front);
    }
    // One still answering to its last size is remembered where it was.
    for (KWin::Window *window : windows) {
        const auto place = here.find(window);
        if (place == here.end()) continue;
        place->geometry = window->moveResizeGeometry();
        if (const auto *output = window->moveResizeOutput()) place->outputUuid = output->uuid();
    }
    const auto connected = [&there](const QString &uuid) {
        return std::any_of(there.cbegin(), there.cend(), [&uuid](const Display &each) { return each.uuid == uuid; });
    };
    int stood = 0, forgotten = 0;
    for (auto set = sets.begin(); set != sets.end(); ++set) {
        // One had only without Kadunce holds nothing it kept out of sight.
        if (set.key() == now || !m_sets.contains(set.key())) continue;
        const QList<Display> displays = m_sets.value(set.key());
        const auto named = [&displays](const QString &uuid) {
            return std::find_if(displays.cbegin(), displays.cend(), [&uuid](const Display &each) { return each.uuid == uuid; });
        };
        QHash<QString, int> onSpot;
        for (KWin::Window *window : windows) {
            const auto is = here.constFind(window);
            const bool fills = filling(window);
            // One in view on a display not there now goes back as KWin has it
            // where Kadunce has not held it since, or where it fills that.
            const auto was = set->find(window);
            if (const auto on = was == set->end() ? displays.cend() : named(was->outputUuid); (!homes.contains(window) || fills) && on != displays.cend()
                && on->room.contains(QRectF(was->geometry).center()) && !connected(on->uuid)) {
                const bool filled = was->fullscreen || was->maximize != KWin::MaximizeRestore || was->quickTile != KWin::QuickTileFlag::None;
                if (!filled && largerThan(on->room, QRectF(was->geometry)))
                    was->geometry = KWin::RectF(fitted(on->room, QRectF(was->geometry), QSizeF(window->minSize())));
                continue;
            }
            // Where nothing is known KWin moves it only off a display that has gone.
            const bool had = set->remove(window);
            if (is == here.cend()) continue;
            auto to = named(is->outputUuid);
            const auto home = std::find_if(displays.cbegin(), displays.cend(), [&](const Display &each) {
                return each.name == homes.value(window) || m_cameFrom.value(each.uuid).contains(window); });
            if (home != displays.cend()) to = home;
            else if (to != displays.cend()) to = displays.cend();
            else to = displays.cbegin();
            // One that fills its display does so on any, as KWin has it.
            if (to == displays.cend() || !window->isNormalWindow() || fills) {
                forgotten += had ? 1 : 0;
                continue;
            }
            const auto desktops = window->desktops();
            int &before = onSpot[to->uuid + (desktops.isEmpty() ? QString() : desktops.first()->id())];
            auto place = *is;
            place.outputUuid = to->uuid;
            place.geometry = KWin::RectF(standsWhole(QRectF(place.geometry).size(), QSizeF(window->minSize()), to->room, before++));
            set->insert(window, place);
            ++stood;
        }
    }
    qInfo() << "Kadunce" << Revision << "corrects the places KWin remembers for" << sets.size() - 1 << "other sets of displays:" << stood
            << "stand whole there," << forgotten << "forgotten";
}
}
