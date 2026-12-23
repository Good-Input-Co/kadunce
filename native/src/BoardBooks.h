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

// How a Board is shared out when every view of it is whole. A Board is a row
// of views, each as wide as its display; a view holds books side by side that
// always add up to it; a book holds one window, or several one above another.
// The display's size says how many books a view may hold. Nothing here knows
// where a view is drawn: BoardLayout.h makes places of it.
struct Row {
    WindowId window = NoWindow;
    double height = 1.0; // its share of the book
};
struct Book {
    double width = 1.0; // its share of the view
    QList<Row> rows;
};
using BookList = QList<Book>;
struct BookView {
    BookList books;
    // What the view was before any of it was minimized, while nothing else in
    // it has changed. Those put away hold the same one.
    QSharedPointer<const BookList> home;
};

class Books
{
public:
    // Where a window stands: its view, its book there, its row in that.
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
    // already in place moves for it.
    enum class Opens { AsFits, Beside, Alone };
    void setOpens(Opens opens) { m_opens = opens; }
    [[nodiscard]] QSizeF view() const { return m_view; }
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
    [[nodiscard]] double needsHeight(WindowId window, bool byItself = false) const
    {
        return std::max(byItself ? Useful.height() : LeastHeight, m_least.value(window).height() + m_gap) / m_view.height();
    }
    // Whether the display can show it at all.
    [[nodiscard]] bool canHold(WindowId window) const { return canHold(m_least.value(window)); }
    [[nodiscard]] bool canHold(QSizeF needs) const
    {
        const QSizeF least = needs + QSizeF(m_gap, m_gap);
        return least.width() <= m_view.width() + 0.5 && least.height() <= m_view.height() + 0.5;
    }

    // A window opens while `here` is in view: it joins that view while there
    // is room, else it gets a view of its own right after.
    void open(WindowId window, qsizetype here)
    {
        if (find(window)) return;
        if (m_away.contains(window)) {
            comeBack(window);
            return;
        }
        if (m_views.isEmpty()) {
            insertView(0, window);
            return;
        }
        here = std::clamp<qsizetype>(here, 0, m_views.size() - 1);
        BookList joined = m_views[here].books;
        if (m_opens == Opens::Alone) {
            // A view of its own.
        } else if (joined.size() < m_most) {
            joined.append(single(window));
            if (shape(joined, true)) {
                m_views[here] = {joined, {}};
                return;
            }
        } else if (m_most == 1 && joined.first().rows.size() == 1) {
            joined.first().rows.append(Row{window, 0.0});
            if (share(joined.first(), true)) {
                m_views[here] = {joined, {}};
                return;
            }
        }
        insertView(here + 1, window);
    }
    // A window leaves for good, and the rest of its view share its room.
    void close(WindowId window)
    {
        take(window);
        m_away.remove(window);
        m_least.remove(window);
    }
    // One window takes the very place of another.
    void put(WindowId window, WindowId instead)
    {
        const auto at = find(instead);
        if (!at || find(window)) return;
        m_views[at->view].books[at->book].rows[at->row].window = window;
        m_views[at->view].home.reset();
        m_away.remove(window);
    }

