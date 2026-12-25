/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <QHash>
#include <QList>
#include <QRectF>
#include <QSet>
#include <QSharedPointer>
#include <QSizeF>

#include <algorithm>
#include <cmath>
#include <optional>

namespace Kadunce::Board
{
using WindowId = quint64;
inline constexpr WindowId NoWindow = 0;

// How a Board is shared out when every view of it is whole. A Board is made of
// runs of books side by side, each run apart from the next. Its display shows
// `most` books of a run at once and turns by one book: the first and second,
// then the second and third. Whichever it shows always add up to the display,
// so the widths along a run repeat: with two in view, sizing one gives the
// books on both its sides the width that is left. A run of fewer fills one
// view. A book holds one window, or several one above another. Nothing here
// knows where a view is drawn: BoardLayout.h makes places of it.
struct Row {
    WindowId window = NoWindow;
    double height = 1.0; // its share of the book
};
struct Book {
    double width = 1.0; // its share of the view
    QList<Row> rows;
    // Put away, and laid among the rest only to be seen in Spread.
    bool asleep = false;
};
using BookList = QList<Book>;
struct BookHome;
// How a book with a view to itself stands there: its size in shares of the
// view, and what of the room left over is on its left and above it. 0 stands
// it at that edge, 1 at the other and a half in the middle.
struct Stand {
    QSizeF size = QSizeF(1.0, 1.0);
    double x = 0.5;
    double y = 0.5;
    [[nodiscard]] bool operator==(const Stand &) const = default;
};
// One run.
struct BookView {
    BookList books;
    // What the run was before any of it was minimized, while nothing else in
    // it has changed. Those put away hold the same one, and so do the runs it
    // had to be parted into meanwhile.
    QSharedPointer<const BookHome> home;
    // Asked for as a view of its own: nothing is joined to it unasked.
    bool own = false;
    // It went on from the run before it, until something was set between.
    bool cut = false;
};
struct BookHome {
    BookList books;
    bool own = false;
    bool cut = false;
};

class Books
{
public:
    // Where a window stands: its run, its book there, its row in that.
    struct At {
        qsizetype view = 0;
        qsizetype book = 0;
        qsizetype row = 0;
    };

    // How many books a view of a display holds. A book is at least as wide as
    // half a 27 inch monitor, and never slimmer than three to four. A display
    // wider than it is tall holds two at the least, one taller than it is
    // wide holds one. The whole display counts, not what panels leave of it.
    [[nodiscard]] static int measure(QSizeF display, double gap = 10.0)
    {
        if (display.height() > display.width()) return 1;
        for (int most = 2;; ++most) {
            const double book = (display.width() - gap * (most + 2)) / (most + 1);
            if (book < ComfortableWidth || book < Slimmest * (display.height() - 2.0 * gap)) return most;
        }
    }

    Books() = default;
    Books(QSizeF view, double gap, int most)
        : m_view(view)
        , m_gap(gap)
        , m_most(std::max(1, most))
    {
    }

    [[nodiscard]] int most() const { return m_most; }
    // How a window opens: beside what is in view while there is useful room,
    // beside it down to an even share, or in a view of its own. Nothing
    // already in place moves for it, and the part of the view a person left
    // empty beside the only book there is taken first, but not by one that is
    // to stand apart.
    enum class Opens { AsFits, Beside, Alone, Apart };
    void setOpens(Opens opens) { m_opens = opens; }
    [[nodiscard]] Opens opens() const { return m_opens; }
    [[nodiscard]] QSizeF view() const { return m_view; }
    // Whether a book with a view to itself may be sized and placed by hand.
    // Else it fills the view, or on one that holds three books or more stands
    // two wide.
    void setSizesAlone(bool sizes) { m_sizesAlone = sizes; }
    [[nodiscard]] bool sizesAlone() const { return m_sizesAlone; }
    [[nodiscard]] bool isLone(qsizetype view) const
    {
        const BookList &books = m_views[view].books;
        return books.size() == 1 && !books.first().asleep;
    }
    // And one window is all there is in it.
    [[nodiscard]] bool isAlone(qsizetype view) const { return isLone(view) && m_views[view].books.first().rows.size() == 1; }
    // What a person gave the book there, whichever of its windows has it.
    [[nodiscard]] std::optional<Stand> given(qsizetype view) const
    {
        if (!isLone(view)) return std::nullopt;
        for (const Row &row : m_views[view].books.first().rows)
            if (const auto has = m_alone.constFind(row.window); has != m_alone.cend()) return *has;
        return std::nullopt;
    }
    // How it stands: no smaller than its apps need, and one that holds
    // several windows as high as the view.
    [[nodiscard]] Stand stand(qsizetype view) const
    {
        const Book &book = m_views[view].books.first();
        const double least = std::min(1.0, needsWidth(book));
        const auto has = m_sizesAlone ? given(view) : std::nullopt;
        if (!has) return Stand{QSizeF(m_most > 2 ? std::max(2.0 / m_most, least) : 1.0, 1.0)};
        const double high = isAlone(view) ? std::clamp(has->size.height(), std::min(1.0, needsHeight(book.rows.first().window)), 1.0) : 1.0;
        return Stand{QSizeF(std::clamp(has->size.width(), least, 1.0), high), has->x, has->y};
    }
    // As it was saved, whether or not it may be sized here.
    void keepAlone(WindowId window, const Stand &stand) { m_alone.insert(window, stand); }
    bool standAlone(WindowId window, const Stand &stand)
    {
        const auto at = find(window);
        if (!m_sizesAlone || !at || !isLone(at->view)) return false;
        for (const Row &row : m_views[at->view].books.first().rows) m_alone.remove(row.window);
        m_alone.insert(window, stand);
        return true;
    }
    // Where a key takes a window alone in its view: to the half on that side,
    // from the other half by way of one in the middle, or straight across from
    // one quarter to the other. Up and down it goes between a half at a side
    // and its quarters, and up from the top one, or from the middle, it has all
    // of the view. None where it has no further to go.
    [[nodiscard]] std::optional<Stand> stepped(WindowId window, bool across, bool after) const
    {
        const auto at = find(window);
        if (!m_sizesAlone || !at || !isAlone(at->view)) return std::nullopt;
        const Stand now = stand(at->view);
        const double to = after ? 1.0 : 0.0;
        const bool aside = now.size.width() < 1.0 - Slack && now.x != 0.5;
        const bool upright = now.size.height() < 1.0 - Slack && now.y != 0.5;
        if (across) {
            if (aside && now.x == to) return std::nullopt;
            if (aside && !upright) return Stand{QSizeF(0.5, 1.0), 0.5, 0.5};
            if (needsWidth(m_views[at->view].books.first()) > 1.0 - Slack) return std::nullopt;
            return Stand{QSizeF(0.5, upright ? 0.5 : 1.0), to, upright ? now.y : 0.5};
        }
        const bool lower = aside && !upright && needsHeight(window) <= 1.0 - Slack;
        if (!lower && (!aside || !upright || now.y == to)) {
            const bool part = now.size.width() < 1.0 - Slack || now.size.height() < 1.0 - Slack;
            return !after && part ? std::optional(Stand{}) : std::nullopt;
        }
        if (upright) return Stand{QSizeF(now.size.width(), 1.0), now.x, 0.5};
        return Stand{QSizeF(now.size.width(), 0.5), now.x, to};
    }
    [[nodiscard]] bool canWiden(WindowId window) const
    {
        const auto at = find(window);
        return at && (isLone(at->view) ? m_sizesAlone : m_views[at->view].books.size() > 1);
    }
    // Gives a window's book that share of the view, by the line beside it.
    bool widen(WindowId window, double share)
    {
        if (!canWiden(window)) return false;
        const auto at = find(window);
        if (isLone(at->view)) {
            Stand wide = stand(at->view);
            wide.size.setWidth(share);
            return standAlone(window, wide);
        }
        const BookList &books = m_views[at->view].books;
        double left = 0.0;
        for (qsizetype i = 0; i < at->book; ++i) left += books[i].width;
        if (at->book + 1 < books.size()) (void)dragBook(at->view, at->book, left + share, 0.0);
        else (void)dragBook(at->view, at->book - 1, left + books[at->book].width - share, 0.0);
        return true;
    }
    [[nodiscard]] const QList<BookView> &views() const { return m_views; }
    [[nodiscard]] bool isAway(WindowId window) const { return m_away.contains(window); }
    [[nodiscard]] std::optional<At> find(WindowId window) const
    {
        for (qsizetype v = 0; v < m_views.size(); ++v) {
            const BookList &books = m_views[v].books;
            for (qsizetype b = 0; b < books.size(); ++b)
                for (qsizetype r = 0; r < books[b].rows.size(); ++r)
                    if (books[b].rows[r].window == window) return At{v, b, r};
        }
        return std::nullopt;
    }

