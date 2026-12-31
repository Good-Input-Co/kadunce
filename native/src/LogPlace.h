/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#include <QDebug>
#include <QLoggingCategory>
#include <QPointF>
#include <QString>

namespace Kadunce {
// The place of a finger or the pointer, for a log line. On the on-screen keys
// a place is a key, so a run of them is what the person typed, a password
// included; the log outlives the session and goes to support. Left out unless
// someone asks for places by name: QT_LOGGING_RULES="kadunce.places.info=true".
inline const QLoggingCategory &placesLog()
{
    static const QLoggingCategory category("kadunce.places", QtWarningMsg);
    return category;
}

inline QString logPlace(const QPointF &place)
{
    return placesLog().isInfoEnabled() ? QStringLiteral("(%1,%2)").arg(place.x()).arg(place.y())
                                       : QStringLiteral("(place not kept)");
}
} // namespace Kadunce
