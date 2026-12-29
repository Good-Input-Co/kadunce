/* SPDX-License-Identifier: GPL-2.0-or-later */

// The tops of a Stack's cards in a Board's Spread, in the hand. Each card shows
// its own window's top, whether that is a title bar or the application's, and
// nothing is drawn over it but a mark while the hand is there. Held, one passes
// through the others as it is pulled or the wheel turns; drawn aside, its card
// comes out onto the place map. Where each is stays the desktop stage's
// (DesktopStageBoardBars.cpp).
#include "BoardCarry.h"
#include "BoardInput.h"
#include "BoardMark.h"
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
#include <window.h>

#include <KLocalizedString>

#include <QPainter>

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

// The height of the bar its window draws itself.
double ownBar(const KWin::EffectWindow *window)
{
    const KWin::Window *client = window->window();
    return client ? std::max(0.0, double(client->clientGeometry().y() - client->frameGeometry().y())) : 0.0;
}

// How long the pointer rests on a top before its card is named.
constexpr int TipAfterMs = 300;

// How long an application has to draw a size it was given.
constexpr qint64 DrawsWithinMs = 1500;

// How much larger than its place would show it a card of another shape may be.
constexpr double Fits = 1.1;

QString nameOf(const QString &app, const QString &title)
{
    constexpr int Longest = 48;
    if (title.isEmpty() || title == app) return app;
    const QString cut = title.size() > Longest ? title.left(Longest - 1).trimmed() + QChar(0x2026) : title;
    return i18nc("@info an application and its window's title", "%1: %2", app, cut);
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
    if (!drawn.bar || !drawn.bar->shows()) return 0.0;
    const double t = std::clamp(double(drawn.barSince.elapsed()) / std::max(1, drawn.barLeaves ? drawn.travel : travelDuration()), 0.0, 1.0);
    return drawn.barLeaves ? 1.0 - t : t * drawn.bar->out;
}

bool BoardStage::barCovered(const Drawn &drawn, const QRectF &box) const
{
    // In the hand with its Stack, they are as they were.
    if (carries(drawn.window) || carries(drawn.front)) return true;
    if (!drawn.behind || !drawn.bar) return false;
    for (const Drawn &next : m_drawn) {
        const bool ofIt = next.behind ? next.front == drawn.front : next.window == drawn.front;
        if (!ofIt || next.output != drawn.output || !next.window || !next.bar || next.bar->rung < 0 || carries(next.window)
            || (drawn.bar->edge ? next.bar->rung != std::min(next.bar->of, Board::StackBars::Shown) - 1 : next.bar->rung != drawn.bar->rung - 1)) continue;
        const QRectF frame(next.window->frameGeometry()), over = drawnNow(next);
        if (frame.isEmpty()) return false;
        // One that keeps a lower size of its own stands there as it is; one
        // that has yet to draw its place's leaves the rest open for now, as
        // does one that goes up, or keeps a shape too narrow for its place.
        const double scale = std::min(over.width() / frame.width(), Fits * (over.height() + next.bar->lift) / frame.height());
        const double down = std::min(over.height(), frame.height() * scale);
        const bool draws = next.resizing && next.resizing->elapsed() < DrawsWithinMs;
        return over.bottom() >= box.bottom() - 2.0 && (!draws || over.top() + down >= box.bottom() - 2.0)
            && frame.width() * scale >= over.width() * 0.97 && over.top() <= box.top() + drawn.bar->covered + 2.0
            && std::abs(over.center().x() - box.center().x()) < box.width() * 0.05;
    }
    return false;
}

std::optional<BoardStage::Barred> BoardStage::barred(const Drawn &drawn, const QRectF &box) const
{
    if (!drawn.bar || !drawn.bar->shows() || !drawn.window || box.isEmpty()) return std::nullopt;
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
    card.scale = std::min(box.width() / frame.width(), Fits * (box.height() + bar.lift * by) / frame.height());
    // Its window's own top is the card's, with nothing drawn in its stead.
    card.shown = shown;
    card.bar = QRectF(box.topLeft(), QSizeF(box.width(), std::min(box.height(), bar.rung < 0 ? 0.0 : bar.height * by)));
    const QSizeF size = frame * card.scale;
    card.picture = QRectF(QPointF(box.center().x() - size.width() / 2.0, box.y()), size);
    // It ends where its window does: one that has yet to draw its place's size
    // leaves nothing dark under it or beside it.
    card.box = QRectF(card.picture.x(), box.y(), card.picture.width(), std::min(box.height(), card.picture.height()));
    card.bar = QRectF(card.box.x(), card.bar.y(), card.box.width(), std::min(card.bar.height(), card.box.height()));
    card.seen = card.box;
    // Under the corners of the one in front it shows, and no further; whole
    // while that one is away or has not drawn itself so far down.
    if (bar.covered > 0.0 && barCovered(drawn, box)) card.seen.setHeight(std::min(card.box.height(), bar.covered * by + 2.0 * cardTuning().cornerRadius));
    return card;
}