    // Where a display may rest: at a book of a run, with as many beside it as
    // a view holds. Across, in views.
    struct Rest {
        double at = 0.0;
        qsizetype view = 0;
        qsizetype book = 0;
    };
    [[nodiscard]] QList<Rest> rests() const
    {
        QList<Rest> out;
        double from = 0.0;
        for (qsizetype v = 0; v < m_views.size(); ++v) {
            const BookList &books = m_views[v].books;
            double at = from;
            if (std::any_of(books.cbegin(), books.cend(), [](const Book &book) { return book.asleep; })) {
                // With one asleep among them no two views are alike: as many
                // from each book on as a view holds stand in its middle.
                qsizetype shown = 0;
                for (qsizetype b = 0; b < books.size(); ++b) {
                    double width = books[b].width;
                    qsizetype end = b + 1;
                    while (end < books.size() && end - b < m_most && width + books[end].width <= 1.0 + 1e-3) width += books[end++].width;
                    if (end > shown) out.append(Rest{at + (width - 1.0) / 2.0, v, b});
                    shown = std::max(shown, end);
                    at += books[b].width;
                }
                from = at;
                continue;
            }
            for (qsizetype b = 0; b < books.size(); ++b) {
                if (b == 0 || b + m_most <= books.size()) out.append(Rest{at, v, b});
                at += books[b].width;
            }
            from = at;
        }
        return out;
    }
    // Where a run begins, and with the count of them, how long the Board is.
    [[nodiscard]] double leftOf(qsizetype view) const
    {
        double left = 0.0;
        for (qsizetype v = 0; v < view; ++v)
            for (const Book &book : m_views[v].books) left += book.width;
        return left;
    }

    // The least size a window's app asks for.
    void setLeast(WindowId window, QSizeF least) { m_least.insert(window, least); }
    // What a book and a row need, as shares of the view. By hand a book goes
    // down to its apps' own least size; one that opens by itself is never
    // smaller than is useful, or than an even share where it opens beside.
    [[nodiscard]] double needsWidth(const Book &book, bool byItself = false) const
    {
        double need = !byItself ? LeastWidth : m_opens == Opens::Beside ? std::min(Useful.width(), m_view.width() / m_most) : Useful.width();
        for (const Row &row : book.rows) need = std::max(need, m_least.value(row.window).width() + m_gap);
        return need / m_view.width();
    }
    [[nodiscard]] double needsHeight(WindowId window, double least = LeastHeight) const
    {
        return std::max(least, m_least.value(window).height() + m_gap) / m_view.height();
    }
    // Whether the display can show it at all.
    [[nodiscard]] bool canHold(WindowId window) const { return canHold(m_least.value(window)); }
    [[nodiscard]] bool canHold(QSizeF needs) const
    {
        const QSizeF least = needs + QSizeF(m_gap, m_gap);
        return least.width() <= m_view.width() + 0.5 && least.height() <= m_view.height() + 0.5;
    }

    // A window opens right after `beside`, or at the end: it joins that run
    // while there is room, else it gets a view of its own. A view that stands
    // full already stays as it is, however much room the new one asks for.
    void open(WindowId window, WindowId beside)
    {
        if (find(window)) return;
        const Keeps keeps(*this, window);
        if (m_away.contains(window)) {
            comeBack(window);
            return;
        }
        m_opened.insert(window);
        if (m_views.isEmpty()) {
            insertView(0, window, m_opens >= Opens::Alone);
            return;
        }
        const At here = find(beside).value_or(At{m_views.size() - 1, m_views.last().books.size() - 1, 0});
        if (m_opens != Opens::Apart && takeEmpty(window, here.view)) return;
        if (m_opens >= Opens::Alone) {
            placeAlone(window, here, true, true);
            return;
        }
        BookList joined = m_views[here.view].books;
        if (joined.size() < m_most) {
            joined.insert(here.book + 1, single(window));
            if (shape(joined, true)) {
                m_views[here.view] = changed(here.view, joined);
                return;
            }
        } else if (m_most == 1 && joined.first().rows.size() == 1) {
            joined.first().rows.append(Row{window, 0.0});
            if (share(joined.first(), Useful.height())) {
                m_views[here.view] = changed(here.view, joined);
                return;
            }
        } else if (BookView was = m_views[here.view]; insertBook(window, here.view, here.book + 1)) {
            if (keptBeside(was.books, m_views[here.view].books, here.book + 1)) return;
            m_views[here.view] = was;
        }
        placeAlone(window, here, true, false);
    }
    // A window leaves for good, and the rest of its run close up.
    void close(WindowId window)
    {
        const Keeps keeps(*this, window);
        takeAndMend(window);
        m_away.remove(window);
        m_least.remove(window);
        m_alone.remove(window);
    }
    // One window takes the very place of another.
    void put(WindowId window, WindowId instead)
    {
        const auto at = find(instead);
        if (!at || find(window)) return;
        m_views[at->view].books[at->book].rows[at->row].window = window;
        m_views[at->view].home.reset();
        m_away.remove(window);
        if (m_alone.contains(instead)) m_alone.insert(window, m_alone.take(instead));
    }

