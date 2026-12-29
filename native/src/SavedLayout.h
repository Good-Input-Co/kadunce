/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "BoardBooks.h"
#include "LaunchIdentity.h"
#include <QHash>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>

// Saved layouts: a named desk a driving program keeps, made of groups of
// applications on one workspace, each standing alone or as one Stack.
// Kadunce reads the desk it shows into groups, and arranges a desk from
// groups as the requester launches what is not running. Values only: no
// KWin pointers or timers; the effect reads windows into these.
namespace Kadunce::SavedLayouts
{
// A pane's shape in its layout, in shares of the room its display gives
// panes (BentoRect's own numbers).
struct Shape {
    double x = 0.0;
    double y = 0.0;
    double width = 0.0;
    double height = 0.0;

    bool operator==(const Shape &) const = default;
    // A shape a pane can stand in: some room, all of it on the display.
    [[nodiscard]] bool stands() const
    {
        return width > 0.0 && height > 0.0 && x >= -0.0001 && y >= -0.0001
            && x + width <= 1.0001 && y + height <= 1.0001;
    }
    [[nodiscard]] bool overlaps(const Shape &other) const
    {
        return x < other.x + other.width - 0.002 && other.x < x + width - 0.002
            && y < other.y + other.height - 0.002 && other.y < y + height - 0.002;
    }
};

// One group: a lone application, or a Stack's applications front first.
// Where it stood is kept with it: its display by name, and for a pane of a
// layout its shape there. A group kept before places were has neither, and
// stands on the display in use as a card.
struct Group {
    QStringList apps;
    bool stack = false;
    QString display;
    bool pane = false;
    Shape shape;
    // On a Board, which of its runs of books it stands in, from the left; its
    // shape then goes on past the display for one out of view.
    int run = -1;
    // Where its front window was drawn, in shares of its display: for a
    // picture of the desk only, and no part of where anything is put.
    Shape picture;
    // Whether it was the one seen on its display: a pane in view, the card in use
    // where the display showed a card, a window in view anywhere else.
    bool shown = false;

