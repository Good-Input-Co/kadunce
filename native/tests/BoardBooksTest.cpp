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

QList<WindowId> inOrder(const Books &books)
{
    QList<WindowId> out;
    for (const BookView &view : books.views())
        for (const Book &book : view.books)
            for (const Row &row : book.rows) out.append(row.window);
    return out;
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
        if (books.most() == 1 && view.size() > 1) fail("two books where a view holds one");
        for (qsizetype b = 0; b < view.size(); ++b) {
            const Book &book = view[b];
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
            if (view.size() <= books.most() && (left < -1e-4 || left + wide > 1.0 + 1e-4)) fail("a book past the edge");
        }
    }
    // Wherever the view can rest, whole books fill it, and one turn at a time
    // reaches every one of them.
    qsizetype turned = 0;
    for (const Books::Rest &rest : books.rests()) {
        const BookList &run = books.views()[rest.view].books;
        const BookList shows = run.mid(rest.book, books.most());
        double width = 0.0;
        for (const Book &book : shows) width += book.width;
        if (!near(width, 1.0)) fail("a view not filled");
        turned += rest.book == 0 ? shows.size() : 1;
        double left = books.leftOf(rest.view);
        for (qsizetype b = 0; b < rest.book; ++b) left += run[b].width;
        if (!near(left, rest.at)) fail("a view that rests beside its book");
    }
    for (const BookView &view : books.views()) turned -= view.books.size();
    if (turned != 0) fail("a book no view shows");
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
    const auto width = [&b](qsizetype view, qsizetype book) { return b.views()[view].books[book].width; };
    b.open(1, NoWindow);
    check(b.views().size() == 1 && near(width(0, 0), 1.0), "one app fills the view");
    b.open(2, 1);
    check(b.views().size() == 1 && near(width(0, 1), 0.5), "the second takes the free book");
    (void)b.dragBook(0, 0, 0.6);
    b.open(3, 2);
    check(b.views().size() == 1 && b.find(3)->book == 2 && near(width(0, 1), 0.4) && near(width(0, 2), 0.6), "the third has the width left beside the second");
    check(b.rests().size() == 2 && near(b.rests()[1].at, 0.6), "and the view turns by one book to it");
    check(near(b.dragBook(0, 1, 0.9), 0.9) && near(width(0, 0), 0.7) && near(width(0, 1), 0.3) && near(width(0, 2), 0.7),
          "the second sized gives the first and the third what is left");
    b.open(5, 2);
    check(b.find(5)->book == 2 && b.find(3)->book == 3 && near(width(0, 2), 0.7) && near(width(0, 3), 0.3), "one opens right after another, and the widths go on");
    check(near(b.dragBook(0, 0, 1.0), 1.0 - 515.0 / 2184.0), "a line stops at the least of any book along the run");
    (void)b.dragBook(0, 0, 0.7);
    b.close(5);
    check(near(width(0, 0), 0.7) && near(width(0, 1), 0.3) && near(width(0, 2), 0.7), "one closed, the run closes up");
    b.close(3);
    b.setLeast(3, {480, 600});
    (void)b.dragBook(0, 0, 0.6);
    b.minimize(2);
    check(b.views()[0].books.size() == 1 && near(width(0, 0), 1.0), "the other fills the view");
    b.comeBack(2);
    check(near(width(0, 0), 0.6) && b.find(2)->book == 1, "a minimized one comes back to its side and width");
    b.minimize(1);
    b.minimize(2);
    check(b.views().isEmpty(), "a view all put away closes up");
    b.comeBack(1);
    b.comeBack(2);
    check(b.find(1)->view == 0 && b.find(2)->view == 0 && b.find(1)->book == 0 && near(width(0, 0), 0.6), "a pair comes back a pair, whichever is first");
    check(near(b.dragBook(0, 0, 0.505), 0.5), "a line settles where the two are even");
    check(near(b.dragBook(0, 0, 0.0), 610.0 / 2184.0), "a line stops at what the app needs");
    check(b.even(0) && near(width(0, 0), 0.5) && !b.even(0), "a view is evened once");
    check(b.shareAs({{1, {745.0, 1300.0}}, {2, {504.0, 1300.0}}}) && near(width(0, 0), 745.0 / 1249.0), "a pair that came together keeps its widths");
    check(!b.shareAs({{1, {745.0, 1300.0}}}) && near(width(0, 0), 745.0 / 1249.0), "not without everyone in the view");
    b.open(3, 2);
    b.minimize(2);
    check(b.find(3)->book == 1 && near(width(0, 0), 745.0 / 1249.0), "the middle one put away, its neighbours share a view");
    b.comeBack(2);
    check(b.find(2)->book == 1 && b.find(3)->book == 2 && near(width(0, 1), 504.0 / 1249.0), "and it comes back between them");
    b.open(4, 3);
    check(b.views().size() == 2 && b.find(4)->view == 1 && near(width(0, 0), 745.0 / 1249.0) && near(width(0, 1), 504.0 / 1249.0), "one that needs more than is left opens by itself, the rest as they were");
    check(b.setBeside(4, 3, true), "and by hand it goes beside them");
    b.setLeast(4, {1310, 700});
    b.makeRoomFor(4);
    check(b.find(4)->view == 0, "and stays there though it needs a little more");
    check(b.views().size() == 1 && width(0, 3) * 2184.0 >= 1310.0, "the rest make room for one that needs more than is left");
    b.setLeast(5, {1000, 400});
    b.open(5, 3);
    check(b.views().size() == 2 && b.views()[0].books.size() == 4 && b.find(5)->view == 1, "one that cannot have its room there has a view of its own");
    b.close(5);
    check(b.views().size() == 1 && b.views()[0].books.size() == 4, "and where that is gone the run goes on");
    check(b.setAlone(3, 2) && b.find(3)->view == 1 && b.views()[0].books.size() == 3, "a view of its own never leaves less than a view beside it");
    b.close(4);
    check(b.setInBook(2, 1, true) && b.views()[0].books.size() == 1, "one above the other");
    b.setLeast(4, {1300, 700});
    check(b.setInBook(3, 2, true) && b.views()[0].books[0].rows.size() == 3, "three high");
    b.open(4, 3);
    check(!b.setInBook(4, 2, true), "not where one would not fit");
    check(b.setAtEdge(3, 1, false) && b.find(3)->view == 0 && b.find(3)->book == 0, "a side edge takes that side's book");
    b.setLeast(7, {2100, 200});
    b.open(7, 4);
    check(b.setAtEdge(7, 3, false) && b.find(7)->view == 0 && b.views()[0].books.size() == 1, "one too wide to share has a view of its own at that edge");
    b.setLeast(6, {2600, 400});
    b.open(6, 1);
    check(!b.setBeside(6, 1, true) && !b.setAlone(6, 1), "no place is offered to an app too big for the display");

    Books wide = on({3440, 1440});
    wide.open(1, NoWindow);
    check(near(wide.standing(0, 0).first, 1.0 / 6.0) && near(wide.standing(0, 0).second, 2.0 / 3.0), "one alone stands in the middle, two books wide");
    wide.open(2, 1);
    check(near(wide.standing(0, 1).second, 0.5), "two share all of a view of three");
    wide.open(3, 2);
    check(wide.views().size() == 1 && near(wide.standing(0, 2).second, 1.0 / 3.0), "three fill it");
    wide.resize({1270, 714}, 10.0, 2);
    check(wide.views().size() == 1 && wide.rests().size() == 2 && near(wide.views()[0].books[2].width, 0.5), "on a smaller display they are two to a view, one at a time");

    Books tall = on({1440, 2560});
    tall.open(1, NoWindow);
    tall.open(2, 1);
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
        b.setOpens(chance() < 0.7 ? Books::Opens::AsFits : chance() < 0.5 ? Books::Opens::Beside : Books::Opens::Alone);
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
            // In one order every time, so that a run can be had again.
            QList<WindowId> on = present.values();
            std::sort(on.begin(), on.end());
            const WindowId any = 1 + below(10);
            const WindowId id = on.isEmpty() ? any : on[below(on.size())];
            const WindowId other = on.isEmpty() ? any : on[below(on.size())];
            if (op < 0.3) {
                log.append(QStringLiteral("open %1 after %2").arg(any).arg(other));
                b.open(any, other);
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
                const QList<WindowId> order = inOrder(b);
                const qsizetype views = b.views().size();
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
                        b.open(back, NoWindow);
                        present.insert(back);
                        log.append(QStringLiteral("back %1").arg(back));
                    }
                    // Runs parted while an app needed more may be one again.
                    if (shown(b) != was && (b.views().size() >= views || inOrder(b) != order)) {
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
            // In Spread each put away stands among the rest, and those as
            // they do without it.
            QList<Books::Sleeper> sleepers;
            for (const auto one : present)
                if (b.isAway(one)) sleepers.append(Books::Sleeper{one});
            Books shown = b;
            shown.layAsleep(sleepers);
            QList<WindowId> stood, stand;
            for (const auto &[books, list] : {std::pair(&b, &stood), std::pair(&shown, &stand)})
                for (const BookView &view : books->views())
                    for (const Book &book : view.books)
                        for (const Row &row : book.rows)
                            if (!book.asleep) list->append(row.window);
            const bool all = std::all_of(sleepers.cbegin(), sleepers.cend(), [&](const auto &one) { return shown.find(one.window).has_value(); });
            const bool sized = std::all_of(stood.cbegin(), stood.cend(), [&](WindowId one) {
                const auto was = b.find(one), now = shown.find(one);
                return now && near(b.standing(was->view, was->book).second, shown.standing(now->view, now->book).second);
            });
            if (stood != stand || !all || !sized) {
                std::cerr << "put away, it is not shown among the rest\n";
                std::exit(1);
            }
        }
    }
}
// One that opens leaves a view that stands full as it is, whether it says at
// once or a moment later how much room it needs.
void arrivals()
{
    for (const Books::Opens opens : {Books::Opens::Beside, Books::Opens::Alone, Books::Opens::AsFits}) {
        for (const double needs : {240.0, 900.0, 1200.0, 1640.0, 2100.0}) {
            for (const bool late : {false, true}) {
                for (const bool uneven : {false, true}) {
                    Books b(QSizeF(2185, 1453), 10.0, 2);
                    b.setOpens(opens);
                    for (WindowId id : {1, 2, 3, 4}) b.setLeast(id, {240, 160});
                    b.open(1, NoWindow);
                    check(b.setBeside(2, 1, true) || (b.open(2, 1), b.setBeside(2, 1, true)) || b.views().size() == 1, "a pair");
                    if (uneven) (void)b.dragBook(0, 0, 0.7);
                    const QString pair = shown(b);
                    if (!late) b.setLeast(3, {needs, 400});
                    b.open(3, 2);
                    b.setLeast(3, {needs, 400});
                    b.makeRoomFor(3);
                    if (!shown(b).startsWith(pair) || inOrder(b) != QList<WindowId>{1, 2, 3}) {
                        std::cerr << "FAIL: one that opened changed the pair beside it\n  " << pair.toStdString() << "\n  " << shown(b).toStdString() << '\n';
                        std::exit(1);
                    }
                    b.close(3);
                    check(shown(b) == pair, "and once it closes the pair is as it was");
                    if (opens != Books::Opens::Beside) continue;
                    // Two that open at once, the first saying last what it needs.
                    b.setLeast(3, {240, 160});
                    b.open(3, 2);
                    b.open(4, 3);
                    b.setLeast(3, {needs, 400});
                    b.makeRoomFor(3);
                    check(shown(b).startsWith(pair), "nor does the first of two");
                }
            }
        }
    }
}
}