    // Puts a window away. It comes back to its side and width, and whoever is
    // put away from the same view finds it as it was, in any order.
    void minimize(WindowId window)
    {
        const auto at = find(window);
        if (!at) return;
        const Keeps keeps(*this, window);
        const auto &rows = m_views[at->view].books[at->book].rows;
        if (rows.size() > 1) handOn(window, rows[at->row == 0 ? 1 : 0].window);
        BookView &view = m_views[at->view];
        if (!view.home || !homeHolds(view.home) || !homeStands(view.home))
            view.home = QSharedPointer<const BookHome>::create(BookHome{view.books, view.own, view.cut});
        const auto home = view.home;
        qsizetype first = at->view;
        for (qsizetype v = 0; v < first; ++v)
            if (m_views[v].home == home) first = v;
        m_away.insert(window, Away{home, first});
        rebuild(home, window, false, first);
    }
    void comeBack(WindowId window)
    {
        if (!m_away.contains(window)) return;
        const Keeps keeps(*this, window);
        const Away away = m_away.take(window);
        const BookList &was = away.home->books;
        qsizetype its = 0;
        while (its < was.size() && rowOf(was[its], window) < 0) ++its;
        const bool kept = std::any_of(m_views.cbegin(), m_views.cend(), [&](const BookView &view) { return view.home == away.home; });
        // Beside whoever of them is nearest, where something else changed
        // there since.
        std::optional<At> mate;
        qsizetype theirs = 0;
        for (qsizetype far = 0; far < was.size() && !mate && !kept; ++far) {
            for (const qsizetype b : {its - far, its + far}) {
                if (b < 0 || b >= was.size() || mate) continue;
                for (const Row &row : was[b].rows) {
                    if (row.window == window) continue;
                    mate = find(row.window);
                    theirs = b;
                    if (mate) break;
                }
            }
        }
        if (!mate) {
            rebuild(away.home, window, true, away.view);
            return;
        }
        if (theirs == its) {
            for (const Row &row : was[its].rows) {
                const auto near = row.window == window ? std::nullopt : find(row.window);
                if (!near) continue;
                const bool below = rowOf(was[its], window) > rowOf(was[its], row.window);
                if (joinRows(window, *near, below)) return;
                break;
            }
        } else if (insertBook(window, mate->view, mate->book + (its > theirs ? 1 : 0))) {
            return;
        }
        placeAlone(window, *mate, true, false);
    }

    // How long ago it was put away, among the others that are.
    [[nodiscard]] qsizetype rankAway(WindowId window) const
    {
        const auto away = m_away.constFind(window);
        return away == m_away.cend() ? m_away.size() : away->rank;
    }
    void lay(WindowId window, qsizetype at, double width)
    {
        m_views.insert(std::clamp<qsizetype>(at, 0, m_views.size()), BookView{{Book{width, {Row{window, 1.0}}}}, {}, true, false});
    }
    // For Spread, on a copy: those put away, each in its place in the row and
    // as wide as it would be there, while the rest stand as they do. One out
    // of a Stack is known by the window it sleeps `beside`.
    struct Sleeper {
        WindowId window = NoWindow;
        WindowId beside = NoWindow;
    };
    void layAsleep(QList<Sleeper> sleepers)
    {
        std::stable_sort(sleepers.begin(), sleepers.end(), [this](const Sleeper &a, const Sleeper &b) { return rankAway(a.window) < rankAway(b.window); });
        Books then = *this;
        QSet<WindowId> asleep;
        for (const Sleeper &one : std::as_const(sleepers)) {
            if (find(one.window) || asleep.contains(one.window)) continue;
            asleep.insert(one.window);
            if (!find(one.beside)) then.comeBack(one.window);
        }
        for (const Sleeper &one : std::as_const(sleepers)) {
            if (then.find(one.window)) continue;
            if (const auto mate = then.find(one.beside)) {
                const double width = then.standing(mate->view, mate->book).second;
                then.m_views[mate->view].books.insert(mate->book + 1, Book{width, {Row{one.window, 1.0}}});
            } else {
                then.lay(one.window, then.m_views.size(), 1.0);
            }
        }
        WindowId before = NoWindow; // the last that has its place
        for (qsizetype v = 0; v < then.m_views.size(); ++v) {
            const BookList &books = then.m_views[v].books;
            const auto awake = [&](const Row &row) { return !asleep.contains(row.window); };
            WindowId near = NoWindow; // and the last of this run
            for (qsizetype b = 0; b < books.size(); ++b) {
                const QList<Row> &rows = books[b].rows;
                const bool whole = std::none_of(rows.cbegin(), rows.cend(), awake);
                for (qsizetype r = 0; r < rows.size(); ++r) {
                    if (awake(rows[r])) {
                        near = before = rows[r].window;
                        continue;
                    }
                    WindowId ahead = NoWindow;
                    for (qsizetype next = b; next < books.size() && ahead == NoWindow; ++next)
                        for (const Row &row : books[next].rows)
                            if (ahead == NoWindow && awake(row)) ahead = row.window;
                    Book one{then.standing(v, b).second, whole ? rows : QList<Row>{Row{rows[r].window, 1.0}}, true};
                    if (const auto at = find(near != NoWindow ? near : ahead)) {
                        const double stands = standing(at->view, at->book).second;
                        BookList &run = m_views[at->view].books;
                        run[at->book].width = stands;
                        run.insert(at->book + (near != NoWindow ? 1 : 0), one);
                    } else {
                        const auto last = find(before);
                        m_views.insert(last ? last->view + 1 : 0, BookView{{one}, {}, true, false});
                    }
                    near = before = one.rows.last().window;
                    if (whole) break;
                }
            }
        }
    }