    // Puts a window away. It comes back to its side and width, and whoever is
    // put away from the same view finds it as it was, in any order.
    void minimize(WindowId window)
    {
        const auto at = find(window);
        if (!at) return;
        const BookView &view = m_views[at->view];
        const auto kept = view.home && homeHolds(view) ? view.home : QSharedPointer<const BookList>::create(view.books);
        const bool last = view.books.size() == 1 && view.books.first().rows.size() == 1;
        take(window);
        m_away.insert(window, Away{kept, at->view});
        if (!last) m_views[at->view].home = kept;
    }
    void comeBack(WindowId window)
    {
        if (!m_away.contains(window)) return;
        const Away away = m_away.take(window);
        const BookList &was = *away.home;
        qsizetype its = 0;
        while (its < was.size() && rowOf(was[its], window) < 0) ++its;
        if (its == was.size()) {
            insertView(away.view, window);
            return;
        }
        for (BookView &view : m_views) {
            if (view.home != away.home) continue;
            QSet<WindowId> here{window};
            for (const Book &book : view.books)
                for (const Row &row : book.rows) here.insert(row.window);
            BookList back;
            bool everyone = true;
            for (const Book &book : was) {
                Book some{book.width, {}};
                for (const Row &row : book.rows)
                    if (here.contains(row.window)) some.rows.append(row);
                if (some.rows.size() < book.rows.size()) everyone = false;
                if (some.rows.isEmpty()) continue;
                if (some.rows.size() < book.rows.size()) (void)share(some);
                back.append(some);
            }
            const bool whole = back.size() == was.size() && back.size() <= m_most && holds(back);
            if (settleRows(back) && (whole || shape(back))) {
                view.books = back;
                if (everyone) view.home.reset();
                return;
            }
            break;
        }
        // Something else changed there since. Beside whoever of them is left.
        std::optional<At> mate;
        qsizetype theirs = 0;
        for (qsizetype b = 0; b < was.size() && !mate; ++b) {
            for (const Row &row : was[b].rows) {
                if (row.window == window) continue;
                mate = find(row.window);
                theirs = b;
                if (mate) break;
            }
        }
        if (!mate) {
            const qsizetype at = std::clamp<qsizetype>(away.view, 0, m_views.size());
            insertView(at, window);
            m_views[at].home = away.home;
            return;
        }
        if (theirs != its && m_views[mate->view].books.size() < m_most) {
            BookList joined = m_views[mate->view].books;
            joined.insert(mate->book + (its > theirs ? 1 : 0), single(window));
            if (shape(joined)) {
                m_views[mate->view] = {joined, {}};
                return;
            }
        }
        for (const Row &row : was[its].rows) {
            const auto near = row.window == window ? std::nullopt : find(row.window);
            if (!near) continue;
            const bool below = rowOf(was[its], window) > rowOf(was[its], row.window);
            if (joinRows(window, *near, below)) return;
            break;
        }
        insertView(mate->view + 1, window);
    }

    // What follows is by hand. Each answers false, changing nothing, where an
    // app would not get the room it needs.

    // A book of its own beside the one `target` is in.
    bool setBeside(WindowId window, WindowId target, bool after)
    {
        if (window == target) return false;
        const Books before = *this;
        forget(window);
        if (const auto at = find(target)) {
            BookList joined = m_views[at->view].books;
            joined.insert(at->book + (after ? 1 : 0), single(window));
            if (canHold(window) && shape(joined)) {
                m_views[at->view] = {joined, {}};
                return true;
            }
        }
        *this = before;
        return false;
    }
    // Above or below `target`, in the same book.
    bool setInBook(WindowId window, WindowId target, bool below)
    {
        if (window == target) return false;
        const Books before = *this;
        forget(window);
        if (const auto at = find(target); at && canHold(window) && joinRows(window, *at, below)) return true;
        *this = before;
        return false;
    }
    // At a side edge of the view `anchor` is in: that side's book while there
    // is room, else a view of its own on that side.
    bool setAtEdge(WindowId window, WindowId anchor, bool after)
    {
        const Books before = *this;
        forget(window);
        const auto at = find(anchor);
        if (!at || !canHold(window)) {
            *this = before;
            return false;
        }
        BookList joined = m_views[at->view].books;
        joined.insert(after ? joined.size() : 0, single(window));
        if (shape(joined)) m_views[at->view] = {joined, {}};
        else insertView(at->view + (after ? 1 : 0), window);
        return true;
    }
    // A view of its own, just after the one `anchor` is in.
    bool setAlone(WindowId window, WindowId anchor)
    {
        const Books before = *this;
        forget(window);
        const auto at = find(anchor);
        if (!at || !canHold(window)) {
            *this = before;
            return false;
        }
        insertView(at->view + 1, window);
        return true;
    }
    bool swap(WindowId a, WindowId b)
    {
        const auto at = find(a);
        const auto other = find(b);
        if (!at || !other || a == b) return false;
        const Books before = *this;
        m_views[at->view].books[at->book].rows[at->row].window = b;
        m_views[other->view].books[other->book].rows[other->row].window = a;
        for (qsizetype v : {at->view, other->view}) {
            m_views[v].home.reset();
            if (settle(m_views[v].books)) continue;
            *this = before;
            return false;
        }
        return true;
    }