// A card made narrower by hand and stood at a side leaves the rest of its view
// to the next app, which takes that and moves nothing, however apps open.
void emptyHalf()
{
    for (const Books::Opens opens : {Books::Opens::Beside, Books::Opens::Alone, Books::Opens::AsFits}) {
        for (const double x : {0.0, 1.0}) {
            Books b(QSizeF(2185, 1453), 10.0, 2);
            b.setOpens(opens);
            b.setSizesAlone(true);
            for (WindowId id : {1, 2, 3}) b.setLeast(id, {240, 160});
            b.open(1, NoWindow);
            check(b.standAlone(1, Stand{QSizeF(0.4, 1.0), x, 0.5}), "stood at a side");
            b.open(2, 1);
            check(b.views().size() == 1 && inOrder(b) == (x == 0.0 ? QList<WindowId>{1, 2} : QList<WindowId>{2, 1}), "the new one beside it, where it was empty");
            const BookList &books = b.views().first().books;
            check(std::abs(books[x == 0.0 ? 0 : 1].width - 0.4) < 1e-6, "and the card as wide as it was");
            b.close(2);
            check(std::abs(b.stand(0).size.width() - 0.4) < 1e-6 && b.stand(0).x == x, "that stands as before once the new one closes");
            // One too wide for what is left, and one that is to stand apart.
            b.setLeast(3, {1500, 160});
            if (opens == Books::Opens::Alone) {
                b.open(3, 1);
                check(b.views().size() == 2, "too wide: a view of its own");
                b.close(3);
            }
            b.setOpens(Books::Opens::Apart);
            b.open(2, 1);
            check(b.views().size() == 2, "apart: a view of its own");
        }
    }
    // In the middle, or as a quarter, it leaves no half.
    for (const Stand &stand : {Stand{QSizeF(0.5, 1.0), 0.5, 0.5}, Stand{QSizeF(0.5, 0.5), 0.0, 0.0}}) {
        Books b(QSizeF(2185, 1453), 10.0, 2);
        b.setOpens(Books::Opens::Alone);
        b.setSizesAlone(true);
        for (WindowId id : {1, 2}) b.setLeast(id, {240, 160});
        b.open(1, NoWindow);
        check(b.standAlone(1, stand), "stood");
        b.open(2, 1);
        check(b.views().size() == 2, "no half beside it: a view of its own");
    }
}

