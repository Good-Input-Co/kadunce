/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// Waiting dialogs drawn on their applications' cards, and the windows that
// float at their own size.
#include "EffectInternal.h"

namespace Kadunce
{
bool Effect::nothingInUse()
{
    const KWin::EffectWindow *active = KWin::effects->activeWindow();
    return !active || active->isDesktop();
}

void Effect::updateDrawnDialogs()
{
    // By its application's own display: asked of whichever is being drawn, one
    // without Spread would let go of it again in every frame.
    const auto spread = [this](KWin::EffectWindow *dialog) {
        if (m_board && m_board->leadStands(dependentLead(dialog))) return true;
        SessionScope scope(this, m_currentSession, stageKeyOf(dependentLead(dialog)));
        return m_cardStage->isActive() && m_cardStage->presentation() == CardPresentation::Spread;
    };
    bool changed = std::erase_if(m_drawnDialogs, [&](const auto &drawn) {
        return !m_heldDependents.contains(drawn.first) || drawn.first->isDeleted() || !spread(drawn.first); }) > 0;
    for (const auto &dialog : std::as_const(m_heldDependents)) {
        if (!dialog || dialog->isDeleted() || m_drawnDialogs.contains(dialog) || !spread(dialog)) continue;
        m_drawnDialogs.emplace(dialog, std::make_unique<KWin::EffectWindowVisibleRef>(dialog, KWin::EffectWindow::PAINT_DISABLED));
        changed = true;
    }
    if (changed) KWin::effects->addRepaintFull();
}

QList<KWin::EffectWindow *> Effect::drawnDialogsOf(const KWin::EffectWindow *lead) const
{
    QList<KWin::EffectWindow *> dialogs;
    if (m_drawnDialogs.empty()) return dialogs;
    for (auto *window : KWin::effects->stackingOrder()) {
        if (m_drawnDialogs.contains(window) && !window->isDeleted() && dependentLead(window) == lead)
            dialogs.append(window);
    }
    return dialogs;
}

bool Effect::paintDialogsOn(const KWin::RenderTarget &renderTarget,
                            const KWin::RenderViewport &viewport, KWin::EffectWindow *lead,
                            const QList<KWin::EffectWindow *> &dialogs, const KWin::Region &clip,
                            const KWin::WindowPaintData &leadData)
{
    for (auto *dialog : dialogs) {
        // Its application is scaled about its own corner and moved; the same
        // mapping about the dialog's corner moves it by its offset's change.
        const QPointF offset = dialog->pos() - lead->pos();
        KWin::WindowPaintData data;
        data.setOpacity(leadData.opacity());
        data.setXScale(leadData.xScale());
        data.setYScale(leadData.yScale());
        data.setXTranslation(leadData.xTranslation() + offset.x() * (leadData.xScale() - 1.0));
        data.setYTranslation(leadData.yTranslation() + offset.y() * (leadData.yScale() - 1.0));
        if (!qFuzzyIsNull(leadData.rotationAngle())) {
            const QVector3D origin = leadData.rotationOrigin();
            data.setRotationAngle(leadData.rotationAngle());
            data.setRotationOrigin(QVector3D(origin.x() - offset.x(), origin.y() - offset.y(), origin.z()));
        }
        if (!painted([&] {
                return KWin::effects->paintWindow(renderTarget, viewport, dialog,
                    PAINT_WINDOW_TRANSFORMED | PAINT_WINDOW_TRANSLUCENT, clip, data);
            }))
            return false;
    }
    return true;
}

bool Effect::isMessageWindow(const KWin::EffectWindow *window) const
{
    // A script or the system itself tells and asks through KDialog, whose
    // window then belongs to no application. As a card, the next window that
    // opened stood in front of it, and a warning went unseen.
    if (!window || window->isDeleted() || !window->window() || dependentLead(window)) return false;
    const QString identity = applicationIdentity(window);
    return identity.compare(QStringLiteral("org.kde.kdialog"), Qt::CaseInsensitive) == 0
        || identity.compare(QStringLiteral("kdialog"), Qt::CaseInsensitive) == 0;
}

bool Effect::floatsAtItsOwnSize(const KWin::EffectWindow *window) const
{
    if (!window || window->isDeleted() || !window->window() || !window->isNormalWindow()) return false;
    // Shuffle's own surfaces, Settings and Welcome, are drawn frameless at
    // one size on every display, as Search is.
    if (isShuffleSurface(window) && !window->hasDecoration()) return true;
    if (isMessageWindow(window)) return true;
    if (m_board && m_board->floatsOver(window, applicationIdentity(window))) return true;
    // A window that cannot be resized fills no pane and no Active card; a game a launcher starts is a card all the same (§4).
    const QSizeF least = window->window()->minSize();
    const QSizeF most = window->window()->maxSize();
    return least.width() > 0.0 && least.height() > 0.0 && least == most && (sizesItselfForCardStage(window), !m_sizesItself.value(window).launched);
}

}
