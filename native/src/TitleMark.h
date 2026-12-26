/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <QByteArray>
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>

namespace Kadunce
{
// What a Board keeps of a window's title, to tell windows of one application
// apart as they come back: a mark one title in 256 shares, so the file says
// nothing of the document or page. A title given to it is not held.
class TitleMark
{
public:
    TitleMark() = default;
    // Not explicit: wherever a mark is asked for, a title becomes one.
    TitleMark(const QString &title)
    {
        if (!title.isEmpty()) m_mark = QString::fromLatin1(QCryptographicHash::hash(title.toUtf8(), QCryptographicHash::Sha256).left(1).toHex());
    }
    [[nodiscard]] static TitleMark saved(const QJsonObject &from)
    {
        TitleMark mark;
        mark.m_mark = from.value(QStringLiteral("mark")).toString().left(2);
        return mark;
    }
    void saveIn(QJsonObject &to) const { to.insert(QStringLiteral("mark"), m_mark); }
    bool operator==(const TitleMark &) const = default;

private:
    QString m_mark;
};

// A Board saved with its titles, by a Kadunce from before there were marks,
// with the marks in their place.
[[nodiscard]] inline QJsonValue withoutTitles(const QJsonValue &saved)
{
    if (saved.isArray()) {
        QJsonArray out;
        for (const auto &each : saved.toArray()) out.append(withoutTitles(each));
        return out;
    }
    if (!saved.isObject()) return saved;
    QJsonObject out;
    const QJsonObject was = saved.toObject();
    for (auto each = was.begin(); each != was.end(); ++each) {
        if (each.key() == QLatin1String("title")) TitleMark(each.value().toString()).saveIn(out);
        else out.insert(each.key(), withoutTitles(each.value()));
    }
    return out;
}
} // namespace Kadunce
