/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "BoardBooks.h"

#include <QStringList>

#include <cstdlib>
#include <iostream>
#include <random>

using namespace Kadunce::Board;

namespace
{
void check(bool ok, const char *what)
{
    if (ok) return;
    std::cerr << "FAIL: " << what << '\n';
    std::exit(1);
}
bool near(double a, double b) { return std::abs(a - b) < 1e-4; }

QString shown(const Books &books)
{
    QStringList views;
    for (const BookView &view : books.views()) {
        QStringList in;
        for (const Book &book : view.books) {
            QStringList rows;
            for (const Row &row : book.rows) rows.append(QStringLiteral("%1*%2").arg(row.window).arg(row.height, 0, 'f', 3));
            in.append(QStringLiteral("%1:%2").arg(book.width, 0, 'f', 3).arg(rows.join(u'/')));
        }
        views.append(in.join(QStringLiteral(" | ")));
    }
    return views.join(QStringLiteral("  ||  "));
}

// Whatever was done, every view is whole and nothing is lost or doubled.
void whole(const Books &books, const QSet<WindowId> &present, const QStringList &log)
{
    const auto fail = [&](const char *what) {
        std::cerr << "FAIL: " << what << "\n  " << shown(books).toStdString() << "\n  " << log.join(QStringLiteral(", ")).toStdString() << '\n';
        std::exit(1);
    };
    QSet<WindowId> found;
    qsizetype count = 0;
    for (qsizetype v = 0; v < books.views().size(); ++v) {
        const BookList &view = books.views()[v].books;
        if (view.isEmpty()) fail("an empty view");
        if (view.size() > books.most()) fail("more books than the view may hold");
        double width = 0.0;
        for (qsizetype b = 0; b < view.size(); ++b) {
            const Book &book = view[b];
            width += book.width;
            double height = 0.0;
            for (const Row &row : book.rows) {
                found.insert(row.window);
                ++count;
                height += row.height;
                if (book.rows.size() > 1 && row.height + 1e-5 < books.needsHeight(row.window)) fail("a row lower than its app allows");
            }
            if (!near(height, 1.0)) fail("a book not filled");
            if (view.size() > 1 && book.width + 1e-5 < books.needsWidth(book)) fail("a book narrower than its apps allow");
            const auto [left, wide] = books.standing(v, b);
            if (left < -1e-6 || left + wide > 1.0 + 1e-6) fail("a book past the edge");
        }
        if (!near(width, 1.0)) fail("a view not filled");
    }
    if (count != found.size()) fail("a window in two places");
    if (found != present) fail("a window lost");
}

Books on(QSizeF display) { return Books(display - QSizeF(10.0, 86.0), 10.0, Books::measure(display)); }

void measures()
{
    const QList<QPair<QSizeF, int>> each{{{1280, 800}, 2}, {{2194, 1463}, 2}, {{1920, 1080}, 2}, {{2560, 1080}, 2}, {{2752, 1152}, 2},
                                         {{3440, 1440}, 3}, {{3840, 1600}, 3}, {{3840, 2160}, 2}, {{5120, 1440}, 4}, {{5120, 2160}, 3},
                                         {{1440, 2560}, 1}, {{1080, 1920}, 1}};
    for (const auto &[display, most] : each) check(Books::measure(display) == most, "how many books a display holds");
}

void cases()
{
    Books b = on({2194, 1463});
    b.setLeast(1, {600, 400});
    b.setLeast(2, {505, 122});
    b.setLeast(3, {480, 600});
    b.setLeast(4, {1300, 700});
    b.open(1, 0);
    check(b.views().size() == 1 && near(b.views()[0].books[0].width, 1.0), "one app fills the view");
    b.open(2, 0);
    check(b.views().size() == 1 && near(b.views()[0].books[1].width, 0.5), "the second takes the free book");
    b.open(3, 0);
    check(b.views().size() == 2 && b.find(3)->view == 1, "a full view is left alone");
    b.open(5, 0);
    check(b.find(5)->view == 1 && b.find(3)->view == 2, "a new view opens right after the one in use");
    b.close(5);
    (void)b.dragBook(0, 0, 0.6);
    b.minimize(2);
    check(b.views()[0].books.size() == 1, "the other fills the view");
    b.comeBack(2);
    check(near(b.views()[0].books[0].width, 0.6) && b.find(2)->book == 1, "a minimized one comes back to its side and width");
    b.minimize(1);
    b.minimize(2);
    check(b.views().size() == 1, "a view all put away closes up");
    b.comeBack(1);
    b.comeBack(2);
    check(b.find(1)->view == 0 && b.find(2)->view == 0 && b.find(1)->book == 0 && near(b.views()[0].books[0].width, 0.6), "a pair comes back a pair, whichever is first");
    check(near(b.dragBook(0, 0, 0.505), 0.5), "a line settles where the two are even");
    check(near(b.dragBook(0, 0, 0.0), 610.0 / 2184.0), "a line stops at what the app needs");
    check(b.even(0) && near(b.views()[0].books[0].width, 0.5) && !b.even(0), "a view is evened once");
    check(b.shareAs({{1, {745.0, 1300.0}}, {2, {504.0, 1300.0}}}) && near(b.views()[0].books[0].width, 745.0 / 1249.0), "a pair that came together keeps its widths");
    check(!b.shareAs({{1, {745.0, 1300.0}}}) && near(b.views()[0].books[0].width, 745.0 / 1249.0), "not without everyone in the view");
    (void)b.even(0);
    b.open(4, 1);
    check(b.find(4)->view == 1 && near(b.views()[1].books[1].width, 2.0 / 3.0), "an app that needs more counts as two books");
    check(b.setInBook(2, 1, true) && b.views()[0].books.size() == 1, "one above the other");
    check(b.setInBook(3, 2, true) && b.views()[0].books[0].rows.size() == 3, "three high");
    check(!b.setInBook(4, 2, true), "not where one would not fit");
    check(b.setAtEdge(3, 1, false) && b.find(3)->view == 0 && b.find(3)->book == 0, "a side edge takes that side's book");
    check(b.setAtEdge(4, 1, false) && b.find(4)->view == 0 && b.views()[0].books.size() == 1, "a full view gets a neighbour at its edge");
    b.setLeast(6, {2600, 400});
    b.open(6, 0);
    check(!b.setBeside(6, 1, true) && !b.setAlone(6, 1), "no place is offered to an app too big for the display");

    Books wide = on({3440, 1440});
    wide.open(1, 0);
    check(near(wide.standing(0, 0).first, 1.0 / 6.0) && near(wide.standing(0, 0).second, 2.0 / 3.0), "one alone stands in the middle, two books wide");
    wide.open(2, 0);
    check(near(wide.standing(0, 1).second, 0.5), "two share all of a view of three");
    wide.open(3, 0);
    check(wide.views().size() == 1 && near(wide.standing(0, 2).second, 1.0 / 3.0), "three fill it");
    wide.resize({1270, 714}, 10.0, 2);
    check(wide.views().size() == 2 && wide.views()[0].books.size() == 2, "a view of three is parted on a smaller display");

    Books tall = on({1440, 2560});
    tall.open(1, 0);
    tall.open(2, 0);
    check(tall.views().size() == 1 && tall.views()[0].books[0].rows.size() == 2, "an upright display puts the second below");
}

void anything(quint32 seed, int runs)
{
    std::mt19937 dice(seed);
    const auto chance = [&] { return std::uniform_real_distribution<double>(0.0, 1.0)(dice); };
    const auto below = [&](qsizetype n) { return qsizetype(std::uniform_int_distribution<int>(0, int(n) - 1)(dice)); };
    const QList<QSizeF> displays{{2194, 1463}, {1280, 800}, {2560, 1080}, {3440, 1440}, {5120, 1440}, {1440, 2560}};
    const QList<QSizeF> known{{600, 400}, {505, 122}, {480, 600}, {170, 150}, {800, 600}, {1010, 600}};
    for (int run = 0; run < runs; ++run) {
        Books b = on(displays[below(displays.size())]);
        QSet<WindowId> present;
        QStringList log;
        for (WindowId id = 1; id <= 10; ++id)
            b.setLeast(id, id <= WindowId(known.size()) ? known[id - 1] : QSizeF(100 + chance() * 1700, 100 + chance() * chance() * 900));
        QHash<WindowId, QSizeF> least;
        if (chance() < 0.4) {
            BookList columns;
            for (WindowId id = 1; id <= WindowId(2 + below(6)); ++id) {
                if (!columns.isEmpty() && chance() < 0.3) columns.last().rows.append(Row{id, 0.3});
                else columns.append(Book{0.1 + chance(), {Row{id, 1.0}}});
                present.insert(id);
                if (id == 8) break;
            }
            // The bound is drawn anew each time above, so what is there says what was dealt.
            b.deal(columns);
            log.append(QStringLiteral("deal"));
            whole(b, present, log);
        }
        for (int step = 0; step < 25; ++step) {
            const double op = chance();
            const QList<WindowId> on = present.values();
            const WindowId any = 1 + below(10);
            const WindowId id = on.isEmpty() ? any : on[below(on.size())];
            const WindowId other = on.isEmpty() ? any : on[below(on.size())];
            if (op < 0.3) {
                const qsizetype here = b.views().isEmpty() ? 0 : below(b.views().size());
                log.append(QStringLiteral("open %1 from %2").arg(any).arg(here));
                b.open(any, here);
                present.insert(any);
            } else if (on.isEmpty()) {
                continue;
            } else if (op < 0.38) {
                // Its least size goes with it.
                log.append(QStringLiteral("close %1").arg(id));
                b.close(id);
                present.remove(id);
            } else if (op < 0.55) {
                const qsizetype v = b.find(id)->view;
                const QString was = shown(b);
                QList<WindowId> all;
                if (chance() < 0.5) {
                    for (const Book &book : b.views()[v].books)
                        for (const Row &row : book.rows) all.append(row.window);
                } else {
                    all.append(id);
                }
                std::shuffle(all.begin(), all.end(), dice);
                for (WindowId away : std::as_const(all)) {
                    b.minimize(away);
                    present.remove(away);
                    log.append(QStringLiteral("minimize %1").arg(away));
                    whole(b, present, log);
                }
                if (chance() < 0.6) {
                    std::shuffle(all.begin(), all.end(), dice);
                    for (WindowId back : std::as_const(all)) {
                        b.open(back, 0);
                        present.insert(back);
                        log.append(QStringLiteral("back %1").arg(back));
                    }
                    if (shown(b) != was) {
                        std::cerr << "FAIL: put away and back, not as it was\n  " << was.toStdString() << "\n  " << shown(b).toStdString() << "\n  "
                                  << log.join(QStringLiteral(", ")).toStdString() << '\n';
                        std::exit(1);
                    }
                }
            } else if (op < 0.8) {
                const Books before = b;
                const int kind = int(below(5));
                const bool side = chance() < 0.5;
                log.append(QStringLiteral("drop %1 on %2 as %3 %4").arg(id).arg(other).arg(kind).arg(side));
                const bool done = kind == 0 ? b.setBeside(id, other, side) : kind == 1 ? b.setInBook(id, other, side)
                    : kind == 2 ? b.setAtEdge(id, other, side) : kind == 3 ? b.setAlone(id, other) : b.swap(id, other);
                if (!done && shown(b) != shown(before)) check(false, "a drop refused changes nothing");
            } else if (op < 0.88) {
                const qsizetype v = below(b.views().size());
                const BookList books = b.views()[v].books;
                const qsizetype k = below(books.size());
                if (books.size() > 1) (void)b.dragBook(v, below(books.size() - 1), chance());
                if (books[k].rows.size() > 1) (void)b.dragRow(v, k, below(books[k].rows.size() - 1), chance());
                log.append(QStringLiteral("lines"));
            } else if (op < 0.92) {
                (void)b.even(below(b.views().size()));
                log.append(QStringLiteral("even"));
            } else if (op < 0.96) {
                b.setLeast(id, {100 + chance() * 1200, 100 + chance() * 500});
                log.append(QStringLiteral("%1 asks for more").arg(id));
                b.makeRoomFor(id);
            } else {
                const QSizeF to = displays[below(displays.size())];
                log.append(QStringLiteral("display %1").arg(to.width()));
                b.resize(to - QSizeF(10.0, 86.0), 10.0, Books::measure(to));
            }
            whole(b, present, log);
        }
    }
}
}

int main(int argc, char **argv)
{
    measures();
    cases();
    anything(argc > 1 ? quint32(std::atoi(argv[1])) : 1, argc > 2 ? std::atoi(argv[2]) : 400);
    std::cout << "Board books checks passed\n";
    return 0;
}