bool BoardStage::paintBarred(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, KWin::EffectWindow *window,
                             int mask, const KWin::Region &deviceRegion, KWin::WindowPaintData &data, const Drawn &drawn, const Barred &card)
{
    const QRectF frame(window->frameGeometry());
    const double opacity = data.opacity();
    const KWin::Region clip = deviceRegion & KWin::Region(viewport.mapToDeviceCoordinatesAligned(KWin::RectF(card.seen)));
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
    }) && paintDialogs(renderTarget, viewport, window, card.picture.topLeft(), card.scale, opacity, clip);
    // Drawn with its card, so whatever stands over that stands over it. A fine
    // line tells one from the next, in the highlight round the one held.
    QList<QRectF> parts;
    for (const auto &dirty : deviceRegion.rects())
        if (const QRectF part = QRectF(viewport.mapFromDeviceCoordinates(KWin::RectF(dirty))).intersected(card.seen); !part.isEmpty()) parts.append(part);
    const SurfaceTone &tone = SurfaceTone::current();
    const float corner = float(cardTuning().cornerRadius * std::min(1.0, card.scale));
    m_effect->fillDestinationParts(renderTarget, viewport, parts, card.box, 0.f, float(0.16 * card.shown * opacity), inkOf(tone.text), corner);
    if (drawn.bar->held)
        for (const double in : {0.0, 1.0})
            m_effect->fillDestinationParts(renderTarget, viewport, parts, card.box.adjusted(in, in, -in, -in), 0.f, float(card.shown * opacity),
                                           inkOf(tone.accent), std::max(0.f, corner - float(in)));
    if (const auto spot = barSpot(drawn, card)) drawSpot(renderTarget, viewport, deviceRegion, *drawn.bar, card, *spot, opacity);
    return done;
}

void BoardStage::drawCarriedEdge(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, const KWin::Region &deviceRegion, const QRectF &box)
{
    if (!KWin::effects->isOpenGLCompositing() || !m_effect->m_destinationShader) return;
    QList<QRectF> parts;
    for (const auto &dirty : deviceRegion.rects())
        if (const QRectF part = QRectF(viewport.mapFromDeviceCoordinates(KWin::RectF(dirty))).intersected(box); !part.isEmpty()) parts.append(part);
    const double lifted = m_carry ? m_carry->lifted.width() : 0.0;
    const float corner = float(cardTuning().cornerRadius * (lifted > 0.0 ? std::min(1.0, box.width() / lifted) : 1.0));
    m_effect->fillDestinationParts(renderTarget, viewport, parts, box, 0.f, 0.3f, inkOf(SurfaceTone::current().text), corner);
}