    // What follows is by hand. Each answers false, changing nothing, where an
    // app would not get the room it needs.

    // A book of its own beside the one `target` is in.
    bool setBeside(WindowId window, WindowId target, bool after)
    {
        if (window == target) return false;
        const Keeps keeps(*this, window);
        const Books before = *this;
        forget(window);
        if (const auto at = find(target); at && canHold(window) && insertBook(window, at->view, at->book + (after ? 1 : 0))) return true;
        *this = before;
        return false;
    }
    // Above or below `target`, in the same book.
    bool setInBook(WindowId window, WindowId target, bool below)
    {
        if (window == target) return false;
        const Keeps keeps(*this, window);
        const Books before = *this;
        forget(window);
        if (const auto at = find(target); at && canHold(window) && joinRows(window, *at, below)) {
            m_alone.remove(window);
            // A book with a view to itself keeps the size it was given there.
            // Taken from beside the only other, it leaves that one the view.
            if (const auto has = given(at->view); has && isLone(at->view)) (void)standAlone(target, Stand{QSizeF(has->size.width(), 1.0), has->x, 0.5});
            return true;
        }
        *this = before;
        return false;
    }
    // At a side edge of the view `anchor` ends: beside it while there is room,
    // else a view of its own on that side.
    bool setAtEdge(WindowId window, WindowId anchor, bool after)
    {
        const Keeps keeps(*this, window);
        const Books before = *this;
        forget(window);
        const auto at = find(anchor);
        if (!at || !canHold(window)) {
            *this = before;
            return false;
        }
        if (!insertBook(window, at->view, at->book + (after ? 1 : 0))) placeAlone(window, *at, after, true);
        return true;
    }
    // A view of its own, after the one `anchor` is in, or before it.
    bool setAlone(WindowId window, WindowId anchor, bool after = true)
    {
        const Keeps keeps(*this, window);
        const Books before = *this;
        forget(window);
        const auto at = find(anchor);
        if (!at || !canHold(window)) {
            *this = before;
            return false;
        }
        placeAlone(window, *at, after, true);
        return true;
    }
    bool swap(WindowId a, WindowId b)
    {
        const auto at = find(a);
        const auto other = find(b);
        if (!at || !other || a == b) return false;
        const Books before = *this;
        // One of several in a book leaves the book as it stands; one that is
        // all there is in its view takes its own size with it.
        const bool within = at->view == other->view && at->book == other->book;
        for (const auto &[from, own] : {std::pair(*at, a), std::pair(*other, b)})
            if (const auto &rows = m_views[from.view].books[from.book].rows; !within && rows.size() > 1) handOn(own, rows[from.row == 0 ? 1 : 0].window);
        m_views[at->view].books[at->book].rows[at->row].window = b;
        m_views[other->view].books[other->book].rows[other->row].window = a;
        for (qsizetype v : {at->view, other->view}) {
            m_views[v].home.reset();
            if (settle(m_views[v].books)) continue;
            *this = before;
            return false;
        }
        // One that shares a view now has no size of its own.
        for (WindowId each : {a, b})
            if (const auto now = find(each); now && !within && !isAlone(now->view)) m_alone.remove(each);
        return true;
    }

    // The line right of a book, or below a row, goes to `to`, a share of the
    // view; it takes from the one beside it, and settles where the two are
    // even once it comes within `pull` of that. A line between books moves
    // every one like it along the run, and stops at what any of them needs.
    double dragBook(qsizetype view, qsizetype line, double to, double pull = Pull)
    {
        BookList &books = m_views[view].books;
        double left = 0.0;
        for (qsizetype i = 0; i < line; ++i) left += books[i].width;
        const double has = books[line].width;
        const double both = has + books[line + 1].width;
        const QList<double> needs = needsAlong(books);
        const qsizetype first = line % m_most, second = (line + 1) % m_most;
        to = lineAt(left, both, needs[first], needs[second], has, to, pull / m_view.width());
        for (qsizetype i = 0; i < books.size(); ++i) {
            if (i % m_most == first) books[i].width = to - left;
            else if (i % m_most == second) books[i].width = both - (to - left);
        }
        m_views[view].home.reset();
        return to;
    }
    double dragRow(qsizetype view, qsizetype book, qsizetype line, double to, double pull = Pull)
    {
        QList<Row> &rows = m_views[view].books[book].rows;
        double top = 0.0;
        for (qsizetype i = 0; i < line; ++i) top += rows[i].height;
        const double both = rows[line].height + rows[line + 1].height;
        to = lineAt(top, both, needsHeight(rows[line].window), needsHeight(rows[line + 1].window), rows[line].height,
                    to, pull / m_view.height());
        rows[line].height = to - top;
        rows[line + 1].height = both - rows[line].height;
        m_views[view].home.reset();
        return to;
    }
    // The windows whose apps keep the books either side of a line from going
    // narrower, on its right or its left: anywhere along the run, since every
    // book like it is as wide, so one of them may be out of view.
    [[nodiscard]] QList<WindowId> narrowest(qsizetype view, qsizetype line, bool right) const
    {
        QList<WindowId> held;
        const BookList &books = m_views[view].books;
        const qsizetype side = (line + (right ? 1 : 0)) % m_most;
        for (qsizetype i = side; i < books.size(); i += m_most)
            for (const Row &row : books[i].rows)
                if (m_least.value(row.window).width() + m_gap > books[i].width * m_view.width() - 1.0) held.append(row.window);
        return held;
    }
    // A row, as short as its window's app goes.
    [[nodiscard]] QList<WindowId> shortest(qsizetype view, qsizetype book, qsizetype row) const
    {
        const Row &of = m_views[view].books[book].rows[row];
        const double height = of.height * m_view.height();
        return m_least.value(of.window).height() + m_gap > height - 1.0 ? QList<WindowId>{of.window} : QList<WindowId>{};
    }
    // One with a view to itself, as small that way as its apps go.
    [[nodiscard]] QList<WindowId> leastAlone(qsizetype view, bool across) const
    {
        QList<WindowId> held;
        const QSizeF size = stand(view).size;
        for (const Row &row : m_views[view].books.first().rows) {
            const QSizeF least = m_least.value(row.window) + QSizeF(m_gap, m_gap);
            if (across ? least.width() > size.width() * m_view.width() - 1.0 : least.height() > size.height() * m_view.height() - 1.0) held.append(row.window);
        }
        return held;
    }
    // Shares a run, and each of its books, evenly again.
    bool even(qsizetype view)
    {
        if (view < 0 || view >= m_views.size()) return false;
        BookList books = m_views[view].books;
        for (Book &book : books) (void)share(book);
        (void)shape(books);
        if (same(books, m_views[view].books)) return false;
        m_views[view] = changed(view, books);
        return true;
    }
    // A run of the same windows is shared as it was where they came from,
    // by the size each had there; by need where that gives one too little.
    bool shareAs(const QHash<WindowId, QSizeF> &sizes)
    {
        const auto at = sizes.isEmpty() ? std::nullopt : find(sizes.cbegin().key());
        if (!at) return false;
        BookList books = m_views[at->view].books;
        double across = 0.0;
        qsizetype count = 0;
        for (Book &book : books) {
            double down = 0.0;
            for (Row &row : book.rows) {
                row.height = sizes.value(row.window).height();
                if (row.height <= 0.0) return false;
                down += row.height;
                ++count;
            }
            for (Row &row : book.rows) row.height /= down;
            book.width = sizes.value(book.rows.first().window).width();
            if (book.width <= 0.0) return false;
            if (&book - books.constData() < m_most) across += book.width;
        }
        if (count != sizes.size()) return false;
        for (Book &book : books) book.width /= across;
        if (!settle(books)) return false;
        m_views[at->view] = changed(at->view, books);
        return true;
    }
    // An app asks for more than its place gives: its run makes room, or it
    // gets a view of its own where the others could not keep theirs.
    void makeRoomFor(WindowId window)
    {
        const auto at = find(window);
        if (!at) return;
        const Keeps keeps(*this, NoWindow);
        BookList books = m_views[at->view].books;
        if (stands(books[at->book]) && valid(books)) return;
        // One that has just opened says only now how much: as in open().
        const BookList was = [&] { BookList others = books; others.removeAt(at->book); return others; }();
        const bool opening = m_opened.contains(window) && books[at->book].rows.size() == 1 && was.size() >= m_most && m_most > 1;
        if (settle(books) && (!opening || keptBeside(was, books, at->book))) {
            m_views[at->view] = changed(at->view, books);
        } else if (books.size() > 1 || books.first().rows.size() > 1) {
            WindowId beside = NoWindow;
            for (const qsizetype b : {at->book, at->book - 1, at->book + 1})
                for (const Row &row : b >= 0 && b < books.size() ? books[b].rows : QList<Row>())
                    if (beside == NoWindow && row.window != window) beside = row.window;
            take(window);
            placeAlone(window, *find(beside), true, false);
        }
    }

