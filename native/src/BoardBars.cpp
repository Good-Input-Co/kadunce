/* SPDX-License-Identifier: GPL-2.0-or-later */

// The title bars of a Stack in a Board's Spread: drawn over its cards, and in
// the hand. Held, one passes through the others as it is pulled or the wheel
// turns; drawn aside, its card comes out onto the place map. Where each is
// stays the desktop stage's (DesktopStageBoardBars.cpp).
#include "BoardCarry.h"
#include "BoardInput.h"
#include "BoardStage.h"
#include "CardTuning.h"
#include "EffectInternal.h"
#include "SurfaceTone.h"

#include <core/colorspace.h>
#include <core/output.h>
#include <effect/effecthandler.h>
#include <opengl/glshader.h>
#include <opengl/glshadermanager.h>
#include <opengl/gltexture.h>
#include <opengl/glvertexbuffer.h>
#include <window.h>

#include <KLocalizedString>

#include <QPainter>
#include <QPainterPath>

namespace Kadunce
{
namespace
{
QVector3D inkOf(const QColor &color) { return QVector3D(float(color.redF()), float(color.greenF()), float(color.blueF())); }

QString displayNameAt(QPointF at)
{
    const KWin::LogicalOutput *output = KWin::effects->screenAt(at.toPoint());
    return output ? output->name() : QString();
}

// How much of a title bar its icon has.
constexpr double IconWide = 34.0;

// The height of the bar its window draws itself.
double ownBar(const KWin::EffectWindow *window)
{
    const KWin::Window *client = window->window();
    return client ? std::max(0.0, double(client->clientGeometry().y() - client->frameGeometry().y())) : 0.0;
}

// The three buttons every title bar has: down, up and close.
void drawButtons(QPainter &painter, const QColor &ink, double right, double middle)
{
    constexpr double Apart = 26.0, Half = 4.0;
    painter.setPen(QPen(ink, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    const QPointF close(right, middle), up(right - Apart, middle), down(right - 2.0 * Apart, middle);
    painter.drawLine(close + QPointF(-Half, -Half), close + QPointF(Half, Half));
    painter.drawLine(close + QPointF(-Half, Half), close + QPointF(Half, -Half));
    painter.drawPolyline(QPolygonF{up + QPointF(-Half - 1, Half / 2), up + QPointF(0, -Half / 2 - 0.5), up + QPointF(Half + 1, Half / 2)});
    painter.drawPolyline(QPolygonF{down + QPointF(-Half - 1, -Half / 2), down + QPointF(0, Half / 2 + 0.5), down + QPointF(Half + 1, -Half / 2)});
}
}

void BoardStage::setBar(Drawn &drawn, const std::optional<BoardBar> &bar)
{
    if (bar) {
        if (!drawn.bar || drawn.barLeaves) drawn.barSince.start();
        drawn.bar = bar;
        drawn.barLeaves = false;
    } else if (drawn.bar && !drawn.barLeaves) {
        drawn.barLeaves = true;
        drawn.barSince.start();
    }
}

double BoardStage::barShown(const Drawn &drawn) const
{
    if (!drawn.bar || drawn.bar->rung < 0) return 0.0;
    const double t = std::clamp(double(drawn.barSince.elapsed()) / std::max(1, drawn.barLeaves ? drawn.travel : travelDuration()), 0.0, 1.0);
    return drawn.barLeaves ? 1.0 - t : t * drawn.bar->out;
}

std::optional<BoardStage::Barred> BoardStage::barred(const Drawn &drawn, const QRectF &box) const
{
    if (!drawn.bar || drawn.bar->rung < 0 || !drawn.window || box.isEmpty()) return std::nullopt;
    const double shown = barShown(drawn);
    if (drawn.barLeaves ? shown <= 0.0 : !drawn.spread) return std::nullopt;
    const QSizeF frame = QRectF(drawn.window->frameGeometry()).size();
    if (frame.isEmpty()) return std::nullopt;
    const BoardBar &bar = *drawn.bar;
    // In the hand with its Stack, they get smaller together.
    const double own = drawnNow(drawn).width();
    const double by = (carries(drawn.window) || carries(drawn.front)) && own > 0.0 ? box.width() / own : 1.0;
    Barred card;
    card.box = box;
    // As wide as its card, and cut below. One that keeps another shape is
    // drawn no larger than its place would show it.
    constexpr double Fits = 1.1;
    card.scale = std::min(box.width() / frame.width(), Fits * (box.height() + bar.lift * by) / frame.height());
    // Its own title bar lies under this one, and nothing else of it. No
    // shorter than that one, it takes its place as Spread opens and gives it
    // back as Spread closes; over a window without one it slides in and out.
    const double itsOwn = ownBar(drawn.window) * card.scale;
    const double risen = drawn.barLeaves || bar.out <= 0.0 ? shown : std::min(1.0, shown / bar.out);
    card.bar = QRectF(box.topLeft(), QSizeF(box.width(), std::min(box.height(), std::max(itsOwn, bar.height * by * risen))));
    // The two never show their names and buttons at once.
    constexpr double Covers = 0.4;
    card.cover = itsOwn > 0.0 ? std::min(1.0, shown / Covers) : 1.0;
    card.words = std::clamp((shown - Covers) / (1.0 - Covers), 0.0, 1.0);
    const double down = std::max(0.0, card.bar.height() - itsOwn);
    const QSizeF size = frame * card.scale;
    card.picture = QRectF(QPointF(box.center().x() - size.width() / 2.0, box.y() + down), size);
    card.seen = box;
    // Under the corners of the one in front it shows, and no further.
    if (bar.covered > 0.0) card.seen.setHeight(std::min(box.height(), bar.covered * by + 2.0 * cardTuning().cornerRadius));
    return card;
}

bool BoardStage::paintBarred(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, KWin::EffectWindow *window,
                             int mask, const KWin::Region &deviceRegion, KWin::WindowPaintData &data, const Drawn &drawn, const Barred &card)
{
    const QRectF frame(window->frameGeometry());
    const double opacity = data.opacity();
    const KWin::Region clip = deviceRegion & KWin::Region(viewport.mapToDeviceCoordinatesAligned(KWin::RectF(card.seen)));
    // Where its window ends before its card does, the card's backing shows.
    if (m_effect->m_destinationShader && !card.picture.adjusted(-0.5, -0.5, 0.5, 0.5).contains(card.seen))
        paintCardBacking(m_effect->m_destinationShader.get(), renderTarget, viewport, clip, card.box, float(opacity));
    data.setXScale(data.xScale() * card.scale);
    data.setYScale(data.yScale() * card.scale);
    data.setXTranslation(data.xTranslation() + card.picture.x() - frame.x());
    data.setYTranslation(data.yTranslation() + card.picture.y() - frame.y());
    m_effect->m_fanApertureWindow = window;
    m_effect->m_fanPaintSize = QSizeF(data.xScale(), data.yScale());
    m_effect->m_fanApertureOrigin = (card.seen.topLeft() - card.picture.topLeft()) * viewport.scale();
    m_effect->m_fanApertureSize = card.seen.size() * viewport.scale();
    m_effect->m_fanApertureRadius = float(cardTuning().cornerRadius * std::min(1.0, card.scale) * viewport.scale());
    const auto uncut = qScopeGuard([this] {
        m_effect->m_fanApertureWindow = nullptr;
        m_effect->m_fanPaintSize = {};
        m_effect->m_fanApertureOrigin = {};
        m_effect->m_fanApertureSize = {};
        m_effect->m_fanApertureRadius = 0.0F;
    });
    const bool done = painted([&] {
        return KWin::effects->paintWindow(renderTarget, viewport, window, mask | KWin::Effect::PAINT_WINDOW_TRANSFORMED, clip, data);
    });
    // Drawn with its card, so whatever stands over that stands over it.
    drawBar(renderTarget, viewport, deviceRegion, window, *drawn.bar, card, opacity);
    return done;
}

void BoardStage::drawBar(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, const KWin::Region &deviceRegion,
                         KWin::EffectWindow *window, const BoardBar &bar, const Barred &card, double opacity)
{
    const double cover = card.cover * opacity, shown = card.words * opacity;
    if (cover <= 0.0 || card.bar.height() < 1.0 || !KWin::effects->isOpenGLCompositing()) return;
    // With another before it a card is its title bar and nothing more, so none of
    // its content shows as two pass each other.
    const QRectF filled = bar.rung > 0 && bar.covered > 0.0 ? card.seen : card.bar;
    QList<QRectF> parts;
    for (const auto &dirty : deviceRegion.rects())
        if (const QRectF part = QRectF(viewport.mapFromDeviceCoordinates(KWin::RectF(dirty))).intersected(filled); !part.isEmpty()) parts.append(part);
    if (parts.isEmpty()) return;
    const float corner = float(cardTuning().cornerRadius * std::min(1.0, card.scale));
    // As the title bar every window draws, light or dark; held, nearer its words.
    const SurfaceTone &tone = SurfaceTone::current();
    const QVector3D ground = inkOf(tone.ground), words = inkOf(tone.text);
    constexpr float Held = 0.136f;
    m_effect->fillDestinationParts(renderTarget, viewport, parts, card.box, float(cover), 0.f, bar.held ? ground + (words - ground) * Held : ground, corner);
    if (bar.held) {
        // The highlight, unless it would not show on the title bar.
        constexpr double Apart = 0.25;
        const QVector3D accent = inkOf(tone.accent), luma(0.299f, 0.587f, 0.114f);
        const QVector3D ink = std::abs(QVector3D::dotProduct(accent - ground, luma)) < Apart ? words : accent;
        for (const double in : {0.0, 1.0}) {
            const QRectF ring = card.bar.adjusted(in, in, -in, -in);
            m_effect->fillDestinationParts(renderTarget, viewport, parts, ring, 0.f, float(shown), ink, std::max(0.f, corner - float(in)));
        }
    } else {
        m_effect->fillDestinationParts(renderTarget, viewport, parts, card.box, 0.f, float(0.16 * cover), words, corner);
    }
    // Drawn at the display's own pixels, for the size it rests at.
    const double ratio = std::max(1.0, viewport.scale()), high = bar.height / std::max(0.01, bar.out);
    const QSize size(qRound(bar.wide), qRound(high));
    if (size.width() < 40 || size.height() < 8) return;
    const QString app = m_effect->applicationDisplayName(window), title = window->caption();
    const QString note = bar.held ? i18nc("@info the place of a card in its Stack, of how many", "%1 of %2", bar.place, bar.of)
        : bar.more > 0 ? i18ncp("@info cards of a Stack out of sight", "%1 more behind", "%1 more behind", bar.more) : QString();
    const bool buttons = bar.rung == 0 && note.isEmpty();
    BarPicture &picture = m_bars[window];
    const QString of = QStringLiteral("%1x%2@%3|%4|%5|").arg(size.width()).arg(size.height()).arg(ratio).arg(buttons).arg(tone.text.name())
        + note + QLatin1Char('|') + app + QLatin1Char('|') + title;
    if (picture.of != of) {
        const double by = size.height() / Board::StackBars::Highest, wide = size.width() / by, middle = Board::StackBars::Highest / 2.0;
        QFont font;
        font.setPixelSize(13);
        const QFontMetricsF measure(font);
        const auto inkAt = [&tone](int alpha) {
            QColor color = tone.text;
            color.setAlpha(alpha);
            return color;
        };
        const QColor ink = inkAt(235), dim = inkAt(tone.dark() ? 150 : 170);
        const auto drawn = [&](double length, const auto &draw) {
            QImage image((QSizeF(length * by, size.height()) * ratio).toSize().expandedTo(QSize(1, 1)), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            image.setDevicePixelRatio(ratio);
            QPainter painter(&image);
            painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
            painter.scale(by, by);
            painter.setFont(font);
            draw(painter);
            painter.end();
            auto texture = std::shared_ptr<KWin::GLTexture>(KWin::GLTexture::upload(image).release());
            if (texture) texture->setFilter(GL_LINEAR);
            return texture;
        };
        const double length = note.isEmpty() ? 0.0 : std::ceil(measure.horizontalAdvance(note)) + 2.0;
        const double end = buttons && wide > 220.0 ? 90.0 : length > 0.0 ? length + 25.0 : 12.0;
        picture = {};
        picture.of = of;
        picture.endWide = end * by;
        if (end > 12.0) picture.end = drawn(end, [&](QPainter &painter) {
            if (note.isEmpty()) return drawButtons(painter, inkAt(215), end - 17.0, middle);
            painter.setPen(bar.held ? ink : dim);
            painter.drawText(QRectF(0, 0, end - 12.0, 30), Qt::AlignRight | Qt::AlignVCenter, note);
        });
        picture.words = drawn(std::max(IconWide, wide - end), [&](QPainter &painter) {
            window->icon().paint(&painter, QRect(10, int(middle) - 8, 16, 16));
            // Too small to read, a name is left out.
            constexpr double Readable = 0.55;
            double left = IconWide;
            const double right = wide - end;
            if (by < Readable || right - left <= 24.0) return;
            const QString name = measure.elidedText(app, Qt::ElideRight, right - left);
            painter.setPen(ink);
            painter.drawText(QRectF(left, 0, right - left, 30), Qt::AlignLeft | Qt::AlignVCenter, name);
            left += measure.horizontalAdvance(name) + 8.0;
            if (right - left <= 24.0 || title == app) return;
            painter.setPen(dim);
            painter.drawText(QRectF(left, 0, right - left, 30), Qt::AlignLeft | Qt::AlignVCenter, measure.elidedText(title, Qt::ElideRight, right - left));
        });
    }
    // Each end keeps to its own side while the card is not yet as wide as it
    // will be, the words cut where the other begins.
    const double scale = viewport.scale(), by = card.bar.height() / high, end = std::min(card.bar.width(), picture.endWide * by);
    const QRectF left = card.bar.adjusted(0, 0, -end, 0), right(card.bar.right() - end, card.bar.top(), end, card.bar.height());
    KWin::ShaderBinder binder(KWin::ShaderTrait::MapTexture | KWin::ShaderTrait::Modulate);
    auto *shader = KWin::ShaderManager::instance()->getBoundShader();
    shader->setColorspaceUniforms(KWin::ColorDescription::sRGB, renderTarget.colorDescription(), KWin::RenderingIntent::Perceptual);
    const bool blended = glIsEnabled(GL_BLEND);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    auto matrix = viewport.projectionMatrix();
    matrix.scale(scale, scale);
    shader->setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, matrix);
    // Cut by its own triangles to its part and to what is drawn again, as the
    // bar under it is, so neither is ever drawn without the other.
    const auto draws = [&](const std::shared_ptr<KWin::GLTexture> &texture, const QRectF &side, const QRectF &part, double strength) {
        if (!texture || strength <= 0.0) return;
        const QRectF whole(QPointF(std::round(side.x() * scale) / scale, std::round(side.y() * scale) / scale), QSizeF(texture->size()) / ratio * by);
        // Its first row is its top, as an uploaded picture's is.
        const auto corner = [&whole](QPointF at) {
            return KWin::GLVertex2D{QVector2D(at), QVector2D(float((at.x() - whole.x()) / whole.width()), float((at.y() - whole.y()) / whole.height()))};
        };
        QList<KWin::GLVertex2D> vertices;
        for (const QRectF &dirty : std::as_const(parts)) {
            const QRectF cut = dirty.intersected(part).intersected(whole);
            if (cut.isEmpty()) continue;
            vertices << corner(cut.topLeft()) << corner(cut.topRight()) << corner(cut.bottomLeft())
                     << corner(cut.bottomLeft()) << corner(cut.topRight()) << corner(cut.bottomRight());
        }
        if (vertices.isEmpty()) return;
        shader->setUniform(KWin::GLShader::Vec4Uniform::ModulationConstant, QVector4D(1.0f, 1.0f, 1.0f, 1.0f) * float(strength));
        texture->bind();
        auto *buffer = KWin::GLVertexBuffer::streamingBuffer();
        buffer->reset();
        buffer->setVertices(vertices);
        buffer->render(GL_TRIANGLES);
        texture->unbind();
    };
    // The icon stands in for its window's own; the rest comes once that one's
    // buttons are covered, and is gone before they are back.
    const double icon = std::min(left.width(), IconWide * high / Board::StackBars::Highest * by);
    // A scissor left on would cut them again.
    const bool scissored = glIsEnabled(GL_SCISSOR_TEST);
    glDisable(GL_SCISSOR_TEST);
    draws(picture.words, left, QRectF(left.topLeft(), QSizeF(icon, left.height())), cover);
    draws(picture.words, left, left.adjusted(icon, 0, 0, 0), shown);
    draws(picture.end, right, right, shown);
    if (scissored) glEnable(GL_SCISSOR_TEST);
    if (!blended) glDisable(GL_BLEND);
}

void BoardStage::wireBars()
{
    BoardSpreadInput &spread = m_input->spread;
    spread.barAt = [this](QPointF at) {
        return !m_carry && m_effect->m_desktopStage && m_effect->m_desktopStage->boardBarAt(displayNameAt(at), at).has_value();
    };
    spread.barHold = [this](QPointF at) {
        auto *stage = m_effect->m_desktopStage;
        const QString name = displayNameAt(at);
        const auto bar = stage && !m_carry ? stage->boardBarAt(name, at) : std::nullopt;
        m_barMoves = false;
        return bar && stage->boardHoldBar(name, *bar);
    };
    spread.barPull = [this](QPointF gone) {
        auto *stage = m_effect->m_desktopStage;
        const QString name = heldBarAt();
        if (!stage || name.isEmpty()) return true;
        if (!m_barMoves) {
            if (std::hypot(gone.x(), gone.y()) < StackScrubSlop) return true;
            if (std::abs(gone.x()) > std::abs(gone.y()) || (gone.y() > 0.0 && stage->boardHeldFrom(name) == 0)) return false;
            m_barMoves = true;
        }
        return stage->boardMoveBar(name, gone.y(), 0);
    };
    spread.barTurn = [this](int notches, double travel) {
        m_barMoves = true;
        if (m_effect->m_desktopStage) (void)m_effect->m_desktopStage->boardMoveBar(heldBarAt(), travel, notches);
    };
    spread.barLet = [this](bool commit) {
        // On the next turn, never inside the input filter's own callback.
        QTimer::singleShot(0, this, [this, commit, name = heldBarAt()] {
            if (m_effect->m_desktopStage) m_effect->m_desktopStage->boardLetBar(name, commit);
        });
    };
    spread.barTake = [this](QPointF from, QPointF at) { return takeCard(from, at); };
    spread.barStep = [this](QPointF at, int by) {
        QTimer::singleShot(0, this, [this, at, by] {
            auto *stage = m_effect->m_desktopStage;
            if (const auto bar = stage ? stage->boardBarAt(displayNameAt(at), at) : std::nullopt) (void)stage->boardStepStack(bar->front, by);
        });
    };
}

QString BoardStage::heldBarAt() const
{
    for (const QString &name : m_onNow)
        if (m_effect->m_desktopStage && m_effect->m_desktopStage->boardHeldBar(name)) return name;
    return {};
}

bool BoardStage::takeCard(QPointF from, QPointF at)
{
    auto *stage = m_effect->m_desktopStage;
    if (m_carry || !stage) return false;
    const QString held = heldBarAt(), name = held.isEmpty() ? displayNameAt(from) : held;
    KWin::LogicalOutput *output = KWin::effects->findScreen(name);
    KWin::EffectWindow *card = stage->boardHeldBar(name);
    if (!card)
        if (const auto bar = stage->boardBarAt(name, from)) card = bar->card;
    auto found = m_drawn.find(card);
    const auto *spread = stage->boardSpread(name);
    if (!card || !card->window() || !output || !spread || found == m_drawn.end()) return false;
    const QRectF stood = drawnNow(*found), frame(card->frameGeometry());
    const double scale = std::min(0.6, spread->scale()) * 0.8;
    if (!stage->boardTakeCard(name, card, from)) return false;
    found = m_drawn.find(card);
    if (found == m_drawn.end()) {
        stage->boardReturnCard(name);
        stage->boardLetGo(name, false, at);
        stage->boardPlaceAll(name, false);
        return false;
    }
    found->behind = found->peeks = false;
    found->front.clear();
    found->bar.reset();
    stage->boardRaise(card);
    startCarry(card, at);
    // Smaller than it stood, and held by the same part of its title bar.
    const double along = std::clamp((from.x() - stood.left()) / std::max(1.0, stood.width()), 0.1, 0.9);
    const double down = std::max(8.0, ownBar(card) * scale / 2.0);
    m_carry->lifted = QRectF(at - QPointF(frame.width() * scale * along, down), frame.size() * scale);
    m_carry->fromSpread = m_carry->taken = true;
    m_input->ownPress = true;
    carryRises(QRectF(output->geometry()));
    qInfo() << "Kadunce" << Revision << "Board on" << name << "lifts" << logNameOf(card) << "by its title bar out of its Stack in Spread";
    carryMove(at);
    return true;
}

bool BoardStage::rungsTurn(double turned)
{
    if (!m_carry || !m_carry->up || !m_carry->aim.rung || !m_effect->m_desktopStage) return false;
    // Away from the person, those further in come up under the hand.
    m_carry->turned -= turned;
    const int notches = int(m_carry->turned);
    m_carry->turned -= notches;
    if (notches && m_effect->m_desktopStage->boardRungsOn(m_carry->output, notches)) carryAim();
    return true;
}

void BoardStage::rungsRest()
{
    if (!m_carry->up || !m_effect->m_desktopStage) return;
    const int more = m_carry->aim.rung ? m_effect->m_desktopStage->boardRungsMore(m_carry->output) : 0;
    if (more == m_carry->edgeDirection && (!more || m_carry->edge.isActive())) return;
    m_carry->edgeDirection = more;
    if (more) m_carry->edge.start(edgeRestMs());
    else m_carry->edge.stop();
}
}