    bool operator==(const Group &) const = default;
};

// One entry of a desk as it is read: its windows' desktop ids, and where
// the entry stands.
struct Entry {
    QStringList apps;
    QString display;
    bool pane = false;
    Shape shape;
    Shape picture;
    bool shown = false;
    int run = -1;
};

// No desk has more windows than this; a longer request is cut.
constexpr int MaximumApps = 64;

// The groups of a desk read from its entries, in order. Each entry is a
// lone card, a Stack front first, or a window that is not a card, as the
// desktop ids of its windows; a window with no desktop id reads as empty
// and is left out. An application appears as often as it has windows, and a
// Stack left with one window stands alone.
inline QList<Group> deskGroups(const QList<Entry> &entries)
{
    QList<Group> groups;
    for (const auto &entry : entries) {
        Group group;
        group.display = entry.display;
        group.pane = entry.pane && (entry.run >= 0 ? entry.shape.width > 0.0 && entry.shape.height > 0.0 : entry.shape.stands());
        if (group.pane) group.run = entry.run;
        if (group.pane) group.shape = entry.shape;
        if (entry.picture.width > 0.0 && entry.picture.height > 0.0) group.picture = entry.picture;
        group.shown = entry.shown;
        for (const auto &app : entry.apps)
            if (!LaunchIdentity::normalized(app).isEmpty()) group.apps.append(app);
        if (group.apps.isEmpty()) continue;
        group.stack = group.apps.size() > 1;
        groups.append(group);
    }
    return groups;
}

inline QList<Group> deskGroups(const QList<QStringList> &entries)
{
    QList<Entry> placed;
    for (const auto &apps : entries) placed.append({apps, QString(), false, {}, {}});
    return deskGroups(placed);
}

// A display a layout was saved on goes by the connector it was plugged
// into, which changes when the same monitor moves to another port. A name
// not connected now stands for the one connected display of the same kind
// (built into the device, or plugged in) that the layout does not already
// use, when the layout misses only one of that kind. Empty when none or
// several could be meant.
inline bool builtInDisplay(const QString &name)
{
    return name.startsWith(QStringLiteral("eDP"), Qt::CaseInsensitive) || name.startsWith(QStringLiteral("LVDS"), Qt::CaseInsensitive)
        || name.startsWith(QStringLiteral("DSI"), Qt::CaseInsensitive);
}

inline QString displayStandingFor(const QString &saved, const QStringList &connected, const QStringList &layoutDisplays)
{
    if (saved.isEmpty() || connected.contains(saved)) return saved;
    const bool builtIn = builtInDisplay(saved);
    QSet<QString> missing;
    for (const auto &name : layoutDisplays)
        if (!name.isEmpty() && builtInDisplay(name) == builtIn && !connected.contains(name)) missing.insert(name);
    QStringList free;
    for (const auto &name : connected)
        if (builtInDisplay(name) == builtIn && !layoutDisplays.contains(name)) free.append(name);
    return missing.size() == 1 && free.size() == 1 ? free.first() : QString();
}

inline QVariantMap toVariant(const Group &group)
{
    QVariantMap map{{QStringLiteral("apps"), group.apps}, {QStringLiteral("stack"), group.stack}};
    if (!group.display.isEmpty()) map.insert(QStringLiteral("display"), group.display);
    if (group.pane) {
        map.insert(QStringLiteral("pane"), true);
        map.insert(QStringLiteral("x"), group.shape.x);
        map.insert(QStringLiteral("y"), group.shape.y);
        map.insert(QStringLiteral("width"), group.shape.width);
        map.insert(QStringLiteral("height"), group.shape.height);
        if (group.run >= 0) map.insert(QStringLiteral("run"), group.run);
    }
    if (group.picture.width > 0.0 && group.picture.height > 0.0) {
        map.insert(QStringLiteral("pictureX"), group.picture.x);
        map.insert(QStringLiteral("pictureY"), group.picture.y);
        map.insert(QStringLiteral("pictureWidth"), group.picture.width);
        map.insert(QStringLiteral("pictureHeight"), group.picture.height);
    }
    if (group.shown) map.insert(QStringLiteral("shown"), true);
    return map;
}

// The groups a requester sent. Blank ids are dropped, an application stands
// for one window each time it is named, and a group that is not a Stack but names
// several applications stands each of them alone, in order. A group keeps
// its display, and its shape when it is a pane with one it can stand in;
// applications stood alone out of one group share its display and are cards.
inline QList<Group> groupsFrom(const QList<QVariantMap> &requested)
{
    QList<Group> groups;
    int count = 0;
    for (const auto &value : requested) {
        Group group;
        for (const auto &app : value.value(QStringLiteral("apps")).toStringList()) {
            if (LaunchIdentity::normalized(app).isEmpty() || count >= MaximumApps) continue;
            ++count;
            group.apps.append(app.trimmed());
        }
        if (group.apps.isEmpty()) continue;
        group.display = value.value(QStringLiteral("display")).toString().trimmed();
        const Shape shape{value.value(QStringLiteral("x")).toDouble(), value.value(QStringLiteral("y")).toDouble(),
                          value.value(QStringLiteral("width")).toDouble(), value.value(QStringLiteral("height")).toDouble()};
        bool onBoard = false;
        const int run = value.value(QStringLiteral("run")).toInt(&onBoard);
        const bool finite = std::isfinite(shape.x) && std::isfinite(shape.y) && std::isfinite(shape.width) && std::isfinite(shape.height);
        onBoard = onBoard && finite && run >= 0 && run < MaximumApps && shape.width > 0.0 && shape.height > 0.0;
        if (value.value(QStringLiteral("pane")).toBool() && (onBoard || (finite && shape.stands()))) {
            group.pane = true;
            group.run = onBoard ? run : -1;
            group.shape = shape;
        }
        const Shape picture{value.value(QStringLiteral("pictureX")).toDouble(), value.value(QStringLiteral("pictureY")).toDouble(),
                            value.value(QStringLiteral("pictureWidth")).toDouble(),
                            value.value(QStringLiteral("pictureHeight")).toDouble()};
        if (picture.width > 0.0 && picture.height > 0.0) group.picture = picture;
        group.shown = value.value(QStringLiteral("shown")).toBool();
        if (group.apps.size() == 1 || (value.value(QStringLiteral("stack")).toBool() && group.apps.size() > 1)) {
            group.stack = group.apps.size() > 1;
            groups.append(group);
            continue;
        }
        for (const auto &app : std::as_const(group.apps)) groups.append({{app}, false, group.display, false, {}, -1, {}});
    }
    return groups;
}

// An application window already open, as the requester's desk is matched
// against the windows there are.
struct OpenWindow {
    QString appId;
    QString windowId;
    // It stands on another workspace, and stays there while its application
    // opens another window for the layout.
    bool elsewhere = false;
};

// One application of the layout and the window that stands for it.
struct Slot {
    enum class State {
        // Waiting for the requester to launch it.
        Waiting,
        // Its first window has opened and is not yet admitted.
        Arriving,
        // A window to bring to its place.
        Ready,
        Placed,
        // Its window came and could not be placed.
        Failed,
        // Never came.
        Missed,
    };