    // An app alone on a display that holds three books or more stands in the
    // middle, two books wide or as wide as it needs, until it is placed.
    // This is where a book is drawn in its run: its left and width, in views.
    [[nodiscard]] QPair<double, double> standing(qsizetype view, qsizetype book) const
    {
        const BookList &books = m_views[view].books;
        if (isLone(view)) {
            const Stand now = stand(view);
            return {now.x * (1.0 - now.size.width()), now.size.width()};
        }
        double left = 0.0;
        for (qsizetype i = 0; i < book; ++i) left += books[i].width;
        return {left, books[book].width};
    }

    // The display changed size. A run is parted, from the left, only where it
    // no longer fits, and no two are joined.
    void resize(QSizeF view, double gap, int most)
    {
        const Keeps keeps(*this, NoWindow);
        const bool counts = m_most != std::max(1, most);
        m_view = view;
        m_gap = gap;
        m_most = std::max(1, most);
        QList<BookView> out;
        for (const BookView &was : std::as_const(m_views)) {
            BookList rest;
            for (Book book : was.books) {
                if (stands(book) || share(book)) {
                    rest.append(book);
                    continue;
                }
                for (const Row &row : std::as_const(book.rows)) rest.append(Book{book.width, {Row{row.window, 1.0}}});
            }
            if (rest.size() == was.books.size() && (rest.size() == 1 || m_most > 1) && valid(rest)) {
                BookView same = was;
                same.books = rest;
                out.append(same);
                continue;
            }
            out.append(part(rest, counts ? QList<double>() : pattern(rest), was.own, was.cut));
        }
        m_views = out;
    }
    // Whether every window stands in both alike.
    [[nodiscard]] bool standsAs(const Books &other) const
    {
        if (m_views.size() != other.m_views.size()) return false;
        for (qsizetype v = 0; v < m_views.size(); ++v)
            if (!same(m_views[v].books, other.m_views[v].books)) return false;
        return m_alone == other.m_alone;
    }
    // Columns saved at any width are dealt into runs from the left: `runs` of
    // them where that is known, else together where they filled a view, and
    // where windows open side by side, with all after them that fit.
    void deal(const BookList &columns, const QList<qsizetype> &runs = {})
    {
        BookList books;
        for (const Book &column : columns) {
            QList<Row> rows = column.rows;
            while (!rows.isEmpty()) {
                qsizetype count = rows.size();
                Book book{column.width, rows};
                const bool asSaved = rows.size() > 1 && stands(book);
                while (!asSaved && !share(book) && --count > 0) book.rows = rows.first(count);
                rows = rows.sliced(book.rows.size());
                books.append(book);
            }
        }
        m_views.clear();
        qsizetype known = 0;
        for (const qsizetype count : runs) known += count > 0 ? count : books.size() + 1;
        if (known == books.size()) {
            for (const qsizetype count : runs) {
                BookList run = books.first(count);
                books = books.sliced(count);
                double view = 0.0;
                for (qsizetype i = 0; i < std::min<qsizetype>(m_most, count); ++i) view += run[i].width;
                for (Book &book : run) book.width /= view;
                m_views.append(part(run, pattern(run), false, false));
            }
            return;
        }
        while (!books.isEmpty()) {
            qsizetype filled = 0;
            double sum = 0.0;
            for (qsizetype n = 1; n <= std::min<qsizetype>(m_most, books.size()); ++n) {
                sum += books[n - 1].width;
                if (std::abs(sum - 1.0) < 0.01) filled = n;
            }
            qsizetype count = filled > 0 ? filled : m_opens >= Opens::Alone ? 1 : std::min<qsizetype>(m_most, books.size());
            if (count == m_most && m_opens < Opens::Alone)
                while (count < books.size() && books[count].width < 0.99) ++count;
            BookList run = books.first(count);
            double total = 0.0;
            for (qsizetype i = 0; i < filled; ++i) total += run[i].width;
            for (qsizetype i = 0; i < filled; ++i) run[i].width /= total;
            const BookView dealt = part(run, pattern(run), false, false).first();
            m_views.append(dealt);
            books = books.sliced(dealt.books.size());
        }
    }

private:
    static constexpr double ComfortableWidth = 1080.0;
    static constexpr double Slimmest = 0.75;
    static constexpr QSizeF Useful = QSizeF(720.0, 480.0);
    static constexpr double LeastWidth = 200.0;
    static constexpr double LeastHeight = 120.0;
    // Windows set one above another each keep this much, or half of a lower
    // display. Only the line between them, pulled by hand, goes further.
    static constexpr double DroppedHeight = 300.0;
    static constexpr double Pull = 24.0;
    static constexpr double Slack = 1e-6;

