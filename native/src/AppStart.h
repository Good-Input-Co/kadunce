/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "PendingLaunch.h"

#include <QObject>
#include <QRegularExpression>
#include <QSet>
#include <QTimer>
#include <functional>

namespace Kadunce
{
// Whether an application asked to open is still starting, as the service
// manager says it: a desktop starts each in a unit named after it, which goes
// when the application does. Without one nothing is known, and nothing is
// ever waited for.
class AppStart final : public QObject
{
public:
    explicit AppStart(QObject *parent = nullptr);

    // Before it is started: a unit already there is not this start's.
    void begin(const PendingLaunch &application, std::function<void()> ended);
    void end();
    // Seen, and there at the last look.
    [[nodiscard]] bool starting() const { return m_seen && m_missed == 0; }

    // The unit's name holds the application's, its odd letters written out.
    [[nodiscard]] static bool names(const QString &unit, const PendingLaunch &application)
    {
        static const QRegularExpression written(QStringLiteral("\\\\x([0-9a-f]{2})"));
        QString name = unit.section(QLatin1Char('.'), 0, -2);
        for (auto match = written.match(name); match.hasMatch(); match = written.match(name, match.capturedStart() + 1))
            name.replace(match.capturedStart(), match.capturedLength(), QChar(match.captured(1).toInt(nullptr, 16)));
        name.replace(QLatin1Char('@'), QLatin1Char('-')).append(QLatin1Char('-'));
        for (const QString &identity : application.identities)
            if (name.contains(QLatin1Char('-') + identity + QLatin1Char('-'), Qt::CaseInsensitive)) return true;
        return false;
    }

private:
    void look();
    void found(const QSet<QString> &units);

    std::optional<PendingLaunch> m_application;
    std::function<void()> m_ended;
    std::optional<QSet<QString>> m_before;
    QTimer m_again;
    int m_looks = 0;
    int m_missed = 0;
    bool m_seen = false;
};
} // namespace Kadunce