    QString appId;
    int group = 0;
    // Its place in its group's Stack, from the front.
    int position = 0;
    QString windowId;
    State state = State::Waiting;
    // While it waits, the application's window on another workspace, brought
    // over should no other one open.
    QString elsewhere;
    // A further window of an application that has a place before it.
    bool further = false;
    // Its window was open on this workspace as the layout began.
    bool here = false;

    bool operator==(const Slot &) const = default;
};

struct Plan {
    QList<Group> groups;
    QList<Slot> places;
    // Desktop ids the requester launches, one for each window to open.
    QStringList launch;
    // Of those, the ones to open another window of an application that has
    // one, on another workspace or in this layout.
    QStringList again;
    QStringList alreadyOpen;
};

// How `groups` is arranged from the windows open now, `open` front-most
// first. An application with a window on this workspace uses its front-most
// one, then the next for each further time it is named; any other is launched
// and waited for, whatever it has open elsewhere.
inline Plan planArrangement(const QList<Group> &groups, const QList<OpenWindow> &open)
{
    Plan plan;
    plan.groups = groups;
    QSet<QString> taken;
    for (int g = 0; g < groups.size(); ++g) {
        for (int position = 0; position < groups.at(g).apps.size(); ++position) {
            Slot slot;
            slot.appId = groups.at(g).apps.at(position);
            slot.group = g;
            slot.position = position;
            for (const auto &window : open) {
                if (window.windowId.isEmpty() || taken.contains(window.windowId)
                    || !LaunchIdentity::matches(slot.appId, window.appId)) continue;
                if (window.elsewhere) {
                    if (slot.elsewhere.isEmpty()) slot.elsewhere = window.windowId;
                    continue;
                }
                slot.elsewhere.clear();
                slot.windowId = window.windowId;
                slot.state = Slot::State::Ready;
                slot.here = true;
                taken.insert(window.windowId);
                break;
            }
            (slot.state == Slot::State::Ready ? plan.alreadyOpen : plan.launch).append(slot.appId);
            slot.further = std::any_of(plan.places.cbegin(), plan.places.cend(), [&slot](const Slot &earlier) {
                return LaunchIdentity::matches(slot.appId, earlier.appId); });
            if (!slot.elsewhere.isEmpty()) taken.insert(slot.elsewhere);
            if (slot.state == Slot::State::Waiting && (slot.further || !slot.elsewhere.isEmpty())) plan.again.append(slot.appId);
            plan.places.append(slot);
        }
    }
    return plan;
}

// The shapes a display's panes take: each pane group of `onDisplay` whose
// front window is placed, with its shape. Nothing when no pane group of it
// came, or when two of the shapes would lie over each other, so that a
// layout is stood whole or left as its display laid it out.
struct PaneShape {
    QString windowId;
    Shape shape;

