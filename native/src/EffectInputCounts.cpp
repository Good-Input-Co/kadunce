/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// How many keys, clicks and touches each application received, totalled since
// Kadunce started, for the wallpaper (docs/TETTEGOUCHE-CONTEXT.md § Input
// counts). Counts only: never which key or where. Keyed by the focused
// window's application at the moment of the press; the presses arrive from
// the typed-keyboard spy (EffectKeys.cpp).
#include "EffectInternal.h"
#include <QJsonDocument>
#include <QJsonObject>

namespace Kadunce
{

void Effect::countInput()
{
    ++m_inputs;
    QString app = KWin::effects ? applicationIdentity(KWin::effects->activeWindow()) : QString();
    if (app.isEmpty()) app = QStringLiteral("desktop");
    // A bounded table: applications seen in one session stay well under it.
    if (!m_inputCounts.contains(app) && m_inputCounts.size() >= 256) return;
    ++m_inputCounts[app];
}

QString Effect::inputCounts() const
{
    if (!callerMayDrive()) return {};
    QJsonObject counts;
    for (auto it = m_inputCounts.cbegin(); it != m_inputCounts.cend(); ++it)
        counts.insert(it.key(), double(it.value()));
    QJsonObject reply;
    reply.insert(QStringLiteral("schema"), QStringLiteral("co.goodinput.kadunce.input-counts"));
    reply.insert(QStringLiteral("version"), 1);
    reply.insert(QStringLiteral("counts"), counts);
    return QString::fromUtf8(QJsonDocument(reply).toJson(QJsonDocument::Compact));
}

} // namespace Kadunce
