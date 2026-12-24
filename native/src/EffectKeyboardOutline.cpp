/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// The outline round the window the keyboard types in.
#include "EffectInternal.h"
#include "CardTuning.h"

namespace Kadunce
{
KWin::EffectWindow *Effect::keyboardOutlineWindow(KWin::LogicalOutput *screen)
{
    if (!m_showsKeyboardOutline || !m_keyboardOutlineShader || !m_keyboardEdgeShader || !screen || m_previewDesktop)
        return nullptr;
    // Nothing is outlined while a window is in hand, or while Spread, Table or
    // an open room's offer stands on the display.
    if (m_carriedWindow || grabStageKey()) return nullptr;
    if ((m_cardStage->isActive() && m_cardStage->presentation() == CardPresentation::Spread) || (m_board && m_board->spreadOpenOn(screen))) return nullptr;
    if (m_tablePresenter && m_tablePresenter->visible() && m_tablePresenterOutput == screen) return nullptr;
    if (m_roomOffer && m_roomOffer->output == screen) return nullptr;
    KWin::EffectWindow *active = KWin::effects->activeWindow();
    if (!active || active->isDeleted() || active->isMinimized() || active->isFullScreen()
        || !(active->isNormalWindow() || active->isDialog()) || active->screen() != screen
        || !active->isOnCurrentDesktop() || !paintedAsItStands(active)) return nullptr;
    // A lone window needs no marker: it is outlined only while another shows beside it on the display.
    const QRectF frame(active->frameGeometry());
    const auto order = KWin::effects->stackingOrder();
    for (KWin::EffectWindow *other : order) {
        if (!other || other == active || other->isDeleted() || other->isMinimized()
            || !(other->isNormalWindow() || other->isDialog()) || other->screen() != screen
            || !other->isOnCurrentDesktop() || !paintedAsItStands(other)) continue;
        // A dialog and the window it belongs to are one thing.
        if (other->mainWindows().contains(active) || active->mainWindows().contains(other)) continue;
        if (frame.contains(QRectF(other->frameGeometry()))) continue;
        return active;
    }
    return nullptr;
}

float Effect::keyboardOutlineOpacity(KWin::EffectWindow *window, const KWin::WindowPaintData &data) const
{
    if (!m_paintingOutput || window->screen() != m_paintingOutput) return 0.0F;
    const auto found = m_keyboardOutlines.constFind(m_paintingOutput->name());
    if (found == m_keyboardOutlines.cend() || found->window != window) return 0.0F;
    const int duration = motionDuration(KeyboardOutlineFadeMs, KWin::effects->animationTimeFactor());
    const double progress = std::clamp(double(found->since.elapsed()) / duration, 0.0, 1.0);
    return float((1.0 - std::pow(1.0 - progress, 3.0)) * data.opacity());
}

void Effect::paintKeyboardOutline(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
    KWin::EffectWindow *window, const KWin::Region &deviceRegion, const KWin::WindowPaintData &data)
{
    // A window's outline is drawn with its picture (drawWindow), in the trim or along its own corners.
    // This one lies over a trimmed window while a kept or offered picture stands in its place.
    if (!m_keyboardOutlineShader || !trimsCorners(window)) return;
    const float opacity = keyboardOutlineOpacity(window, data);
    if (opacity <= 0.0F) return;
    const QRectF frame(window->frameGeometry());
    const QRectF box(frame.x() + data.xTranslation(), frame.y() + data.yTranslation(),
                     frame.width() * data.xScale(), frame.height() * data.yScale());
    if (box.isEmpty()) return;
    QList<QVector2D> vertices;
    for (const auto &dirty : deviceRegion.rects()) {
        const auto part = QRectF(viewport.mapFromDeviceCoordinates(KWin::RectF(dirty))).intersected(box);
        if (part.isEmpty()) continue;
        vertices << QVector2D(part.topLeft()) << QVector2D(part.topRight()) << QVector2D(part.bottomLeft())
                 << QVector2D(part.bottomLeft()) << QVector2D(part.topRight()) << QVector2D(part.bottomRight());
    }
    if (vertices.isEmpty()) return;
    const QColor ink = keyboardOutlineInk();
    KWin::ShaderBinder binder(m_keyboardOutlineShader.get());
    auto matrix = viewport.projectionMatrix();
    matrix.scale(viewport.scale(), viewport.scale());
    m_keyboardOutlineShader->setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, matrix);
    m_keyboardOutlineShader->setUniform("destinationBox", QVector4D(box.x(), box.y(), box.width(), box.height()));
    m_keyboardOutlineShader->setUniform("outlineRadius", float(cardTuning().cornerRadius));
    m_keyboardOutlineShader->setUniform("outlineInk", QVector3D(ink.redF(), ink.greenF(), ink.blueF()));
    m_keyboardOutlineShader->setUniform("outlineOpacity", float(opacity * ink.alphaF()));
    m_keyboardOutlineShader->setUniform("outlineWidth", float(keyboardOutlineWidth()));
    m_keyboardOutlineShader->setColorspaceUniforms(KWin::ColorDescription::sRGB,
        renderTarget.colorDescription(), KWin::RenderingIntent::Perceptual);
    const bool blended = glIsEnabled(GL_BLEND);
    GLint srcRgb, dstRgb, srcAlpha, dstAlpha;
    glGetIntegerv(GL_BLEND_SRC_RGB, &srcRgb); glGetIntegerv(GL_BLEND_DST_RGB, &dstRgb);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &srcAlpha); glGetIntegerv(GL_BLEND_DST_ALPHA, &dstAlpha);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    auto *buffer = KWin::GLVertexBuffer::streamingBuffer();
    buffer->reset(); buffer->setVertices(vertices); buffer->render(GL_TRIANGLES);
    glBlendFuncSeparate(srcRgb, dstRgb, srcAlpha, dstAlpha);
    if (!blended) glDisable(GL_BLEND);
}
} // namespace Kadunce