    bool operator==(const PaneShape &) const = default;
};

inline QList<PaneShape> paneShapes(const QList<Group> &groups, const QSet<int> &onDisplay,
                                   const QHash<int, QString> &fronts)
{
    QList<PaneShape> shapes;
    for (int g = 0; g < groups.size(); ++g) {
        if (!onDisplay.contains(g) || !groups.at(g).pane) continue;
        const QString window = fronts.value(g);
        // A pane that never came leaves a hole no other pane was asked to fill.
        if (window.isEmpty()) return {};
        for (const auto &other : std::as_const(shapes))
            if (other.shape.overlaps(groups.at(g).shape)) return {};
        shapes.append({window, groups.at(g).shape});
    }
    return shapes;
}

// A place kept of a Board, by its front window, dealt into books: those of a
// run at the same distance along it are one book, from the top. What is shared
// out is shares of the view, gaps and all, so a saved shape, which leaves the
// gaps out, is given its part of them back.
struct BoardPlace {
    Board::WindowId window = Board::NoWindow;
    int run = -1;
    Shape shape;
};

inline QPair<Board::BookList, QList<qsizetype>> boardColumns(QList<BoardPlace> places, int most, bool alone)
{
    // Kept before runs were, a layout is one run, those with no shape after
    // the rest; where windows open alone each of those is one of its own.
    const bool runsKept = std::any_of(places.cbegin(), places.cend(), [](const BoardPlace &place) { return place.run >= 0; });
    int last = 0;
    for (const BoardPlace &place : std::as_const(places)) last = std::max(last, place.run);
    double end = 1.0;
    for (BoardPlace &place : places) {
        if (place.run >= 0) continue;
        const bool shaped = place.shape.width > 0.0;
        place.run = !runsKept && (shaped || !alone) ? 0 : ++last;
        if (shaped) continue;
        place.shape = {end, 0.0, 1.0 / std::max(1, most), 1.0};
        end += 1.0;
    }
    constexpr double Near = 0.01;
    std::stable_sort(places.begin(), places.end(), [](const BoardPlace &a, const BoardPlace &b) {
        if (a.run != b.run) return a.run < b.run;
        return a.shape.x < b.shape.x;
    });
    const auto withGaps = [](const auto &all, qsizetype count, const auto &share) {
        double sum = 0.0;
        for (qsizetype i = 0; i < count; ++i) sum += share(all[i]);
        const double gap = count > 1 ? (1.0 - sum) / double(count - 1) : 0.0;
        return gap > 0.0 && gap < 0.03 ? gap : 0.0;
    };
    Board::BookList columns;
    QList<qsizetype> runs;
    for (qsizetype i = 0; i < places.size();) {
        const int run = places.at(i).run;
        Board::BookList books;
        while (i < places.size() && places.at(i).run == run) {
            const double x = places.at(i).shape.x;
            QList<BoardPlace> rows;
            while (i < places.size() && places.at(i).run == run && places.at(i).shape.x < x + Near) rows.append(places.at(i++));
            std::stable_sort(rows.begin(), rows.end(), [](const BoardPlace &a, const BoardPlace &b) { return a.shape.y < b.shape.y; });
            const double gap = withGaps(rows, rows.size(), [](const BoardPlace &place) { return place.shape.height; });
            double sum = 0.0;
            for (const BoardPlace &row : std::as_const(rows)) sum += row.shape.height + gap;
            Board::Book book{rows.first().shape.width, {}};
            for (const BoardPlace &row : std::as_const(rows))
                book.rows.append(Board::Row{row.window, rows.size() == 1 ? 1.0 : (row.shape.height + gap) / sum});
            books.append(book);
        }
        const double gap = withGaps(books, std::min<qsizetype>(most, books.size()), [](const Board::Book &book) { return book.width; });
        for (Board::Book &book : books) book.width = (book.width + gap) / (1.0 + gap);
        runs.append(books.size());
        columns.append(books);
    }
    return {columns, runs};
}

// A place on a Board: its windows, front first, and where it stood there.
struct Stood {
    QStringList windows;
    int run = -1;
    Shape shape;
    bool shown = false;
};

// The places of `board` that hold any of `wanted`, with those windows alone.
[[nodiscard]] inline QList<Stood> stoodOf(const QList<Stood> &board, const QSet<QString> &wanted)
{
    QList<Stood> result;
    for (Stood place : board) {
        place.windows.removeIf([&wanted](const QString &id) { return !wanted.contains(id); });
        if (!place.windows.isEmpty()) result.append(place);
    }
    return result;
}

// Whether two readings of a Board are the same places at the same sizes, in
// the same views, wherever the view then looks.
[[nodiscard]] inline bool standsTheSame(const QList<Stood> &one, const QList<Stood> &other)
{
    const auto near = [](double a, double b) { return std::abs(a - b) < .002; };
    if (one.size() != other.size()) return false;
    for (qsizetype i = 0; i < one.size(); ++i) {
        const Stood &a = one.at(i), &b = other.at(i);
        if (a.windows != b.windows || !near(a.shape.y, b.shape.y) || !near(a.shape.width, b.shape.width) || !near(a.shape.height, b.shape.height)
            || (i > 0 && (a.run == one.at(i - 1).run) != (b.run == other.at(i - 1).run))) return false;
    }
    return true;
}

// The windows an arrangement brought over from other workspaces, each with
// where it came from, while they can still be put back.
struct BroughtOver {
    struct Each {
        QString windowId;
        QStringList desktops;
        QString display;
        bool minimized = false;
        // The Stack it stood in there, front to back, itself among them.
        QStringList stack;
        // Where one no Board or Stack held stood, if it was such.
        QRectF frame;
        // The display the layout stood it on. Taken to another by hand since,
        // it stays there.
        QString stands;
    };
    QString token;
    // The layout's own workspace, where they stand now.
    QString desktop;
    QList<Each> windows;
    // Every Board they came from, on another workspace or display, whole, as it stood before the first left,
    // what the arrangement left there, whether its workspace was shown since,
    // and whether another was shown as its windows went back.
    struct Board { QString desktop; QString display; QList<Stood> places; std::optional<QList<Stood>> left; bool shown = false; bool away = false; };
    QList<Board> boards;