std::optional<BoardStage::BarSpot> BoardStage::barSpot(const Drawn &drawn, const Barred &card) const
{
    const BoardBar &bar = *drawn.bar;
    if (bar.rung < 0 || drawn.barLeaves || !drawn.spread || carries(drawn.window) || bar.out < 1.0) return std::nullopt;
    if (!m_carry && !m_effect->m_carriedWindow) {
        if (bar.held) return BarSpot{true, 1.0};
        if (!heldBarAt().isEmpty()) return std::nullopt;
        const auto waits = m_input->spread.barWaits();
        const auto *stage = m_effect->m_desktopStage;
        const auto under = waits && stage ? stage->boardBarAt(drawn.output, waits->at) : std::nullopt;
        if (under && under->card == drawn.window) return BarSpot{true, markFilled(waits->waited, waits->of)};
        if (waits || m_pointed != drawn.window) return std::nullopt;
        return BarSpot{true, 0.0, float(std::clamp(double(m_pointedSince.elapsed()) / MarkComesUpMs, 0.0, 1.0))};
    }
    // Another card carried over them: each offers its place, and the one the
    // hand is on fills until they part there.
    const bool own = m_carry && m_carry->output == drawn.output;
    const bool visiting = !own && m_visitor && m_visitor->window && !m_visitor->since.isValid() && m_visitor->output == drawn.output;
    if ((!own && !visiting) || !m_effect->m_desktopStage) return std::nullopt;
    const auto &aim = own ? m_carry->aim : m_visitor->aim;
    const KWin::EffectWindow *front = drawn.behind ? drawn.front.data() : drawn.window.data();
    if (!aim.rung || m_effect->m_desktopStage->boardWindow(drawn.output, aim.target) != front) return std::nullopt;
    const NamedLight *light = own ? &m_carry->light : m_visitorLight.get();
    const QPointF hand = own ? m_carry->now : KWin::effects->cursorPos();
    const bool on = (hand.y() >= card.bar.top() || bar.rung == std::min(bar.of, Board::StackBars::Shown) - 1)
        && (hand.y() < card.bar.bottom() || bar.rung == 0);
    if (!on || m_effect->m_desktopStage->boardParted(drawn.output)) return BarSpot{};
    return BarSpot{true, light ? markFilled(light->waited(), placeRestMs()) : 1.0};
}

void BoardStage::drawSpot(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, const KWin::Region &deviceRegion,
                          const BoardBar &bar, const Barred &card, const BarSpot &spot, double opacity)
{
    // Low in the top's own height, under the name in it, wherever that is.
    constexpr double Down = 19.0, Thick = 8.0, Share = 0.2;
    const double by = card.bar.height() / Board::StackBars::Highest, width = card.bar.width() * Share;
    const QRectF mark(card.bar.center().x() - width / 2.0, card.bar.top() + Down * by, width, Thick * by);
    if (mark.height() < 1.0) return;
    QList<QRectF> parts;
    for (const auto &dirty : deviceRegion.rects())
        if (const QRectF part = QRectF(viewport.mapFromDeviceCoordinates(KWin::RectF(dirty))).intersected(mark); !part.isEmpty()) parts.append(part);
    if (parts.isEmpty()) return;
    const SurfaceTone &tone = SurfaceTone::current();
    const QVector3D ink = inkOf(tone.accent);
    const float up = spot.up * float(opacity * card.shown), round = float(mark.height() / 2.0);
    const auto fill = [&](const QRectF &box, float surface, float ring, QVector3D colour) {
        QList<QRectF> within;
        for (const QRectF &part : std::as_const(parts))
            if (const QRectF cut = part.intersected(box); !cut.isEmpty()) within.append(cut);
        if (!within.isEmpty()) m_effect->fillDestinationParts(renderTarget, viewport, within, box, surface * up, ring * up, colour, round);
    };
    // The one the hand is on stands on the ground, to be seen over any window.
    if (spot.named || bar.held) fill(mark, 0.85F, 0.F, inkOf(tone.ground));
    fill(mark, spot.named ? MarkNamed : MarkOffered, spot.named ? MarkNamedRing : MarkOfferedRing, ink);
    if (spot.filled <= 0.0) return;
    QRectF done(QPointF(), QSizeF(std::max(mark.height(), mark.width() * spot.filled), mark.height()));
    done.moveCenter(mark.center());
    fill(done, 0.9F, 0.F, ink);
}

void BoardStage::notePointed()
{
    auto *stage = m_effect->m_desktopStage;
    std::optional<DesktopStageController::BoardBarAt> bar;
    if (m_pointing && stage && !m_carry && !m_effect->m_carriedWindow && spreadTakes(*m_pointing)) bar = stage->boardBarAt(displayNameAt(*m_pointing), *m_pointing);
    KWin::EffectWindow *card = bar ? bar->card : nullptr;
    if (card == m_pointed) return;
    // From one top to the next the tooltip goes along at once.
    if (!m_pointed) m_tipSince.start();
    m_pointed = card;
    m_pointedSince.start();
    if (card && !m_frames.isActive()) m_frames.start();
    repaint(Repaint::Tick);
}

bool BoardStage::barsStir() const
{
    // To its end too: a card behind is cut again then.
    const bool draws = std::any_of(m_drawn.cbegin(), m_drawn.cend(), [](const Drawn &drawn) {
        return drawn.spread && drawn.bar && drawn.resizing && drawn.resizing->elapsed() <= DrawsWithinMs + 50;
    });
    return draws || m_input->spread.barWaits() || (m_pointed && (m_pointedSince.elapsed() <= MarkComesUpMs + 50 || m_tipSince.elapsed() <= TipAfterMs + MarkComesUpMs + 50));
}