// One of a run put away, then a wider display: the rest keep their widths
// when they are put away and come back there.
void awayThenWider()
{
    Books b(QSizeF(1920, 1080), 10.0, 2);
    for (WindowId id : {1, 2, 3}) b.setLeast(id, {200, 160});
    b.deal({{0.3, {Row{1, 1.0}}}, {0.7, {Row{2, 1.0}}}, {0.3, {Row{3, 1.0}}}}, {3});
    b.minimize(2);
    const QString pair = shown(b);
    b.resize(QSizeF(3430, 1354), 10.0, 3);
    const QString was = shown(b);
    check(was == pair, "a wider display leaves a pair as wide");
    b.minimize(3);
    b.open(3, NoWindow);
    check(shown(b) == was, "and put away there and back it still is");
    b.open(2, NoWindow);
    check(inOrder(b) == QList<WindowId>{1, 2, 3}, "the one put away before returns to its side");
}

// Minimized, one stands in Spread where it was and as wide, and the rest are
// as they are without it.
void asleep()
{
    const auto lays = [](Books b, const QList<Books::Sleeper> &sleepers) {
        for (const Books::Sleeper &one : sleepers) b.minimize(one.window);
        b.layAsleep(sleepers);
        return shown(b).remove(QStringLiteral("*1.000"));
    };
    const auto is = [](const QString &was, const char *want, const char *what) {
        if (was == QLatin1String(want)) return;
        std::cerr << was.toStdString() << '\n';
        check(false, what);
    };
    Books three({2174, 1377}, 10, 2);
    for (WindowId one : {1, 2, 3}) three.open(one, one - 1);
    check(three.views().size() == 1, "three are one row");
    is(lays(three, {{2}}), "0.500:1 | 0.500:2 | 0.500:3", "asleep in the middle");
    is(lays(three, {{1}}), "0.500:1 | 0.500:2 | 0.500:3", "asleep first");
    is(lays(three, {{3}}), "0.500:1 | 0.500:2 | 0.500:3", "asleep last");
    is(lays(three, {{2}, {3}}), "1.000:1 | 0.500:2 | 0.500:3", "two asleep side by side");
    is(lays(three, {{3}, {2}, {1}}), "0.500:1 | 0.500:2 | 0.500:3", "all three asleep");
    Books pair({2174, 1377}, 10, 2);
    pair.open(1, NoWindow);
    pair.open(2, 1);
    is(lays(pair, {{2}}), "1.000:1 | 0.500:2", "one of two asleep");
    is(lays(pair, {{1}}), "0.500:1 | 1.000:2", "the other asleep");
    Books at = pair;
    at.minimize(2);
    at.layAsleep({{2}});
    check(at.rests().size() == 2 && near(at.rests()[1].at, 0.75), "each stands in the middle in turn");
    check(pair.setInBook(2, 1, true), "one above the other");
    is(lays(pair, {{2}}), "1.000:1 | 1.000:2", "asleep from below another");
    is(lays(pair, {{1}}), "1.000:1 | 1.000:2", "asleep from above another");
    Books apart({1260, 700}, 10, 2);
    apart.setOpens(Books::Opens::Alone);
    for (WindowId one : {1, 2, 3}) apart.open(one, one - 1);
    is(lays(apart, {{2}}), "1.000:1  ||  1.000:2  ||  1.000:3", "asleep in a view of its own");
    Books wide({3420, 1377}, 10, 3);
    wide.open(1, NoWindow);
    wide.open(2, 1);
    is(lays(wide, {{2}}), "0.667:1 | 0.500:2", "beside one in the middle of a wide display");
    // Out of a Stack, beside who is left of it.
    three.layAsleep({{9, 2}});
    is(shown(three).remove(QStringLiteral("*1.000")), "0.500:1 | 0.500:2 | 0.500:9 | 0.500:3", "asleep out of a Stack");
}

int main(int argc, char **argv)
{
    measures();
    cases();
    arrivals();
    asleep();
    awayThenWider();
    emptyHalf();
    anything(argc > 1 ? quint32(std::atoi(argv[1])) : 1, argc > 2 ? std::atoi(argv[2]) : 400);
    std::cout << "Board books checks passed\n";
    return 0;
}
