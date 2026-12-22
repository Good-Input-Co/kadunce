// SPDX-License-Identifier: GPL-2.0-or-later
#include "BoxClip.h"
#include <cstdlib>
#include <iostream>
using namespace Kadunce;
void check(bool ok, const char *message) {
    if (!ok) { std::cerr << message << '\n'; std::exit(1); }
}
double area(const QList<QPointF> &t) {
    double sum = 0.0;
    for (qsizetype i = 0; i + 2 < t.size(); i += 3) {
        const QPointF a = t[i + 1] - t[i], b = t[i + 2] - t[i];
        sum += std::abs(a.x() * b.y() - a.y() * b.x()) / 2.0;
    }
    return sum;
}
bool near(double a, double b) { return std::abs(a - b) < 1e-6; }
int main() {
    const QRectF box(100, 50, 400, 200);
    check(near(area(trianglesInBox(box, QRectF(0, 0, 1000, 1000))), 400 * 200), "a box wholly inside was not drawn whole");
    check(trianglesInBox(box, QRectF(100, 300, 400, 100)).isEmpty(), "something was drawn below the box");
    // Only the strip asked for, where it was asked for.
    const auto strip = trianglesInBox(box, QRectF(450, 40, 200, 60));
    check(near(area(strip), 50 * 50), "a corner strip has the wrong size");
    for (const QPointF &p : strip) check(p.x() >= 450 && p.x() <= 500 && p.y() >= 50 && p.y() <= 100, "a strip was drawn elsewhere");
    // Turned a quarter about its middle, it stands 200 wide and 400 tall.
    const QPointF middle = box.center();
    check(near(area(trianglesInBox(box, QRectF(0, -200, 1000, 1000), 90, middle)), 400 * 200), "a turned box was cut");
    check(near(area(trianglesInBox(box, QRectF(0, middle.y(), 1000, 1000), 90, middle)), 200 * 200), "half a turned box is wrong");
    check(trianglesInBox(box, QRectF(100, 50, 90, 200), 90, middle).isEmpty(), "a turned box was drawn where it no longer stands");
    // Clockwise as the display sees it: its right end is the lower one.
    for (const QPointF &p : trianglesInBox(box, QRectF(0, middle.y() + 100, 1000, 1000), 90, middle))
        check(p.x() >= 399.999, "a box was turned the wrong way");
    // Cut into a grid, the pieces add up to the whole.
    double sum = 0.0;
    for (int x = 0; x < 600; x += 50)
        for (int y = 0; y < 400; y += 50) sum += area(trianglesInBox(box, QRectF(x, y, 50, 50), 7.0, middle));
    check(near(sum, 400 * 200), "pieces of a turned box leave a gap or overlap");
}