    // An empty workspace one of them goes back to is still wanted.
    [[nodiscard]] bool wants(const QString &desktopId) const
    {
        return std::any_of(windows.cbegin(), windows.cend(), [&desktopId](const Each &each) { return each.desktops.contains(desktopId); });
    }
};

// One arrangement while it brings its windows to their places.
class LayoutRun
{
public:
    LayoutRun(QString token, Plan plan)
        : m_token(std::move(token))
        , m_groups(std::move(plan.groups))
        , m_slots(std::move(plan.places))
    {
    }

    [[nodiscard]] const QString &token() const { return m_token; }
    [[nodiscard]] const QList<Group> &groups() const { return m_groups; }
    // The window standing in front for a group, once it is placed.
    [[nodiscard]] QString frontOf(int group) const
    {
        const Slot *front = nullptr;
        for (const auto &slot : m_slots)
            if (slot.group == group && slot.state == Slot::State::Placed && (!front || slot.position < front->position))
                front = &slot;
        return front ? front->windowId : QString();
    }
    [[nodiscard]] const QList<Slot> &places() const { return m_slots; }

    // A launched application's first window has opened: it stands for its
    // application, and later windows find nothing to claim.
    bool claim(const QString &appIdentity, const QString &windowId)
    {
        if (windowId.isEmpty() || holds(windowId)) return false;
        for (auto &slot : m_slots) {
            if (slot.state != Slot::State::Waiting || !LaunchIdentity::matches(slot.appId, appIdentity)) continue;
            slot.windowId = windowId;
            slot.state = Slot::State::Arriving;
            // The one it has elsewhere may still come over for a further place.
            const QString elsewhere = std::exchange(slot.elsewhere, QString());
            const auto further = std::find_if(m_slots.begin(), m_slots.end(), [&appIdentity](const Slot &each) {
                return each.state == Slot::State::Waiting && each.elsewhere.isEmpty() && LaunchIdentity::matches(each.appId, appIdentity); });
            if (further != m_slots.end()) further->elsewhere = elsewhere;
            return true;
        }
        return false;
    }