    struct Away {
        QSharedPointer<const BookHome> home;
        qsizetype view = 0;
        // Its turn among all those put away, from the left.
        qsizetype rank = 0;
    };
    // Held through a change made for `moved`: those put away keep standing
    // between the same runs, and in the same order, as runs come and go.
    class Keeps
    {
    public:
        Keeps(Books &books, WindowId moved)
            : m_books(books)
            , m_before(QSharedPointer<const Books>::create(books))
            , m_moved(moved)
        {
        }
        ~Keeps() { m_books.keepAway(*m_before, m_moved); }
        Q_DISABLE_COPY_MOVE(Keeps)

    private:
        Books &m_books;
        const QSharedPointer<const Books> m_before;
        const WindowId m_moved;
    };
    void keepAway(const Books &before, WindowId moved)
    {
        // A book with another beside it now is sized with that one.
        m_alone.removeIf([this](const auto &size) {
            const auto at = find(size.key());
            return at && !isLone(at->view);
        });
        const auto was = before.m_away.constFind(moved);
        for (auto it = m_away.begin(); it != m_away.end(); ++it) {
            const auto stood = before.m_away.constFind(it.key());
            if (it.key() == moved || stood == before.m_away.cend()) continue;
            it->rank = stood->rank;
            // One beside it woke to its left.
            if (was != before.m_away.cend() && was->view == stood->view && was->rank < stood->rank) {
                if (const auto woke = find(moved)) {
                    it->view = woke->view + 1;
                    continue;
                }
            }
            it->view = before.gapNow(*this, stood->view, moved);
        }
        const auto now = m_away.find(moved);
        if (now == m_away.end() || was != before.m_away.cend()) return;
        // The one just put away goes after those left of where it was.
        qsizetype rank = 0;
        for (const Away &other : before.m_away)
            if (other.view <= now->view) rank = std::max(rank, other.rank + 1);
        for (auto it = m_away.begin(); it != m_away.end(); ++it)
            if (it.key() != moved && it->rank >= rank) ++it->rank;
        now->rank = rank;
    }
    // Where the gap before run `at` of these is in `now`: after the nearest
    // left of it that stays, else before the nearest right of it.
    [[nodiscard]] qsizetype gapNow(const Books &now, qsizetype at, WindowId moved) const
    {
        const auto standsNow = [&](qsizetype view) -> std::optional<qsizetype> {
            for (const Book &book : m_views[view].books)
                for (const Row &row : book.rows)
                    if (const auto there = row.window == moved ? std::nullopt : now.find(row.window)) return there->view;
            return std::nullopt;
        };
        at = std::clamp<qsizetype>(at, 0, m_views.size());
        for (qsizetype v = at - 1; v >= 0; --v)
            if (const auto there = standsNow(v)) return *there + 1;
        for (qsizetype v = at; v < m_views.size(); ++v)
            if (const auto there = standsNow(v)) return *there;
        return 0;
    }

    [[nodiscard]] static Book single(WindowId window) { return Book{1.0, {Row{window, 1.0}}}; }
    [[nodiscard]] static qsizetype rowOf(const Book &book, WindowId window)
    {
        for (qsizetype r = 0; r < book.rows.size(); ++r)
            if (book.rows[r].window == window) return r;
        return -1;
    }
    [[nodiscard]] static bool same(const BookList &a, const BookList &b)
    {
        if (a.size() != b.size()) return false;
        for (qsizetype i = 0; i < a.size(); ++i) {
            if (std::abs(a[i].width - b[i].width) > Slack || a[i].rows.size() != b[i].rows.size()) return false;
            for (qsizetype r = 0; r < a[i].rows.size(); ++r)
                if (a[i].rows[r].window != b[i].rows[r].window || std::abs(a[i].rows[r].height - b[i].rows[r].height) > Slack) return false;
        }
        return true;
    }

