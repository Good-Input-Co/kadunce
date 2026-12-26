/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "AppStart.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>

namespace Kadunce
{
namespace
{
constexpr int LookEveryMs = 1000;
constexpr int AnswerMs = 900;
// Gone twice running: one may hand over to another as it starts.
constexpr int GoneAfter = 2;
}

AppStart::AppStart(QObject *parent)
    : QObject(parent)
{
    m_again.setInterval(LookEveryMs);
    connect(&m_again, &QTimer::timeout, this, &AppStart::look);
}

void AppStart::begin(const PendingLaunch &application, std::function<void()> ended)
{
    end();
    m_application = application;
    m_ended = std::move(ended);
    look();
    m_again.start();
}

void AppStart::end()
{
    ++m_looks;
    m_again.stop();
    m_application.reset();
    m_ended = nullptr;
    m_before.reset();
    m_missed = 0;
    m_seen = false;
}

void AppStart::look()
{
    QDBusMessage message = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.systemd1"),
        QStringLiteral("/org/freedesktop/systemd1"), QStringLiteral("org.freedesktop.systemd1.Manager"),
        QStringLiteral("ListUnitsByPatterns"));
    message.setAutoStartService(false);
    message << QStringList{QStringLiteral("active"), QStringLiteral("activating")}
            << QStringList{QStringLiteral("app-*"), QStringLiteral("dbus-*")};
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message, AnswerMs), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, looks = m_looks](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusMessage reply = call->reply();
        if (looks != m_looks || !m_application || reply.type() != QDBusMessage::ReplyMessage
            || reply.signature() != QLatin1String("a(ssssssouso)")) return;
        QSet<QString> units;
        const QDBusArgument list = reply.arguments().constFirst().value<QDBusArgument>();
        list.beginArray();
        while (!list.atEnd()) {
            QString unit;
            list.beginStructure();
            list >> unit;
            list.endStructure();
            if (names(unit, *m_application)) units.insert(unit);
        }
        list.endArray();
        found(units);
    });
}

void AppStart::found(const QSet<QString> &units)
{
    if (!m_before) {
        m_before = units;
        return;
    }
    if (!(units - *m_before).isEmpty()) {
        m_seen = true;
        m_missed = 0;
    } else if (m_seen && ++m_missed >= GoneAfter) {
        const auto ended = std::exchange(m_ended, nullptr);
        end();
        if (ended) ended();
    }
}
} // namespace Kadunce
