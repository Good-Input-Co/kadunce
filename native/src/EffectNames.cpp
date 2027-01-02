/* SPDX-License-Identifier: GPL-2.0-or-later */

// Which workspace names are the person's. Table keeps them by desktop id in
// kaduncerc; a name given anywhere else, such as KDE's own workspace
// settings, is taken in as it is given and when Kadunce starts, so that no
// workspace the person named is ever dissolved for being empty.
#include <KApplicationTrader>
#include <KLocalizedString>
#include "EffectInternal.h"
#include "WorkspaceNames.h"

namespace Kadunce
{

QString newWorkspaceName()
{
    return i18nc("@label a workspace Table made empty, before an application names it", "New");
}

bool unnamedDesktop(const QString &name)
{
    return placeholderWorkspaceName(name, newWorkspaceName());
}

namespace
{
const QString ApplicationNamed = QStringLiteral("ApplicationNamedDesktops");
const QString Seen = QStringLiteral("SeenDesktops");

QStringList presentDesktops()
{
    QStringList ids;
    for (const KWin::VirtualDesktop *desktop : KWin::VirtualDesktopManager::self()->desktops())
        if (desktop) ids.append(desktop->id());
    return ids;
}

// Every desktop there while Kadunce runs, so that its next start can tell
// which were made without it.
void recordSeenDesktops()
{
    KConfigGroup group = KSharedConfig::openConfig(QStringLiteral("kaduncerc"))->group(QStringLiteral("Table"));
    const QStringList present = presentDesktops();
    if (present == group.readEntry(Seen, QStringList{})) return;
    group.writeEntry(Seen, present);
    group.sync();
}

bool installedApplicationName(const QString &name)
{
    const auto found = KApplicationTrader::query([&name](const KService::Ptr &service) {
        return service->name() == name;
    });
    return !found.isEmpty();
}
}

// Desktops someone set up without Kadunce, before it first came or while it
// was off, are theirs to keep, named or not, and stay when they are empty
// like a workspace named here. A PC from before the record was kept, which
// its other settings show, starts the record and keeps nothing more.
void Effect::keepDesktopsMadeWithoutKadunce()
{
    const KConfigGroup group = KSharedConfig::openConfig(QStringLiteral("kaduncerc"))->group(QStringLiteral("Table"));
    const bool firstStart = KConfig(QStringLiteral("kaduncerc"), KConfig::SimpleConfig).groupList().isEmpty();
    const QStringList present = presentDesktops();
    if (present.size() > 1 && (firstStart || group.hasKey(Seen))) {
        const QStringList seen = group.readEntry(Seen, QStringList{});
        qsizetype kept = 0;
        for (const QString &id : present) {
            if (seen.contains(id) || m_namedDesktops.contains(id)) continue;
            m_namedDesktops.append(id);
            ++kept;
        }
        if (kept > 0) {
            saveNamedDesktops();
            qInfo() << "Kadunce" << Revision << "keeps" << kept << "desktops made without it";
        }
    }
    recordSeenDesktops();
}

void Effect::watchDesktopNames()
{
    auto *manager = KWin::VirtualDesktopManager::self();
    if (!manager) return;
    const KConfigGroup group = KSharedConfig::openConfig(QStringLiteral("kaduncerc"))->group(QStringLiteral("Table"));
    for (const QString &entry : group.readEntry(ApplicationNamed, QStringList{})) {
        const qsizetype tab = entry.indexOf(QLatin1Char('\t'));
        if (tab > 0) m_applicationNamedDesktops.insert(entry.left(tab), entry.mid(tab + 1));
    }
    const auto watch = [this](KWin::VirtualDesktop *desktop) {
        if (!desktop) return;
        connect(desktop, &KWin::VirtualDesktop::nameChanged, this, [this, desktop] { adoptGivenName(desktop, false); });
    };
    for (KWin::VirtualDesktop *desktop : manager->desktops()) {
        watch(desktop);
        adoptGivenName(desktop, true);
    }
    // One made already named, as in KDE's settings, is taken in as it comes.
    connect(manager, &KWin::VirtualDesktopManager::desktopAdded, this, [this, watch](KWin::VirtualDesktop *desktop) {
        watch(desktop);
        adoptGivenName(desktop, false);
        recordSeenDesktops();
    });
    connect(manager, &KWin::VirtualDesktopManager::desktopRemoved, this, &recordSeenDesktops);
}

void Effect::adoptGivenName(KWin::VirtualDesktop *desktop, bool starting)
{
    if (!desktop || m_namedDesktops.contains(desktop->id())) return;
    const QString name = desktop->name();
    const auto given = m_applicationNamedDesktops.constFind(desktop->id());
    const std::optional<QString> givenByKadunce = given == m_applicationNamedDesktops.cend()
        ? std::nullopt : std::optional<QString>(*given);
    // Kadunce records each application name before it gives it, so a name
    // changed while it runs without that record is the person's own.
    const bool applicationsName = starting && !givenByKadunce && !unnamedDesktop(name) && installedApplicationName(name);
    if (!personsWorkspaceName(name, newWorkspaceName(), givenByKadunce, applicationsName)) return;
    m_namedDesktops.append(desktop->id());
    saveNamedDesktops();
    qInfo() << "Kadunce" << Revision << "keeps workspace" << name << "as named";
}

void Effect::nameAfterApplication(KWin::VirtualDesktop *desktop, const QString &name)
{
    if (!desktop) return;
    m_applicationNamedDesktops.insert(desktop->id(), name);
    QStringList entries;
    for (const KWin::VirtualDesktop *present : KWin::VirtualDesktopManager::self()->desktops()) {
        const auto given = m_applicationNamedDesktops.constFind(present->id());
        if (given != m_applicationNamedDesktops.cend()) entries.append(present->id() + QLatin1Char('\t') + *given);
    }
    KConfigGroup group = KSharedConfig::openConfig(QStringLiteral("kaduncerc"))->group(QStringLiteral("Table"));
    group.writeEntry(ApplicationNamed, entries);
    group.sync();
    desktop->setName(name);
}

} // namespace Kadunce