    // What the books along a run need, for each that a view holds: those that
    // many apart are as wide as one another.
    [[nodiscard]] QList<double> needsAlong(const BookList &books, bool byItself = false) const
    {
        QList<double> needs(std::min<qsizetype>(m_most, books.size()), 0.0);
        for (qsizetype i = 0; i < books.size(); ++i) needs[i % m_most] = std::max(needs[i % m_most], needsWidth(books[i], byItself));
        return needs;
    }
    // The widths a run repeats, where it fills a view.
    [[nodiscard]] QList<double> pattern(const BookList &books) const
    {
        QList<double> widths;
        double sum = 0.0;
        for (qsizetype i = 0; i < std::min<qsizetype>(m_most, books.size()); ++i) {
            widths.append(books[i].width);
            sum += books[i].width;
        }
        return widths.size() == m_most && std::abs(sum - 1.0) < 1e-3 ? widths : QList<double>();
    }
    // These widths, less where there is some to spare and more where it is
    // needed.
    static bool spread(QList<double> &widths, const QList<double> &needs)
    {
        double sum = 0.0, spare = 0.0, needed = 0.0;
        for (qsizetype i = 0; i < needs.size(); ++i) {
            needed += needs[i];
            widths[i] = std::max(widths[i], needs[i]);
            sum += widths[i];
            spare += widths[i] - needs[i];
        }
        if (needed > 1.0 + Slack) return false;
        for (qsizetype i = 0; i < needs.size() && spare > 0.0; ++i) widths[i] -= (sum - 1.0) * (widths[i] - needs[i]) / spare;
        return true;
    }
    // The books in view share it evenly. Where an app needs more, its book
    // counts as two: two thirds and a third, or a half and two quarters; and
    // where that is not enough, it has what it needs.
    bool shape(BookList &books, bool byItself = false) const
    {
        if (books.size() == 1) {
            books.first().width = 1.0;
            return true;
        }
        const QList<double> needs = needsAlong(books, byItself);
        const qsizetype count = needs.size();
        QList<qsizetype> order;
        for (qsizetype i = 0; i < count; ++i) order.append(i);
        std::stable_sort(order.begin(), order.end(), [&](qsizetype a, qsizetype b) { return needs[a] > needs[b]; });
        QList<double> widths(count, 1.0 / count);
        for (qsizetype wide = 0;; ++wide) {
            if (wide == count) {
                widths.fill(1.0 / count);
                if (!spread(widths, needs)) return false;
                break;
            }
            bool fit = true;
            for (qsizetype i = 0; i < count; ++i) {
                widths[order[i]] = (i < wide ? 2.0 : 1.0) / (count + wide);
                fit = fit && widths[order[i]] + Slack >= needs[order[i]];
            }
            if (fit) break;
        }
        for (qsizetype i = 0; i < books.size(); ++i) books[i].width = widths[i % count];
        return true;
    }
    // Whether any books in view together fill it, each with what it needs.
    [[nodiscard]] bool valid(const BookList &books) const
    {
        if (books.size() == 1) return std::abs(books.first().width - 1.0) < Slack;
        double sum = 0.0;
        for (qsizetype i = 0; i < books.size(); ++i) {
            if (books[i].width + Slack < needsWidth(books[i])) return false;
            if (i < m_most) sum += books[i].width;
            else if (std::abs(books[i].width - books[i - m_most].width) > Slack) return false;
        }
        return std::abs(sum - 1.0) < 1e-4;
    }
    // Makes a run of them: as they are, else by the widths it had, else evenly.
    bool arrange(BookList &books, QList<double> widths) const
    {
        if (valid(books)) return true;
        if (books.size() >= m_most && m_most > 1 && widths.size() == m_most && spread(widths, needsAlong(books))) {
            for (qsizetype i = 0; i < books.size(); ++i) books[i].width = widths[i % m_most];
            return true;
        }
        return shape(books);
    }
    // Into runs from the left, each as long as fits.
    [[nodiscard]] QList<BookView> part(BookList books, QList<double> widths, bool own, bool cut) const
    {
        QList<BookView> out;
        while (!books.isEmpty()) {
            qsizetype count = m_most == 1 ? 1 : books.size();
            BookList run = books.first(count);
            while (!arrange(run, widths)) run = books.first(--count);
            out.append(BookView{run, {}, own && out.isEmpty(), out.isEmpty() ? cut : true});
            books = books.sliced(count);
            widths = pattern(books);
        }
        return out;
    }
    // Windows one above another share their book evenly, one that needs more
    // given what it needs. A book holds as many as fit, and always one.
    bool share(Book &book, double least = LeastHeight) const
    {
        if (book.rows.size() == 1) {
            book.rows.first().height = 1.0;
            return true;
        }
        QList<double> needs;
        double sum = 0.0;
        for (const Row &row : std::as_const(book.rows)) {
            needs.append(needsHeight(row.window, least));
            sum += needs.last();
        }
        if (sum > 1.0 + Slack) return false;
        QSet<qsizetype> given;
        double left = 1.0;
        for (bool again = true; again;) {
            again = false;
            for (qsizetype i = 0; i < needs.size(); ++i) {
                if (given.contains(i) || needs[i] <= left / (needs.size() - given.size()) + Slack) continue;
                given.insert(i);
                left -= needs[i];
                again = true;
                break;
            }
        }
        for (qsizetype i = 0; i < needs.size(); ++i)
            book.rows[i].height = given.contains(i) ? needs[i] : left / (needs.size() - given.size());
        return true;
    }
    [[nodiscard]] bool stands(const Book &book) const
    {
        if (book.rows.size() == 1) return true;
        double sum = 0.0;
        for (const Row &row : book.rows) {
            if (row.height + Slack < needsHeight(row.window)) return false;
            sum += row.height;
        }
        return std::abs(sum - 1.0) < 1e-3;
    }
    [[nodiscard]] double droppedHeight() const { return std::min(DroppedHeight + m_gap, m_view.height() / 2.0); }
    // Keeps what stands, and shares again what does not.
    bool settle(BookList &books) const
    {
        return std::all_of(books.begin(), books.end(), [&](Book &book) { return stands(book) || share(book); })
            && arrange(books, books.size() > m_most ? pattern(books) : QList<double>());
    }

    // While everyone the run was made of is here, or put away from here.
    [[nodiscard]] bool homeHolds(const QSharedPointer<const BookHome> &home) const
    {
        for (const Book &book : home->books) {
            for (const Row &row : book.rows) {
                const auto at = find(row.window);
                if (at ? m_views[at->view].home != home : m_away.value(row.window).home != home) return false;
            }
        }
        return true;
    }
    // Whether those of it who are here stand as it would have them. On a
    // display that holds more or fewer, they stand as they were made there.
    [[nodiscard]] bool homeStands(const QSharedPointer<const BookHome> &home) const
    {
        for (const Book &book : home->books) {
            for (const Row &row : book.rows) {
                if (!find(row.window)) continue;
                Books again = *this;
                again.rebuild(home, row.window, true, 0);
                return again.standsAs(*this);
            }
        }
        return true;
    }
    // Makes a run again of those of it who are here, with `window` or without.
    void rebuild(const QSharedPointer<const BookHome> &home, WindowId window, bool with, qsizetype at)
    {
        QSet<WindowId> here;
        qsizetype to = -1;
        for (qsizetype v = 0; v < m_views.size();) {
            if (m_views[v].home != home) {
                ++v;
                continue;
            }
            for (const Book &book : std::as_const(m_views[v].books))
                for (const Row &row : book.rows) here.insert(row.window);
            if (to < 0) to = v;
            m_views.removeAt(v);
        }
        if (with) here.insert(window);
        else here.remove(window);
        BookList some;
        bool everyone = true;
        for (Book book : home->books) {
            const qsizetype all = book.rows.size();
            book.rows.removeIf([&](const Row &row) { return !here.contains(row.window); });
            everyone = everyone && book.rows.size() == all;
            if (book.rows.isEmpty()) continue;
            if (book.rows.size() == all ? stands(book) || share(book) : share(book)) {
                some.append(book);
                continue;
            }
            for (const Row &row : std::as_const(book.rows)) some.append(Book{book.width, {Row{row.window, 1.0}}});
        }
        QList<BookView> runs = part(some, pattern(home->books), home->own, home->cut);
        for (BookView &run : runs)
            if (!everyone || runs.size() > 1) run.home = home;
        to = std::clamp<qsizetype>(to < 0 ? at : to, 0, m_views.size());
        for (qsizetype i = 0; i < runs.size(); ++i) m_views.insert(to + i, runs[i]);
    }
    static double lineAt(double from, double both, double least, double other, double has, double to, double pull)
    {
        const double evenly = from + both / 2.0;
        if (std::abs(evenly - to) <= pull) to = evenly;
        // At a book already at its least the two bounds are one line, which
        // rounding can put a hair the wrong way round; std::clamp ends the
        // program on that.
        const double low = from + std::min(least, has);
        return std::clamp(to, low, std::max(low, from + both - std::min(other, both - has)));
    }