    // The line right of a book, or below a row, goes to `to`, a share of the
    // view; it takes from the one beside it only, stops at what either needs,
    // and settles where the two are even once it comes within `pull` of that.
    double dragBook(qsizetype view, qsizetype line, double to, double pull = Pull)
    {
        BookList &books = m_views[view].books;
        double left = 0.0;
        for (qsizetype i = 0; i < line; ++i) left += books[i].width;
        const double both = books[line].width + books[line + 1].width;
        to = lineAt(left, both, needsWidth(books[line]), needsWidth(books[line + 1]), books[line].width,
                    to, pull / m_view.width());
        books[line].width = to - left;
        books[line + 1].width = both - books[line].width;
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
    // Shares a view, and each of its books, evenly again.
    bool even(qsizetype view)
    {
        if (view < 0 || view >= m_views.size()) return false;
        BookList books = m_views[view].books;
        for (Book &book : books) (void)share(book);
        (void)shape(books);
        if (same(books, m_views[view].books)) return false;
        m_views[view] = {books, {}};
        return true;
    }
    // A view of the same windows is shared as it was where they came from,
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
            across += book.width;
        }
        if (count != sizes.size()) return false;
        for (Book &book : books) book.width /= across;
        if (!settle(books)) return false;
        m_views[at->view] = {books, {}};
        return true;
    }
    // An app asks for more than its place gives: its view makes room, or it
    // gets a view of its own where the others could not keep theirs.
    void makeRoomFor(WindowId window)
    {
        const auto at = find(window);
        if (!at) return;
        BookList books = m_views[at->view].books;
        if (stands(books[at->book]) && holds(books)) return;
        if (settle(books)) {
            m_views[at->view] = {books, {}};
        } else if (books.size() > 1 || books.first().rows.size() > 1) {
            take(window);
            insertView(at->view + 1, window);
        }
    }

    // An app alone on a display that holds three books or more stands in the
    // middle, two books wide or as wide as it needs.
    // This is where a book is drawn in its view: its left and width, as shares.
    [[nodiscard]] QPair<double, double> standing(qsizetype view, qsizetype book) const
    {
        const BookList &books = m_views[view].books;
        if (books.size() == 1 && m_most > 2) {
            const double width = std::min(1.0, std::max(2.0 / m_most, needsWidth(books.first())));
            return {(1.0 - width) / 2.0, width};
        }
        double left = 0.0;
        for (qsizetype i = 0; i < book; ++i) left += books[i].width;
        return {left, books[book].width};
    }

    // The display changed size. A view is parted, from the left, only where
    // it no longer fits, and no two are joined.
    void resize(QSizeF view, double gap, int most)
    {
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
            if (rest.size() == was.books.size() && rest.size() <= m_most && holds(rest)) {
                out.append(BookView{rest, was.home});
                continue;
            }
            deal(rest, out);
        }
        m_views = out;
    }
    // Columns saved at any width are dealt into views from the left: together
    // where they filled one, else as many as fit.
    void deal(const BookList &columns)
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
        while (!books.isEmpty()) {
            qsizetype count = 0;
            double sum = 0.0;
            for (qsizetype n = 1; n <= std::min<qsizetype>(m_most, books.size()); ++n) {
                sum += books[n - 1].width;
                if (std::abs(sum - 1.0) < 0.01) count = n;
            }
            BookList view = books.first(count);
            double total = 0.0;
            for (const Book &book : std::as_const(view)) total += book.width;
            for (Book &book : view) book.width /= total;
            if (count > 0 && holds(view)) {
                m_views.append(BookView{view, {}});
                books = books.sliced(count);
                continue;
            }
            const qsizetype before = m_views.size();
            BookList head = books.first(std::min<qsizetype>(m_opens == Opens::Alone ? 1 : m_most, books.size()));
            deal(head, m_views, true);
            qsizetype dealt = 0;
            for (qsizetype v = before; v < m_views.size(); ++v) dealt += m_views[v].books.size();
            books = books.sliced(dealt);
        }
    }