    // The applications still to open another window than the one they have
    // on another workspace.
    [[nodiscard]] QList<Slot> opensAnother() const
    {
        QList<Slot> result;
        for (const auto &slot : m_slots)
            if (slot.state == Slot::State::Waiting && !slot.elsewhere.isEmpty()) result.append(slot);
        return result;
    }

    // The further windows still to open, with none to bring over, of
    // applications whose first has come.
    [[nodiscard]] QList<Slot> opensFurther() const
    {
        QList<Slot> result;
        for (const auto &slot : m_slots) {
            if (slot.state != Slot::State::Waiting || !slot.further || !slot.elsewhere.isEmpty()) continue;
            const bool first = std::none_of(m_slots.cbegin(), m_slots.cend(), [&slot](const Slot &each) {
                return !each.further && each.state == Slot::State::Waiting && LaunchIdentity::matches(each.appId, slot.appId); });
            if (first) result.append(slot);
        }
        return result;
    }
    // It opens no further one.
    void doWithout(const Slot &without)
    {
        for (auto &slot : m_slots)
            if (slot.state == Slot::State::Waiting && slot.group == without.group && slot.position == without.position) slot.state = Slot::State::Missed;
    }

    // It opened none: the one it has comes over.
    bool bringOver(const QString &windowId)
    {
        for (auto &slot : m_slots) {
            if (windowId.isEmpty() || slot.state != Slot::State::Waiting || slot.elsewhere != windowId || holds(windowId)) continue;
            slot.windowId = std::exchange(slot.elsewhere, QString());
            slot.state = Slot::State::Ready;
            return true;
        }
        return false;
    }

    // When the run began, and when an application called the window it has
    // forward instead of opening another, by that window.
    qint64 startedMs = 0;
    // When a window last came for it.
    qint64 cameMs = 0;
    // Held while applications may call windows forward, and let go with the run at the latest.
    std::shared_ptr<void> whileItLasts;
    QHash<QString, qint64> calledForward;
    void called(const QString &windowId, qint64 now)
    {
        if (!calledForward.contains(windowId)) calledForward.insert(windowId, now);
    }

    // A claimed window is admitted and can go to its place.
    bool admitted(const QString &windowId)
    {
        Slot *slot = find(windowId);
        if (!slot || slot->state != Slot::State::Arriving) return false;
        slot->state = Slot::State::Ready;
        return true;
    }

    // The windows still to bring to their places.
    [[nodiscard]] QList<Slot> ready() const
    {
        QList<Slot> result;
        for (const auto &slot : m_slots)
            if (slot.state == Slot::State::Ready) result.append(slot);
        return result;
    }

    // A ready window went to its place, or could not; true the first time,
    // so each application is reported once.
    bool settle(const QString &windowId, bool placed)
    {
        Slot *slot = find(windowId);
        if (!slot || slot->state != Slot::State::Ready) return false;
        slot->state = placed ? Slot::State::Placed : Slot::State::Failed;
        return true;
    }