void BoardStage::drawTip(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, const KWin::LogicalOutput *screen)
{
    const auto found = m_drawn.constFind(m_pointed.data());
    if (!m_pointed || found == m_drawn.cend() || found->output != screen->name() || !found->bar || m_carry || !KWin::effects->isOpenGLCompositing()
        || !heldBarAt().isEmpty() || m_input->spread.barWaits()) return;
    const double up = std::clamp(double(m_tipSince.elapsed() - TipAfterMs) / MarkComesUpMs, 0.0, 1.0);
    if (up <= 0.0) return;
    // The suite's one tooltip: Chrome with a Quiet line, 24 px for a line and
    // 16 for the next, 8 at the sides.
    constexpr double Line = 24.0, Further = 16.0, Side = 8.0, Widest = 260.0;
    const double scale = viewport.scale(), ratio = std::max(1.0, scale);
    const SurfaceTone &tone = SurfaceTone::current();
    const QString app = m_effect->applicationDisplayName(m_pointed), title = m_pointed->caption() == app ? QString() : m_pointed->caption();
    const QString of = QStringLiteral("%1|%2|%3|").arg(ratio).arg(tone.dark()).arg(tone.text.name()) + app + QLatin1Char('|') + title;
    if (m_tip.of != of) {
        QFont name, detail;
        name.setPixelSize(12);
        detail.setPixelSize(12);
        name.setWeight(QFont::DemiBold);
        const QFontMetricsF names(name), details(detail);
        const double most = Widest - 2.0 * Side;
        const QString first = names.elidedText(app, Qt::ElideRight, most), second = details.elidedText(title, Qt::ElideRight, most);
        const double wide = std::ceil(std::max(names.horizontalAdvance(first), details.horizontalAdvance(second))) + 2.0 * Side;
        const QSizeF size(wide, title.isEmpty() ? Line : Line + Further);
        QImage image((size * ratio).toSize(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        image.setDevicePixelRatio(ratio);
        QPainter painter(&image);
        painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        painter.setPen(QPen(tone.dark() ? QColor(0x33, 0x33, 0x33) : QColor(0xCC, 0xCC, 0xD2), 1.0));
        painter.setBrush(tone.dark() ? QColor(0x1C, 0x1C, 0x1C) : QColor(0xEE, 0xEE, 0xF4));
        painter.drawRoundedRect(QRectF(QPointF(), size).adjusted(0.5, 0.5, -0.5, -0.5), 8.0, 8.0);
        painter.setPen(tone.labelText());
        painter.setFont(name);
        painter.drawText(QRectF(0.0, 0.0, wide, Line), Qt::AlignCenter, first);
        painter.setPen(tone.labelText(tone.dark() ? 168 : 191));
        painter.setFont(detail);
        if (!title.isEmpty()) painter.drawText(QRectF(0.0, Further, wide, Line), Qt::AlignCenter, second);
        painter.end();
        m_tip = {of, std::shared_ptr<KWin::GLTexture>(KWin::GLTexture::upload(image).release()), size};
        if (m_tip.texture) m_tip.texture->setFilter(GL_LINEAR);
    }
    if (!m_tip.texture) return;
    // Over the whole Stack, so it covers no top; with no room there, under them.
    constexpr double Away = 8.0;
    const QRectF area(screen->geometry()), top = drawnNow(*found);
    const auto leads = [](const Drawn &drawn) { return drawn.behind ? drawn.front.data() : drawn.window.data(); };
    double first = top.top(), under = top.top();
    for (const Drawn &drawn : m_drawn) {
        if (!drawn.window || !drawn.bar || !drawn.bar->shows() || leads(drawn) != leads(*found)) continue;
        const double at = drawnNow(drawn).top();
        first = std::min(first, at);
        under = std::max(under, at + found->bar->height);
    }
    double y = first - Away - m_tip.size.height();
    if (y < area.top() + Away) y = under + Away;
    const double x = std::clamp(top.center().x() - m_tip.size.width() / 2.0, area.left() + Away, std::max(area.left() + Away, area.right() - Away - m_tip.size.width()));
    KWin::ShaderBinder binder(KWin::ShaderTrait::MapTexture | KWin::ShaderTrait::Modulate);
    auto *shader = KWin::ShaderManager::instance()->getBoundShader();
    auto matrix = viewport.projectionMatrix();
    matrix.scale(scale, scale);
    matrix.translate(std::round(x * scale) / scale, std::round(y * scale) / scale);
    shader->setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, matrix);
    shader->setUniform(KWin::GLShader::Vec4Uniform::ModulationConstant, QVector4D(1.0f, 1.0f, 1.0f, 1.0f) * float(up));
    shader->setColorspaceUniforms(KWin::ColorDescription::sRGB, renderTarget.colorDescription(), KWin::RenderingIntent::Perceptual);
    const bool blended = glIsEnabled(GL_BLEND);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    m_tip.texture->bind();
    m_tip.texture->render(m_tip.size);
    m_tip.texture->unbind();
    if (!blended) glDisable(GL_BLEND);
}

std::optional<BoardStage::HeldName> BoardStage::heldName() const
{
    const auto *stage = m_effect->m_desktopStage;
    if (!stage) return std::nullopt;
    const auto called = [this](KWin::EffectWindow *card) { return nameOf(m_effect->applicationDisplayName(card), card->caption()); };
    const auto placed = [](const QString &name, int place, int of) {
        return i18nc("@info:status a card held among its Stack's: its name, its place, of how many", "%1, %2 of %3", name, place, of);
    };
    if (const QString name = heldBarAt(); !name.isEmpty()) {
        KWin::EffectWindow *card = stage->boardHeldBar(name);
        const auto drawn = m_drawn.constFind(card);
        if (!card || card->isDeleted() || drawn == m_drawn.cend() || !drawn->bar) return std::nullopt;
        return HeldName{placed(called(card), drawn->bar->place, drawn->bar->of), KWin::effects->findScreen(name)};
    }
    // Out of its Stack, or over another's tops, a card in the hand is named too.
    if (!m_carry || !m_carry->fromSpread || !m_carry->window || m_carry->window->isDeleted() || (!m_carry->taken && !m_carry->aim.rung)) return std::nullopt;
    const KWin::LogicalOutput *output = KWin::effects->findScreen(m_carry->output);
    const QString name = called(m_carry->window);
    KWin::EffectWindow *onto = m_carry->aim.rung ? stage->boardWindow(m_carry->output, m_carry->aim.target) : nullptr;
    if (!onto) return HeldName{name, output};
    const int with = int(stage->boardBehind(m_carry->window).size()), of = int(stage->boardBehind(onto).size()) + 2 + with;
    return HeldName{placed(name, *m_carry->aim.rung + 1, of), output};
}

void BoardStage::noteHeld()
{
    const auto held = heldName();
    const QString now = held ? held->text : QString();
    if (now == m_heldTold) return;
    m_heldTold = now;
    QTimer::singleShot(0, m_effect, [effect = m_effect] { Q_EMIT effect->workspaceContextChanged(); });
}

void BoardStage::wireBars()
{
    BoardSpreadInput &spread = m_input->spread;
    spread.barAt = [this](QPointF at) {
        const bool on = !m_carry && m_effect->m_desktopStage && m_effect->m_desktopStage->boardBarAt(displayNameAt(at), at).has_value();
        // Its mark fills while it is held there.
        if (on && !m_frames.isActive()) m_frames.start();
        return on;
    };
    spread.point = [this](std::optional<QPointF> at) {
        if (m_spreadTold.isEmpty() && !m_pointing) return;
        m_pointing = m_spreadTold.isEmpty() ? std::nullopt : at;
        notePointed();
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
        stage->boardLetGo(name, DesktopStageController::LetGo::Returns, at);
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
    carryRises();
    qInfo() << "Kadunce" << Revision << "Board on" << name << "lifts" << logNameOf(card) << "by its top out of its Stack in Spread";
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
    if (!m_carry->up || !m_effect->m_desktopStage || carryTurns()) return;
    const int more = m_carry->aim.rung ? m_effect->m_desktopStage->boardRungsMore(m_carry->output) : 0;
    if (more == m_carry->edgeDirection && (!more || m_carry->edge.isActive())) return;
    m_carry->edgeDirection = more;
    if (more) m_carry->edge.start(edgeRestMs());
    else m_carry->edge.stop();
}
}
