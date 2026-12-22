/* SPDX-License-Identifier: GPL-2.0-or-later */
// The part of a box, turned about a point or not, that lies in a rect: as
// triangles in the box's own unturned coordinates, which a shader that knows
// the box draws. Cutting the triangles rather than the GL scissor keeps the
// cut where it is on every render target, whichever way up its rows run.
#pragma once

#include <QList>
#include <QPointF>
#include <QRectF>

#include <cmath>
#include <numbers>

namespace Kadunce
{
[[nodiscard]] inline QList<QPointF> trianglesInBox(const QRectF &box, const QRectF &rect,
                                                   double angle = 0.0, const QPointF &pivot = {})
{
    if (box.isEmpty() || rect.isEmpty()) return {};
    QList<QPointF> shape{rect.topLeft(), rect.topRight(), rect.bottomRight(), rect.bottomLeft()};
    if (angle != 0.0) {
        // The rect as the box sees it, turned back by the box's own turn.
        const double turn = -angle * std::numbers::pi / 180.0;
        const double c = std::cos(turn), s = std::sin(turn);
        for (QPointF &p : shape) {
            const QPointF d = p - pivot;
            p = pivot + QPointF(d.x() * c - d.y() * s, d.x() * s + d.y() * c);
        }
    }
    // Cut by each side of the box in turn: how far a point lies inside it.
    const auto cut = [&shape](const auto &inside) {
        QList<QPointF> kept;
        for (qsizetype i = 0; i < shape.size(); ++i) {
            const QPointF a = shape.at(i), b = shape.at((i + 1) % shape.size());
            const double from = inside(a), to = inside(b);
            if (from >= 0.0) kept.append(a);
            if ((from > 0.0 && to < 0.0) || (from < 0.0 && to > 0.0)) kept.append(a + (b - a) * (from / (from - to)));
        }
        shape = kept;
    };
    cut([&box](const QPointF &p) { return p.x() - box.left(); });
    cut([&box](const QPointF &p) { return box.right() - p.x(); });
    cut([&box](const QPointF &p) { return p.y() - box.top(); });
    cut([&box](const QPointF &p) { return box.bottom() - p.y(); });
    QList<QPointF> triangles;
    for (qsizetype i = 2; i < shape.size(); ++i) triangles << shape.at(0) << shape.at(i - 1) << shape.at(i);
    return triangles;
}
}
