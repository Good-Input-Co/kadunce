/* SPDX-License-Identifier: GPL-2.0-or-later */
// Behavioral coverage of saved layouts: how a desk reads as groups, how a
// requested layout is cleaned up and matched against the windows open, how
// launched windows are claimed once, and the order the row is arranged in.
#include "BoardLayout.h"
#include "SavedLayout.h"
#include "WheelSpin.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <random>
#include <tuple>
#include <vector>

using namespace Kadunce::SavedLayouts;

namespace {
void require(bool value, const char *message)
{
    if (!value) { std::cerr << message << '\n'; std::exit(1); }
}

QString s(const char *text) { return QString::fromLatin1(text); }

QVariantMap requested(const QStringList &apps, bool stack)
{
    return {{s("apps"), apps}, {s("stack"), stack}};
}

// A Board read as a saved layout keeps it, as the shares of its display each
// place has, and stood again on another holding the same windows any way.
QList<BoardPlace> readBoard(const Kadunce::Board::Layout &board)
{
    QList<BoardPlace> places;
    const double half = board.gap() / 2.0;
    const QRectF room = board.area().adjusted(half, half, -half, -half);
    int run = 0;
    for (const auto &view : board.books()->views()) {
        for (const auto &book : view.books)
            for (const auto &row : book.rows) {
                const QRectF at = board.rectOf(board.placeOf(row.window)).adjusted(half, half, -half, -half);
                places.append({row.window, run, {(at.x() - room.x()) / room.width(), (at.y() - room.y()) / room.height(),
                                                 at.width() / room.width(), at.height() / room.height()}});
            }
        ++run;
    }
    return places;
}

void readsWhoStoodTogether()
{
    using namespace Kadunce::SavedLayouts;
    const QString a = QStringLiteral("a"), b = QStringLiteral("b"), c = QStringLiteral("c"), d = QStringLiteral("d");
    const QList<Stood> board{{{a}, 0, {0, 0, .5, 1}, true}, {{b, c}, 0, {.5, 0, .5, 1}, true}, {{d}, 1, {1, 0, 1, 1}, false}};
    const auto some = stoodOf(board, {b, d});
    require(some.size() == 2 && some.at(0).windows == QStringList{b} && some.at(1).run == 1, "only those asked for");
    QList<Stood> wider = board;
    for (Stood &place : wider) place.run += 3, place.shape.x -= 1;
    require(standsTheSame(board, wider), "where the view looks doesn't matter");
    wider[2].shape.width = .5;
    require(!standsTheSame(board, wider), "a size given since is another arrangement");
    wider[2].shape.width = 1;
    wider[1].run = 9;
    require(!standsTheSame(board, wider), "a pair parted is another arrangement");
    require(!standsTheSame(board, stoodOf(board, {a, b, d})) && standsTheSame({}, {}), "a Stack that lost a card is too");
}

void boardsComeBack()
{
    using namespace Kadunce::Board;
    std::mt19937 dice(7);
    const auto roll = [&dice](int below) { return int(dice() % unsigned(below)); };
    for (int round = 0; round < 400; ++round) {
        const QSizeF display = round % 2 ? QSizeF(2195, 1463) : QSizeF(1280, 800);
        const auto fresh = [&display](int windows) {
            Layout board(QRectF(QPointF(0, 0), display - QSizeF(0, 76)), 10.0);
            board.setBooks(2);
            for (int id = 1; id <= windows; ++id) (void)board.add({WindowId(id), QSizeF(200, 120), {}, {}, {}});
            return board;
        };
        const int windows = 1 + roll(9);
        Layout first = fresh(windows);
        BookList columns;
        QList<qsizetype> runs;
        for (int id = 1; id <= windows;) {
            Book book{0.3 + 0.1 * roll(5), {}};
            const int rows = std::min(windows - id + 1, 1 + roll(3) / 2);
            const double top = 0.3 + 0.1 * roll(5);
            for (int row = 0; row < rows; ++row) book.rows.append(Row{WindowId(id++), rows == 1 ? 1.0 : row ? 1.0 - top : top});
            columns.append(book);
            if (runs.isEmpty() || roll(3) == 0) runs.append(1);
            else ++runs.last();
        }
        (void)first.standAs(columns, runs);
        Layout second = fresh(windows + roll(3));
        const auto saved = readBoard(first);
        const auto [as, counts] = boardColumns(saved, 2, roll(2) == 1);
        (void)second.standAs(as, counts);
        require(first.books()->views().size() <= second.books()->views().size(), "every run comes back");
        for (int id = 1; id <= windows; ++id) {
            const QRectF was = first.rectOf(first.placeOf(WindowId(id)));
            const QRectF is = second.rectOf(second.placeOf(WindowId(id)));
            require(std::abs(was.x() - is.x()) < 0.5 && std::abs(was.y() - is.y()) < 0.5 && std::abs(was.width() - is.width()) < 0.5
                        && std::abs(was.height() - is.height()) < 0.5,
                    "each window stands where its layout has it");
        }
        require(!second.standAs(as, counts), "and stood already, nothing moves");
    }
    // Kept before runs were: what was in view, then the rest beside it, or
    // each by itself where windows open alone.
    const QList<BoardPlace> old{{1, -1, {0.5, 0.0, 0.5, 1.0}}, {2, -1, {0.0, 0.0, 0.49, 1.0}}, {3, -1, {}}, {4, -1, {}}};
    const auto beside = boardColumns(old, 2, false);
    require(beside.second == QList<qsizetype>{4} && beside.first.at(0).rows.first().window == 2 && beside.first.at(2).rows.first().window == 3,
            "an old layout is one run");
    require(boardColumns(old, 2, true).second == (QList<qsizetype>{2, 1, 1}), "or a pair and each other alone");
}

void wheelSpins()
{
    using namespace std::chrono_literals;
    const auto spun = [](int notches, std::chrono::microseconds apart, int all) {
        Kadunce::WheelSpin wheel;
        int books = 0;
        for (int n = 0; n < notches; ++n) books += wheel.moves(1, 5s + n * apart, all);
        return books;
    };
    const int few[]{0, 1, 1, 2, 3, 4, 5, 5};
    const int many[]{0, 1, 1, 5, 10, 15, 20, 20};
    for (int notches = 1; notches < 8; ++notches) {
        require(spun(notches, 40ms, 6) == few[notches] && spun(notches, 40ms, 21) == many[notches], "a quick spin goes by quarters of the Board");
        require(spun(notches, 0ms, 6) == few[notches], "as one turned all at once does");
        require(spun(notches, 300ms, 21) == notches, "notches turned apart move one each");
    }
    Kadunce::WheelSpin wheel;
    for (int n = 0; n < 6; ++n) (void)wheel.moves(1, 5s + n * 30ms, 6);
    require(wheel.moves(-1, 5s + 200ms, 6) == 1 && wheel.moves(-1, 5s + 230ms, 6) == 0, "turned the other way, it counts anew");
}

void workspaceFlicks()
{
    using namespace std::chrono_literals;
    const auto spun = [](int notches, std::chrono::microseconds apart, double by) {
        Kadunce::WorkspaceFlick wheel;
        int gone = 0;
        for (int n = 0; n < notches; ++n) gone += wheel.moves(by, false, false, 5s + n * apart);
        return gone;
    };
    require(spun(1, 0ms, 1.0) == 1 && spun(1, 0ms, -1.0) == -1, "a notch goes one workspace");
    require(spun(12, 30ms, 1.0) == 1 && spun(40, 150ms, -1.0) == -1, "a spin goes no further, however long");
    require(spun(1, 0ms, 5.0) == 1, "nor do notches told all at once");
    require(spun(3, 300ms, 1.0) == 3, "notches turned apart go one each");
    require(spun(40, 10ms, 0.125) == 1 && spun(7, 300ms, 0.125) == 0 && spun(8, 300ms, 0.125) == 1, "a fine wheel's steps add up to a notch");
    // Let spin, a wheel slows to a stop: `speed` notches a second, `drag` less
    // each second, told every `step` of a notch.
    const auto coasted = [](double step, double speed, double drag) {
        Kadunce::WorkspaceFlick wheel;
        int gone = 0;
        const double far = speed * speed / (2.0 * drag);
        for (double turned = step; turned < far; turned += step)
            gone += wheel.moves(step, false, false, 5s + std::chrono::microseconds(std::llround(
                (speed - std::sqrt(speed * speed - 2.0 * drag * turned)) / drag * 1e6)));
        return gone;
    };
    for (const double step : {1.0, 0.125, 1.0 / 120.0})
        for (const double speed : {8.0, 15.0, 40.0})
            for (const double drag : {2.0, 4.0})
                require(coasted(step, speed, drag) == 1, "a wheel coasting to a stop has gone once");
    // By hand, each stroke or notch after a pause is a flick of its own.
    const auto turned = [](std::initializer_list<int> waits) {
        Kadunce::WorkspaceFlick wheel;
        auto at = std::chrono::microseconds(5s);
        std::vector<int> went{wheel.moves(1.0, false, false, at)};
        for (const int wait : waits) went.push_back(wheel.moves(1.0, false, false, at += std::chrono::milliseconds(wait)));
        return went;
    };
    using Went = std::vector<int>;
    require(turned({120, 280, 120, 280, 120, 280}) == Went{1, 0, 1, 0, 1, 0, 1}, "strokes of two notches go one each");
    require(turned({40, 40, 40, 40, 300, 40, 40, 40, 40, 300}) == Went{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}, "and so do longer ones");
    require(turned({200, 450, 450, 450}) == Went{1, 0, 1, 1, 1} && turned({240, 500, 500, 1000, 1400}) == Went{1, 0, 1, 1, 1, 1}, "quick notches do not hold back slow ones");
    require(turned({200, 200, 200, 300, 300, 300}) == Went{1, 0, 0, 0, 1, 1, 1}, "nor does a steady turn that slows");
    // One slowing by 4 a second each second, its last wait the longest it can be.
    require(turned({114, 121, 129, 138, 150, 165, 186, 225, 293, 707}) == Went{1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, "a coasting wheel's last notch is still its own");
    require(turned({114, 121, 129, 138, 150, 165, 186, 225, 293, 707, 900}).back() == 1, "a notch it could not have reached is a new flick");
    Kadunce::WorkspaceFlick wheel;
    require(wheel.moves(1.0, false, false, 5s) == 1 && wheel.moves(-1.0, false, false, 5s + 60ms) == -1, "turned back, it comes back at once");
    require(wheel.moves(1.0, true, false, 6s) == 1 && wheel.moves(1.0, true, false, 6s + 50ms) == 0, "a tilted wheel held goes one");

    Kadunce::WorkspaceFlick pad;
    const auto swipe = [&pad](double by, bool sideways, std::chrono::microseconds from, int steps) {
        int gone = 0;
        for (int n = 0; n < steps; ++n) gone += pad.moves(by, sideways, true, from + n * 8ms);
        (void)pad.moves(0.0, sideways, true, from + steps * 8ms);
        return gone;
    };
    require(swipe(0.4, true, 10s, 60) == 1, "two fingers go one, however far");
    require(swipe(0.4, true, 10s + 600ms, 20) == 1 && swipe(-0.4, false, 11s, 20) == -1, "and one again once they have lifted");
    require(swipe(0.02, true, 12s, 20) == 0, "a brush of the pad goes nowhere");
    // Resting mid swipe is still that swipe; drawn back, it does not return.
    require(pad.moves(1.2, true, true, 20s) == 1 && pad.moves(-2.0, true, true, 20s + 500ms) == 0, "until they lift, a swipe has gone once");
}

void wheelStaysWithWhatItBegan()
{
    using namespace std::chrono_literals;
    const QPointF here(500, 400);
    Kadunce::WheelHold wheel;
    require(wheel.onStack(true, here, 5s) && wheel.onStack(true, here, 5s + 300ms), "over a Stack, each notch steps it");
    require(!wheel.onStack(false, here + QPointF(300, 0), 5s + 500ms), "moved to another card, it is the row's at once");
    require(!wheel.onStack(true, here + QPointF(310, 4), 5s + 1400ms) && !wheel.onStack(true, here + QPointF(300, 0), 5s + 2300ms),
            "a Stack that slides under it does not take it");
    require(wheel.onStack(true, here + QPointF(300, 0), 5s + 3400ms), "until the wheel has rested");
    require(!wheel.onStack(false, here, 9s) && wheel.onStack(true, here + QPointF(60, 0), 9s + 100ms), "or the pointer goes to a Stack");
    require(!wheel.onStack(false, here + QPointF(60, 0), 9s + 200ms), "and with no Stack there, there is none to step");
}
} // namespace

int main()
{
    // The desk reads entry by entry; each app once for each of its windows.
    {
        const auto groups = deskGroups({
            {s("com.mitchellh.ghostty"), s("claude")},
            {s("zen")},
            {s("")},
            {s("org.kde.kate"), s("")},
            {s("com.mitchellh.ghostty")},
        });
        require(groups.size() == 4, "an empty entry is left out");
        require(groups.at(0) == Group{{s("com.mitchellh.ghostty"), s("claude")}, true}, "a Stack front first");
        require(groups.at(1) == Group{{s("zen")}, false}, "a lone card");
        require(groups.at(2) == Group{{s("org.kde.kate")}, false},
                "a Stack left with one app stands alone");
        require(groups.at(3) == Group{{s("com.mitchellh.ghostty")}, false}, "a second window of an app stands for itself");
        require(toVariant(groups.at(0)).value(s("stack")).toBool()
                    && toVariant(groups.at(0)).value(s("apps")).toStringList().size() == 2,
                "a group reads out as apps and stack");
    }

    // A request is cleaned: blanks go, a group of several apps
    // that is not a Stack stands each alone.
    {
        const auto groups = groupsFrom({
            requested({s("ghostty"), s(" claude "), s("")}, true),
            requested({s("zen"), s("org.kde.kate")}, false),
            requested({s(""), s("ghostty")}, true),
            requested({s("mail")}, true),
            {},
        });
        require(groups.size() == 5, "five groups remain");
        require(groups.at(0) == Group{{s("ghostty"), s("claude")}, true}, "a Stack keeps its order");
        require(groups.at(1) == Group{{s("zen")}, false} && groups.at(2) == Group{{s("org.kde.kate")}, false},
                "a group that is not a Stack stands each app alone");
        require(groups.at(3) == Group{{s("ghostty")}, false} && groups.at(4) == Group{{s("mail")}, false}, "a Stack of one stands alone, a second window too");
        require(groupsFrom({requested({}, true)}).isEmpty(), "a request naming no app is empty");

        QStringList many;
        for (int i = 0; i < 80; ++i) many.append(s("app") + QString::number(i));
        int apps = 0;
        for (const auto &group : groupsFrom({requested(many, true)})) apps += int(group.apps.size());
        require(apps == MaximumApps, "a request is cut at the most a desk holds");
    }

    // Matching: an app open anywhere uses its front-most window; the rest
    // are launched.
    {
        const QList<Group> groups{{{s("ghostty"), s("claude")}, true}, {{s("zen")}, false}};
        const auto plan = planArrangement(groups, {
            {s("claude.desktop"), s("w-front")},
            {s("claude"), s("w-back")},
            {s("firefox"), s("w-other")},
        });
        require(plan.launch == QStringList{s("ghostty"), s("zen")}, "apps not running are launched");
        require(plan.alreadyOpen == QStringList{s("claude")}, "an app running is not");
        require(plan.places.size() == 3, "one slot per app");
        require(plan.places.at(1).windowId == QLatin1String("w-front")
                    && plan.places.at(1).state == Slot::State::Ready,
                "the front-most window of an open app goes to its place at once");
        require(plan.places.at(0).state == Slot::State::Waiting && plan.places.at(2).group == 1,
                "launched apps wait, each in its group");
    }

    // An app named more than once has a window for each time.
    {
        const QList<Group> two{{{s("ghostty")}, false}, {{s("kcalc")}, false}, {{s("ghostty.desktop")}, false}};
        const auto fresh = planArrangement(two, {});
        require(fresh.launch == QStringList{s("ghostty"), s("kcalc"), s("ghostty.desktop")} && fresh.again == QStringList{s("ghostty.desktop")},
                "one is launched, and then opens another window");
        LayoutRun run(s("two"), fresh);
        require(run.claim(s("ghostty"), s("g1")) && run.claim(s("ghostty"), s("g2")) && !run.claim(s("ghostty"), s("g3")), "each of its windows has a place");
        require(run.slotFor(s("g1"))->group == 0 && run.slotFor(s("g2"))->group == 2, "in the order they come");
        LayoutRun single(s("single"), fresh);
        require(single.opensFurther().isEmpty(), "none is given up before the first has come");
        require(single.claim(s("ghostty"), s("g1")) && single.opensFurther().size() == 1, "then the further one is waited for");
        single.doWithout(single.opensFurther().first());
        require(single.opensFurther().isEmpty() && single.missed() == 1 && single.places().at(1).state == Slot::State::Waiting, "and gone without, the rest as they were");
        const auto one = planArrangement(two, {{s("ghostty"), s("w1")}});
        require(one.alreadyOpen == QStringList{s("ghostty")} && one.again == QStringList{s("ghostty.desktop")}, "with one open it opens one more");
        const auto both = planArrangement(two, {{s("ghostty"), s("w1")}, {s("ghostty"), s("w2")}, {s("kcalc"), s("k")}});
        require(both.launch.isEmpty() && both.places.at(2).windowId == QLatin1String("w2"), "with both open, nothing is launched");
        const auto away = planArrangement(two, {{s("ghostty"), s("w1"), true}, {s("ghostty"), s("w2")}});
        require(away.places.at(0).windowId == QLatin1String("w2") && away.places.at(2).elsewhere == QLatin1String("w1") && away.again == QStringList{s("ghostty.desktop")},
                "one on another workspace stays there while another is opened");
        LayoutRun over(s("over"), planArrangement(two, {{s("ghostty"), s("w1"), true}}));
        require(over.claim(s("ghostty"), s("g1")) && over.opensAnother().size() == 1 && over.bringOver(s("w1")) && over.slotFor(s("w1"))->group == 2,
                "one that opens a single other window has the one elsewhere come over for its further place");
    }

    // A run: launched windows are claimed once, placed, and the row comes
    // out group by group with each Stack front first.
    {
        const QList<Group> groups{
            {{s("ghostty"), s("claude")}, true},
            {{s("zen")}, false},
            {{s("mail")}, false},
        };
        LayoutRun run(s("t1"), planArrangement(groups, {{s("claude"), s("w-claude")}}));
        require(run.token() == QLatin1String("t1"), "the run keeps its token");
        require(run.ready().size() == 1, "the open app is ready at once");
        require(!run.claim(s("claude"), s("w-claude-2")), "an app already placed claims no second window");
        require(run.claim(s("org.mitchellh.ghostty"), s("w-ghost")) == false, "another app's window is not claimed");
        require(run.claim(s("ghostty.desktop"), s("w-ghost")), "the launched app's first window is claimed");
        require(!run.claim(s("ghostty"), s("w-ghost-2")), "and its second window is not");
        require(!run.claim(s("zen"), s("w-ghost")), "a window stands for one app only");
        require(run.ready().size() == 1, "a claimed window waits to be admitted");
        require(run.admitted(s("w-ghost")) && run.ready().size() == 2, "then it is ready");
        require(!run.admitted(s("w-ghost")), "admitted once");

        require(run.settle(s("w-ghost"), true), "ghostty is placed");
        require(!run.settle(s("w-ghost"), true), "and reported once");
        require(run.entries() == QList<QStringList>{{s("w-ghost")}}, "a Stack with one window so far is an entry of one");
        require(run.settle(s("w-claude"), true), "claude is placed");
        require(run.entries() == QList<QStringList>{{s("w-ghost"), s("w-claude")}},
                "the Stack forms in the listed order, whichever came first");
        require(!run.finished(), "zen and mail are still waited for");

        require(run.claim(s("zen"), s("w-zen")) && run.admitted(s("w-zen")), "zen arrives");
        run.expire();
        require(run.ready().size() == 1, "a window already ready still goes to its place after the wait");
        require(!run.claim(s("mail"), s("w-mail")), "nothing is claimed after the wait");
        require(run.settle(s("w-zen"), false), "zen could not be placed");
        require(run.finished(), "the run is over");
        require(run.placed() == 2 && run.missed() == 2, "two placed; one never came and one failed");
        require(run.entries() == QList<QStringList>{{s("w-ghost"), s("w-claude")}}, "only placed windows are arranged");
        require(run.slotFor(s("w-zen"))->appId == QLatin1String("zen"), "a window names its app");
    }

    // Lone apps keep the listed order; a run with everything open ends
    // as soon as every window has gone to its place.
    {
        const QList<Group> groups{{{s("b")}, false}, {{s("a")}, false}};
        LayoutRun run(s("t2"), planArrangement(groups, {{s("a"), s("w-a")}, {s("b"), s("w-b")}}));
        require(run.settle(s("w-a"), true) && run.settle(s("w-b"), true), "both placed");
        require(run.entries() == QList<QStringList>{{s("w-b")}, {s("w-a")}}, "the row follows the groups, not arrival");
        require(run.finished() && run.missed() == 0, "nothing missed");
    }

    // A cancelled run: what had not come is missed.
    {
        LayoutRun run(s("t3"), planArrangement({{{s("a"), s("b")}, true}}, {}));
        require(run.claim(s("a"), s("w-a")), "a arrives");
        run.expire();
        require(run.finished() && run.placed() == 0 && run.missed() == 2,
                "a claimed window not yet admitted is missed too");
    }

    // Places: a desk read with them keeps each group's display, and a
    // pane's shape; a pane with no shape it can stand in reads as a card.
    {
        const auto groups = deskGroups(QList<Entry>{
            {{s("claude")}, s("DP-1"), true, {0.0, 0.0, 0.5, 0.5}, {0.01, 0.02, 0.49, 0.46}},
            {{s("settings"), s("notes")}, s("DP-1"), true, {0.0, 0.5, 0.5, 0.5}, {}},
            {{s("ghostty")}, s("DP-1"), true, {0.5, 0.0, 0.5, 1.0}, {}},
            {{s("zen")}, s("eDP-1"), false, {}, {0.01, 0.04, 0.98, 0.94}, true},
            {{s("kate")}, s("DP-1"), true, {0.5, 0.0, 0.7, 1.0}, {}},
        });
        require(groups.size() == 5, "every entry with an app is a group");
        require(groups.at(0).display == s("DP-1") && groups.at(0).pane
                    && groups.at(0).shape == Shape{0.0, 0.0, 0.5, 0.5}, "a pane keeps its display and shape");
        require(groups.at(1).stack && groups.at(1).pane, "a pane with cards behind it is a Stack and a pane");
        require(groups.at(3).display == s("eDP-1") && !groups.at(3).pane, "a card keeps its display");
        require(groups.at(3).picture == Shape{0.01, 0.04, 0.98, 0.94} && groups.at(1).picture == Shape{},
                "where a front window was drawn is kept for the picture, when it is known");
        require(!groups.at(4).pane, "a shape that runs off its display is no pane's");
        require(groups.at(3).shown && !groups.at(4).shown, "the one seen on its display is kept as seen");

        // What is read is what a requester sends back.
        QList<QVariantMap> sent;
        for (const auto &group : groups) sent.append(toVariant(group));
        require(!sent.at(3).contains(s("pane")) && sent.at(3).value(s("display")).toString() == s("eDP-1"),
                "a card is sent with its display and no shape");
        require(sent.at(3).value(s("shown")).toBool() && !sent.at(4).contains(s("shown")), "seen is sent only when so");
        const auto back = groupsFrom(sent);
        require(back == groups, "groups come back as they were read");

        // A group kept before places were stands as before.
        const auto old = groupsFrom({requested({s("zen")}, false), requested({s("a"), s("b")}, false)});
        require(old.size() == 3 && old.at(0).display.isEmpty() && !old.at(0).pane, "no place is no place");

        // The shapes a display's panes take, once their windows came.
        const QSet<int> monitor{0, 1, 2};
        const QHash<int, QString> all{{0, s("w-claude")}, {1, s("w-settings")}, {2, s("w-ghostty")}, {3, s("w-zen")}};
        const auto shapes = paneShapes(groups, monitor, all);
        require(shapes.size() == 3 && shapes.at(2) == PaneShape{s("w-ghostty"), {0.5, 0.0, 0.5, 1.0}},
                "each pane of the display with its shape, in order");
        require(paneShapes(groups, QSet<int>{3}, all).isEmpty(), "a display of cards has no shapes");
        require(paneShapes(groups, monitor, {{0, s("w-claude")}, {2, s("w-ghostty")}}).isEmpty(),
                "a pane that never came leaves the layout as its display laid it out");
        auto over = groups;
        over[2].shape = {0.25, 0.0, 0.75, 1.0};
        require(paneShapes(over, monitor, all).isEmpty(), "shapes lying over each other are not stood");

        // A run answers each group's front window, and one display's entries.
        Plan plan = planArrangement(groups, {{s("claude"), s("w1")}, {s("notes"), s("w2")}, {s("settings"), s("w3")},
                                             {s("zen"), s("w4")}});
        LayoutRun run(s("t"), plan);
        for (const auto &slot : run.ready()) (void)run.settle(slot.windowId, true);
        require(run.frontOf(0) == s("w1") && run.frontOf(1) == s("w3") && run.frontOf(2).isEmpty(),
                "the front of a group is its first application placed");
        const QSet<int> tablet{3};
        require(run.entries(&tablet) == QList<QStringList>{{s("w4")}}, "one display's entries");
        require(run.entries().size() == 3, "every entry without a display named");
    }

    {
        // A monitor moved to another port keeps its layouts.
        const QStringList saved{s("eDP-1"), s("DP-1")};
        require(displayStandingFor(s("DP-1"), {s("eDP-1"), s("DP-2")}, saved) == s("DP-2"),
                "the one plugged-in display stands for the one the layout misses");
        require(displayStandingFor(s("eDP-1"), {s("eDP-1"), s("DP-2")}, saved) == s("eDP-1"), "a connected one is itself");
        require(displayStandingFor(s("DP-1"), {s("eDP-1")}, saved).isEmpty(), "no plugged-in display, none stands in");
        require(displayStandingFor(s("DP-1"), {s("eDP-1"), s("DP-2"), s("DP-3")}, saved).isEmpty(),
                "two that could be meant, none is guessed");
        require(displayStandingFor(s("DP-1"), {s("eDP-1"), s("DP-2")}, {s("DP-1"), s("DP-3")}).isEmpty(),
                "a layout missing two monitors guesses neither");
        require(displayStandingFor(s("DP-1"), {s("eDP-1"), s("DP-2")}, {s("DP-1"), s("DP-2")}).isEmpty(),
                "a display the layout already uses stands for no other");
        require(displayStandingFor(s("eDP-1"), {s("DP-2")}, saved).isEmpty(), "a monitor never stands for the built-in screen");
    }

    // A Board's groups keep their run, and a shape out of view with it.
    {
        Entry entry;
        entry.apps = {s("zen")};
        entry.display = s("DP-1");
        entry.pane = true;
        entry.run = 2;
        entry.shape = {1.5, 0.0, 0.5, 1.0};
        const auto groups = deskGroups({entry});
        require(groups.first().pane && groups.first().run == 2 && groups.first().shape == entry.shape, "read with its run");
        const auto back = groupsFrom({toVariant(groups.first())});
        require(back == groups, "and asked for as it was read");
        auto off = toVariant(groups.first());
        off.remove(s("run"));
        require(!groupsFrom({off}).first().pane, "a shape out of view is no pane without one");
    }
    // An application open on another workspace is launched for another window,
    // and the one it has comes over only when none opens.
    {
        const auto groups = groupsFrom({requested({s("claude")}, false), requested({s("spotify")}, false), requested({s("mail")}, false)});
        const Plan plan = planArrangement(groups, {{s("claude"), s("c1"), true}, {s("spotify"), s("s1"), true},
                                                   {s("mail"), s("m1"), true}, {s("mail"), s("m2"), false}});
        require(plan.launch == QStringList{s("claude"), s("spotify")} && plan.again == plan.launch, "both are to open another");
        require(plan.alreadyOpen == QStringList{s("mail")}, "one on this workspace is used");
        LayoutRun run(s("t"), plan);
        require(run.opensAnother().size() == 2 && !run.finished(), "they are waited for");
        require(run.claim(s("claude"), s("c2")) && run.opensAnother().size() == 1, "a new window takes the place");
        require(!run.bringOver(s("c1")), "so the old one stays");
        require(run.bringOver(s("s1")) && !run.bringOver(s("s1")) && run.opensAnother().isEmpty(), "one that opens none comes over, once");
        (void)run.admitted(s("c2"));
        for (const auto &slot : run.ready()) (void)run.settle(slot.windowId, true);
        require(run.finished() && run.placed() == 3, "and all three stand");
        const auto stood = run.stood({0, 1, 2});
        require(stood.size() == 3 && stood.first().windows == QStringList{s("c2")} && stood.first().run == -1, "each group with its windows");
    }
    // Two displays' Boards opened on one: a run of one never joins a run of the other.
    {
        QList<QVariantMap> asked;
        for (const auto &[app, display, x] : {std::tuple{"a", "DP-1", 0.0}, {"b", "DP-1", 0.5}, {"c", "eDP-1", 0.0}, {"d", "eDP-1", 0.5}})
            asked.append({{s("apps"), QStringList{s(app)}}, {s("display"), s(display)}, {s("pane"), true}, {s("run"), 0},
                          {s("x"), x}, {s("y"), 0.0}, {s("width"), 0.5}, {s("height"), 1.0}});
        LayoutRun run(s("t"), planArrangement(groupsFrom(asked), {}));
        for (const char *app : {"a", "b", "c", "d"}) {
            require(run.claim(s(app), s(app)) && run.admitted(s(app)) && run.settle(s(app), true), "each comes");
        }
        QList<BoardPlace> places;
        for (const auto &stood : run.stood({0, 1, 2, 3})) places.append({Kadunce::Board::WindowId(places.size() + 1), stood.run, stood.shape});
        const auto [columns, runs] = boardColumns(places, 2, false);
        require(runs == (QList<qsizetype>{2, 2}) && columns.at(1).rows.first().window == 2 && columns.at(2).rows.first().window == 3,
                "two displays on one are two runs");
        asked[0][s("x")] = std::numeric_limits<double>::quiet_NaN();
        require(!groupsFrom(asked).first().pane, "a shape that is no number is no pane's");
    }
    readsWhoStoodTogether();
    boardsComeBack();
    wheelSpins();
    workspaceFlicks();
    wheelStaysWithWhatItBegan();

    std::cout << "saved layout checks passed\n";
    return 0;
}