    // The wait is over, or was cancelled: what has not come is missed.
    // Windows already ready still go to their places.
    void expire()
    {
        for (auto &slot : m_slots)
            if (slot.state == Slot::State::Waiting || slot.state == Slot::State::Arriving)
                slot.state = Slot::State::Missed;
    }

    [[nodiscard]] bool finished() const
    {
        return std::none_of(m_slots.cbegin(), m_slots.cend(), [](const Slot &slot) {
            return slot.state == Slot::State::Waiting || slot.state == Slot::State::Arriving
                || slot.state == Slot::State::Ready;
        });
    }

    [[nodiscard]] int placed() const { return countOf({Slot::State::Placed}); }
    // Never came, or came and could not be placed.
    [[nodiscard]] int missed() const { return countOf({Slot::State::Missed, Slot::State::Failed}); }

    // The placed windows as the row should hold them, group by group: a
    // Stack's windows front first in one entry, a lone window in its own.
    // A Stack with one window placed so far is an entry of one.
    // `only`, when given, names the groups wanted: one display's.
    [[nodiscard]] QList<QStringList> entries(const QSet<int> &only) const { return entries(&only); }
    [[nodiscard]] QList<QStringList> entries(const QSet<int> *only = nullptr) const
    {
        QList<QStringList> result;
        for (int g = 0; g < m_groups.size(); ++g) {
            if (only && !only->contains(g)) continue;
            QList<Slot> members;
            for (const auto &slot : m_slots)
                if (slot.group == g && slot.state == Slot::State::Placed) members.append(slot);
            std::sort(members.begin(), members.end(),
                      [](const Slot &a, const Slot &b) { return a.position < b.position; });
            QStringList ids;
            for (const auto &member : std::as_const(members)) ids.append(member.windowId);
            if (ids.isEmpty()) continue;
            if (m_groups.at(g).stack) result.append(ids);
            else for (const auto &id : std::as_const(ids)) result.append(QStringList{id});
        }
        return result;
    }

    // One group's placed windows, front first, with where it stood on a Board.
    using Stood = SavedLayouts::Stood;
    [[nodiscard]] QList<Stood> stood(const QSet<int> &wanted) const
    {
        // Displays kept apart that share one now follow one another: a run
        // of one is never a run of the other.
        QList<Stood> result;
        QStringList displays;
        for (int g = 0; g < m_groups.size(); ++g) {
            const Group &group = m_groups.at(g);
            if (!wanted.contains(g)) continue;
            if (!displays.contains(group.display)) displays.append(group.display);
            const int run = group.run < 0 ? -1 : group.run + MaximumApps * int(displays.indexOf(group.display));
            for (const QStringList &ids : entries({g}))
                result.append({ids, run, group.pane ? group.shape : Shape{}, group.shown});
        }
        return result;
    }

    [[nodiscard]] std::optional<Slot> slotFor(const QString &windowId) const
    {
        for (const auto &slot : m_slots)
            if (slot.windowId == windowId) return slot;
        return std::nullopt;
    }

private:
    [[nodiscard]] bool holds(const QString &windowId) const
    {
        return std::any_of(m_slots.cbegin(), m_slots.cend(),
                           [&](const Slot &slot) { return slot.windowId == windowId; });
    }

    Slot *find(const QString &windowId)
    {
        for (auto &slot : m_slots)
            if (!windowId.isEmpty() && slot.windowId == windowId) return &slot;
        return nullptr;
    }

    [[nodiscard]] int countOf(std::initializer_list<Slot::State> states) const
    {
        return int(std::count_if(m_slots.cbegin(), m_slots.cend(), [&](const Slot &slot) {
            return std::find(states.begin(), states.end(), slot.state) != states.end();
        }));
    }

    QString m_token;
    QList<Group> m_groups;
    QList<Slot> m_slots;
};
} // namespace Kadunce::SavedLayouts