private:
    static constexpr double ComfortableWidth = 1080.0;
    static constexpr double Slimmest = 0.75;
    static constexpr QSizeF Useful = QSizeF(720.0, 480.0);
    static constexpr double LeastWidth = 200.0;
    static constexpr double LeastHeight = 120.0;
    static constexpr double Pull = 24.0;
    static constexpr double Slack = 1e-6;

    struct Away {
        QSharedPointer<const BookList> home;
        qsizetype view = 0;
    };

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

    // The books of a view share it evenly. Where an app needs more, its book
    // counts as two: two thirds and a third, or a half and two quarters.
    bool shape(BookList &books, bool byItself = false) const
    {
        const qsizetype count = books.size();
        if (count == 1) {
            books.first().width = 1.0;
            return true;
        }
        if (count > m_most) return false;
        QList<double> needs;
        QList<qsizetype> order;
        for (qsizetype i = 0; i < count; ++i) {
            needs.append(needsWidth(books[i], byItself));
            order.append(i);
        }
        std::stable_sort(order.begin(), order.end(), [&](qsizetype a, qsizetype b) { return needs[a] > needs[b]; });
        for (qsizetype wide = 0; wide < count; ++wide) {
            bool fit = true;
            for (qsizetype i = 0; i < count && fit; ++i)
                fit = (i < wide ? 2.0 : 1.0) / (count + wide) + Slack >= needs[order[i]];
            if (!fit) continue;
            for (qsizetype i = 0; i < count; ++i) books[order[i]].width = (i < wide ? 2.0 : 1.0) / (count + wide);
            return true;
        }
        return false;
    }
    [[nodiscard]] bool holds(const BookList &books) const
    {
        return books.size() == 1 || std::all_of(books.cbegin(), books.cend(), [this](const Book &book) {
            return book.width + Slack >= needsWidth(book);
        });
    }
    // Windows one above another share their book evenly, one that needs more
    // given what it needs. A book holds as many as fit, and always one.
    bool share(Book &book, bool byItself = false) const
    {
        if (book.rows.size() == 1) {
            book.rows.first().height = 1.0;
            return true;
        }
        QList<double> needs;
        double sum = 0.0;
        for (const Row &row : std::as_const(book.rows)) {
            needs.append(needsHeight(row.window, byItself));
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
    bool settleRows(BookList &books) const
    {
        return std::all_of(books.begin(), books.end(), [this](Book &book) { return stands(book) || share(book); });
    }
    // Keeps what stands, and shares again what does not.
    bool settle(BookList &books) const { return settleRows(books) && (holds(books) || shape(books)); }

    // While everyone the view was made of is here, or put away from here.
    [[nodiscard]] bool homeHolds(const BookView &view) const
    {
        for (const Book &book : *view.home) {
            for (const Row &row : book.rows) {
                const bool here = std::any_of(view.books.cbegin(), view.books.cend(), [&](const Book &b) { return rowOf(b, row.window) >= 0; });
                if (!here && m_away.value(row.window).home != view.home) return false;
            }
        }
        return true;
    }
    static double lineAt(double from, double both, double least, double other, double has, double to, double pull)
    {
        const double evenly = from + both / 2.0;
        if (std::abs(evenly - to) <= pull) to = evenly;
        return std::clamp(to, from + std::min(least, has), from + both - std::min(other, both - has));
    }

    void insertView(qsizetype at, WindowId window)
    {
        m_views.insert(std::clamp<qsizetype>(at, 0, m_views.size()), BookView{{single(window)}, {}});
    }
    // Out of its place, and of what waits for it: it is about to have another.
    void forget(WindowId window)
    {
        take(window);
        m_away.remove(window);
    }
    void take(WindowId window)
    {
        const auto at = find(window);
        if (!at) return;
        BookView &view = m_views[at->view];
        view.home.reset();
        Book &book = view.books[at->book];
        book.rows.removeAt(at->row);
        if (!book.rows.isEmpty()) {
            (void)share(book);
            return;
        }
        view.books.removeAt(at->book);
        if (view.books.isEmpty()) {
            m_views.removeAt(at->view);
        } else if (!shape(view.books)) {
            double sum = 0.0;
            for (const Book &b : std::as_const(view.books)) sum += b.width;
            for (Book &b : view.books) b.width /= sum;
        }
    }
    bool joinRows(WindowId window, At at, bool below)
    {
        BookList joined = m_views[at.view].books;
        joined[at.book].rows.insert(at.row + (below ? 1 : 0), Row{window, 0.0});
        if (!share(joined[at.book]) || !(holds(joined) || shape(joined))) return false;
        m_views[at.view] = {joined, {}};
        return true;
    }
    // Into views from the left, as many as fit in each; once only, if asked.
    void deal(BookList books, QList<BookView> &out, bool once = false) const
    {
        while (!books.isEmpty()) {
            qsizetype count = std::min<qsizetype>(m_most, books.size());
            BookList view = books.first(count);
            while (!shape(view)) view = books.first(--count);
            out.append(BookView{view, {}});
            books = books.sliced(count);
            if (once) return;
        }
    }

    QSizeF m_view;
    double m_gap = 10.0;
    int m_most = 2;
    Opens m_opens = Opens::AsFits;
    QList<BookView> m_views;
    QHash<WindowId, QSizeF> m_least;
    QHash<WindowId, Away> m_away;
};
}