    void insertView(qsizetype at, WindowId window, bool own)
    {
        m_views.insert(std::clamp<qsizetype>(at, 0, m_views.size()), BookView{{single(window)}, {}, own, false});
    }
    // A run whose books are now these.
    [[nodiscard]] BookView changed(qsizetype view, const BookList &books) const
    {
        return BookView{books, {}, m_views[view].own && books.size() == 1, m_views[view].cut};
    }
    // What is left of a view whose only book was made narrower by hand and
    // stands at one side, where the window fits in it. That book stays.
    bool takeEmpty(WindowId window, qsizetype view)
    {
        if (!m_sizesAlone || m_most == 1 || !isAlone(view) || !given(view)) return false;
        const Stand has = stand(view);
        const bool left = has.x < Slack;
        if (has.size.width() > 1.0 - Slack || has.size.height() < 1.0 - Slack || (!left && has.x < 1.0 - Slack)) return false;
        BookList joined = m_views[view].books;
        joined.first().width = has.size.width();
        Book taken = single(window);
        taken.width = 1.0 - has.size.width();
        joined.insert(left ? 1 : 0, taken);
        if (!valid(joined)) return false;
        m_views[view] = changed(view, joined);
        return true;
    }
    // A book of its own in a run, whose widths go on as they were.
    bool insertBook(WindowId window, qsizetype view, qsizetype at)
    {
        if (m_most == 1) return false;
        BookList joined = m_views[view].books;
        const QList<double> widths = pattern(joined);
        joined.insert(at, single(window));
        if (!arrange(joined, widths)) return false;
        m_views[view] = changed(view, joined);
        return true;
    }
    // Whether the books of a run are as wide as they were with one more set
    // among them at `at`. Fewer than a view of them after it take the widths
    // that fall to them, so that the new one is next to where it opened from.
    [[nodiscard]] bool keptBeside(const BookList &was, const BookList &now, qsizetype at) const
    {
        const qsizetype count = was.size() - at < m_most ? at : was.size();
        for (qsizetype i = 0; i < count; ++i)
            if (std::abs(was[i].width - now[i < at ? i : i + 1].width) > 1e-3) return false;
        return true;
    }
    // A view of its own on that side of the view `beside` is in. A run is
    // parted for it only where a whole view of it is left on either side.
    void placeAlone(WindowId window, At beside, bool after, bool own)
    {
        const BookList books = m_views[beside.view].books;
        const qsizetype count = books.size();
        const qsizetype from = after ? std::max<qsizetype>(beside.book + 1, m_most) : std::min<qsizetype>(beside.book, count - m_most);
        if (from < m_most || count - from < m_most) {
            insertView(beside.view + (after ? 1 : 0), window, own);
            return;
        }
        m_views[beside.view] = changed(beside.view, books.first(from));
        m_views.insert(beside.view + 1, BookView{books.sliced(from), {}, false, true});
        insertView(beside.view + 1, window, own);
    }
    // Two runs something was set between go on as one once it is gone.
    void mend(qsizetype view)
    {
        if (view <= 0 || view >= m_views.size() || !m_views[view].cut || m_views[view].own || m_views[view - 1].own || m_most == 1) return;
        BookList joined = m_views[view - 1].books;
        const QList<double> widths = pattern(joined);
        joined.append(m_views[view].books);
        if (!arrange(joined, widths)) return;
        m_views[view - 1] = changed(view - 1, joined);
        m_views.removeAt(view);
    }
    void takeAndMend(WindowId window)
    {
        const auto at = find(window);
        const bool last = at && m_views[at->view].books.size() == 1 && m_views[at->view].books.first().rows.size() == 1;
        take(window);
        if (last) mend(at->view);
    }
    // Out of its place, and of what waits for it: it is about to have another.
    void forget(WindowId window)
    {
        takeAndMend(window);
        m_away.remove(window);
    }
    // A book keeps the size and side it was given as a window leaves it.
    void handOn(WindowId from, WindowId to)
    {
        const auto has = m_alone.constFind(from);
        if (has == m_alone.cend()) return;
        const Stand its{QSizeF(has->size.width(), 1.0), has->x, 0.5};
        m_alone.remove(from);
        m_alone.insert(to, its);
    }
    void take(WindowId window)
    {
        m_opened.remove(window);
        const auto at = find(window);
        if (!at) return;
        BookView &view = m_views[at->view];
        view.home.reset();
        Book &book = view.books[at->book];
        const QList<double> widths = pattern(view.books);
        book.rows.removeAt(at->row);
        if (!book.rows.isEmpty()) {
            handOn(window, book.rows.first().window);
            (void)share(book);
            return;
        }
        view.books.removeAt(at->book);
        if (view.books.isEmpty()) {
            m_views.removeAt(at->view);
            return;
        }
        // Those before it stay as they are, and those after it close up.
        const QList<BookView> runs = part(view.books, widths, view.own, view.cut);
        m_views[at->view] = runs.first();
        for (qsizetype i = 1; i < runs.size(); ++i) m_views.insert(at->view + i, runs[i]);
    }
    bool joinRows(WindowId window, At at, bool below)
    {
        BookList joined = m_views[at.view].books;
        joined[at.book].rows.insert(at.row + (below ? 1 : 0), Row{window, 0.0});
        if (!share(joined[at.book], droppedHeight()) || !settle(joined)) return false;
        m_views[at.view] = changed(at.view, joined);
        return true;
    }

    QSizeF m_view;
    double m_gap = 10.0;
    int m_most = 2;
    Opens m_opens = Opens::AsFits;
    QSet<WindowId> m_opened; // still where they opened
    QList<BookView> m_views;
    QHash<WindowId, QSizeF> m_least;
    // What a person gave a book with a view to itself, by one of its windows.
    QHash<WindowId, Stand> m_alone;
    bool m_sizesAlone = false;
    QHash<WindowId, Away> m_away;
};
}
