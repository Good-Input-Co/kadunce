/* SPDX-License-Identifier: GPL-2.0-or-later */

// Spread on a Board display: opened and closed by what opens Spread anywhere,
// answered by the hand and the plain keys, and drawn with the names of cards
// too small to read. Where each window goes is the desktop stage's
// (DesktopStageBoardSpread.cpp).
#include "BoardCarry.h"
#include "BoardInput.h"
#include "BoardStage.h"
#include "CardTuning.h"
#include "EffectInternal.h"
#include "SpreadReading.h"

#include <core/output.h>
#include <effect/effecthandler.h>
#include <input.h>
#include <opengl/glshader.h>
#include <opengl/glshadermanager.h>
#include <opengl/gltexture.h>
#include <window.h>

#include <QPainter>

namespace Kadunce
{
namespace
{
// A card's name under its app's icon, in logical pixels.
constexpr QSizeF NameSize(200.0, 78.0);
constexpr double NameIcon = 44.0;
}

KWin::LogicalOutput *BoardStage::displayHere() const
{
    KWin::LogicalOutput *output = m_effect->tabletOutput();
    return isOn(output) ? output : nullptr;
}

std::optional<bool> BoardStage::spreadHere() const
{
    const KWin::LogicalOutput *output = displayHere();
    if (!output) return std::nullopt;
    return spreadOpenOn(output);
}

bool BoardStage::spreadOpenOn(const KWin::LogicalOutput *output) const
{
    return output && m_effect->m_desktopStage && m_effect->m_desktopStage->boardSpread(output->name());
}

bool BoardStage::spreadOpenAnywhere() const
{
    return std::any_of(m_onNow.cbegin(), m_onNow.cend(),
        [this](const QString &name) { return m_effect->m_desktopStage && m_effect->m_desktopStage->boardSpread(name); });
}

QString BoardStage::spreadKeysStage(const QString &otherwise) const
{
    QString open = otherwise;
    for (KWin::LogicalOutput *output : KWin::effects->screens()) {
        if (!spreadOpenOn(output)) continue;
        const QString key = m_effect->stageKeyFor(output);
        if (open.isEmpty() || key == m_effect->m_inUseKey) open = key;
    }
    return open;
}

bool BoardStage::isPopup(const KWin::EffectWindow *window)
{
    return window && (window->isAppletPopup() || window->isNotification() || window->isCriticalNotification());
}

bool BoardStage::handedBack(KWin::EffectWindow *window)
{
    // KWin turns to a desktop by itself only as the window in use goes.
    m_desktopTaken = window && window->isDesktop() && m_lastUsed && !m_lastUsed->isDeleted() && !m_lastUsed->isMinimized() ? window : nullptr;
    // Only the window next after the popup can be KWin's own choice.
    const bool popupHadKeys = std::exchange(m_popupHadKeys, isPopup(window));
    if (m_popupHadKeys) m_popup = window;
    // Coming back to a workspace, KWin gives its window the keys before the
    // rest here has turned to that workspace.
    if (!m_effect->isApplicationWindow(window, true) || !window->isOnCurrentDesktop()) return false;
    // A window called from a popup, as from a list of the dock's, comes while
    // that is still there. Once it has gone, KWin gives the keys to a window
    // of its own choosing, and nobody called that one.
    const bool popupGone = popupHadKeys
        && (!m_popup || m_popup->isDeleted() || !m_popup->window() || !m_popup->window()->isShown());
    const QPointer<KWin::EffectWindow> before = m_lastUsed;
    if (window == before) return true;
    if (popupGone && before && !before->isDeleted() && !before->isMinimized() && before->isOnCurrentDesktop()
        && spreadOpenOn(window->screen())) {
        // The window in use stays the one it was as the popup opened, unless
        // a person has called another by then or left Spread.
        QTimer::singleShot(0, this, [this, before, chosen = QPointer<KWin::EffectWindow>(window)] {
            if (before && !before->isDeleted() && !before->isMinimized() && chosen
                && KWin::effects->activeWindow() == chosen && spreadOpenOn(chosen->screen()))
                KWin::effects->activateWindow(before);
        });
        return true;
    }
    m_usedBefore = m_lastUsed;
    m_lastUsed = window;
    return popupGone;
}

bool BoardStage::spreadTakesKeys() const
{
    return spreadHere().value_or(false) && !m_carry && !m_effect->m_table.isOpen() && !KWin::effects->hasKeyboardGrab()
        && !Effect::isSearchSurface(KWin::effects->activeWindow()) && !isPopup(KWin::effects->activeWindow());
}

KWin::EffectWindow *BoardStage::spreadSelected() const
{
    const KWin::LogicalOutput *output = displayHere();
    return output && m_effect->m_desktopStage ? m_effect->m_desktopStage->boardSpreadSelected(output->name()) : nullptr;
}

std::optional<QRectF> BoardStage::spreadPlace(const KWin::EffectWindow *window) const
{
    const auto drawn = m_drawn.constFind(window);
    if (drawn == m_drawn.cend() || !drawn->spread || drawn->behind) return std::nullopt;
    return drawn->to;
}

KWin::LogicalOutput *BoardStage::spokenDisplay() const
{
    KWin::LogicalOutput *open = nullptr;
    for (KWin::LogicalOutput *output : KWin::effects->screens())
        if (spreadOpenOn(output) && (!open || m_effect->stageKeyFor(output) == m_effect->m_inUseKey)) open = output;
    return open;
}

QString BoardStage::spokenLine(const KWin::LogicalOutput *output) const
{
    // Search over it speaks for itself.
    if (!spreadOpenOn(output) || Effect::isSearchSurface(KWin::effects->activeWindow())) return QString();
    const auto *stage = m_effect->m_desktopStage;
    const QList<KWin::EffectWindow *> row = stage->boardSpreadRow(output->name());
    QList<SpreadReadingEntry> entries;
    entries.reserve(row.size());
    for (KWin::EffectWindow *window : row) {
        SpreadReadingEntry entry;
        entry.application = m_effect->applicationDisplayName(window);
        entry.title = window->caption();
        entry.sleeping = window->isMinimized();
        for (KWin::EffectWindow *behind : stage->boardBehind(window)) entry.behind.append(m_effect->applicationDisplayName(behind));
        entry.stacked = 1 + int(entry.behind.size());
        entries.append(entry);
    }
    return spreadLine(entries, int(row.indexOf(stage->boardSpreadSelected(output->name()))));
}

bool BoardStage::spreadEmptyHere() const
{
    const KWin::LogicalOutput *output = displayHere();
    return spreadOpenOn(output) && m_effect->m_desktopStage->boardEmpty(output->name());
}

void BoardStage::noteSpread()
{
    QSet<QString> now;
    for (const QString &name : std::as_const(m_onNow))
        if (m_effect->m_desktopStage && m_effect->m_desktopStage->boardSpread(name)) now.insert(name);
    if (now.isEmpty()) m_pointing.reset();
    notePointed();
    noteHeld();
    m_drawn.removeIf([&](const auto &entry) { return entry->asleep && !now.contains(entry->output); });
    if (now == m_spreadTold) return;
    for (const QString &name : std::as_const(m_spreadTold))
        if (!now.contains(name)) keepNotes(name);
    m_spreadTold = now;
    // The panels show and leave with Spread; told once the change is made.
    QTimer::singleShot(0, m_effect, [effect = m_effect, opened = !now.isEmpty()] {
        Q_EMIT effect->workspaceContextChanged();
        if (!opened) effect->m_stuckNotes.cancel();
        else if (effect->m_stuckNotesWatcher) effect->m_stuckNotesWatcher->refresh();
        effect->syncNotesPause();
    });
}

bool BoardStage::toggleSpread()
{
    const auto open = spreadHere();
    if (!open) return false;
    const QString name = displayHere()->name();
    auto *stage = m_effect->m_desktopStage;
    if (!*open) {
        if (m_carry) carryEnd(false);
        return stage->boardOpenSpread(name) || true;
    }
    // Closed as it was opened, it goes back; walked by the keys, to the card
    // they stand on.
    (void)stage->boardCloseSpread(name, stage->boardSpread(name)->byKeys ? stage->boardSpreadSelected(name) : nullptr);
    return true;
}

void BoardStage::called(KWin::EffectWindow *window)
{
    const KWin::LogicalOutput *output = window ? window->screen() : nullptr;
    if (!spreadOpenOn(output) || !m_drawn.contains(window)) return;
    qInfo() << "Kadunce" << Revision << "Board on" << output->name() << "leaves Spread for" << applicationIdentity(window) << "asked for";
    (void)m_effect->m_desktopStage->boardCloseSpread(output->name(), window);
}

bool BoardStage::followSpread(double progress)
{
    const auto open = spreadHere();
    if (!open || m_effect->m_table.isOpen()) return open.has_value();
    if (!*open) m_followsSpread = true;
    if (m_followsSpread) (void)m_effect->m_desktopStage->boardOpenSpread(displayHere()->name(), std::min(progress, 0.99));
    return true;
}

bool BoardStage::finishSpread(bool open)
{
    if (!spreadHere()) return false;
    if (std::exchange(m_followsSpread, false)) {
        const QString name = displayHere()->name();
        if (open) (void)m_effect->m_desktopStage->boardOpenSpread(name);
        else (void)m_effect->m_desktopStage->boardCloseSpread(name);
    }
    return true;
}

bool BoardStage::answerSpreadKey(int key, Qt::KeyboardModifiers modifiers, bool repeat)
{
    if (!spreadTakesKeys()) return false;
    const Qt::KeyboardModifiers held = modifiers & (Qt::MetaModifier | Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier);
    const bool shifted = held == Qt::ShiftModifier && (key == Qt::Key_Plus || key == Qt::Key_Underscore);
    // Meta with an arrow goes from card to card on the desktop, and so here.
    const bool arrow = key == Qt::Key_Left || key == Qt::Key_Right || key == Qt::Key_Up || key == Qt::Key_Down;
    if (held != Qt::NoModifier && !shifted && !(held == Qt::MetaModifier && arrow)) return false;
    std::optional<Board::Side> side;
    double factor = 0.0;
    switch (key) {
    case Qt::Key_Left: side = Board::Side::Left; break;
    case Qt::Key_Right: side = Board::Side::Right; break;
    case Qt::Key_Up: side = Board::Side::Above; break;
    case Qt::Key_Down: side = Board::Side::Below; break;
    case Qt::Key_Minus: case Qt::Key_Underscore: factor = 0.8; break;
    case Qt::Key_Equal: case Qt::Key_Plus: factor = 1.25; break;
    case Qt::Key_Escape: case Qt::Key_Return: case Qt::Key_Enter: case Qt::Key_Delete: break;
    default: return false;
    }
    // Held down, Delete closes one card, not each that is next.
    if (repeat && key == Qt::Key_Delete) return true;
    // The key's own handling ends first, as for every key of Kadunce's.
    QTimer::singleShot(0, this, [this, key, side, factor, name = displayHere()->name()] {
        auto *stage = m_effect->m_desktopStage;
        if (!stage || !stage->boardSpread(name)) return;
        KWin::LogicalOutput *output = KWin::effects->findScreen(name);
        if (side) {
            (void)stage->boardStepSpread(name, *side);
            Q_EMIT m_effect->workspaceContextChanged();
        } else if (factor > 0.0 && output) {
            (void)stage->boardZoomSpread(name, factor, QRectF(output->geometry()).center(), true);
        } else if (key == Qt::Key_Escape) {
            (void)stage->boardCloseSpread(name);
        } else if (key == Qt::Key_Delete) {
            if (KWin::EffectWindow *chosen = stage->boardSpreadCloses(name)) everywhere() ? throwCard(chosen, 0.0) : chosen->closeWindow();
        } else {
            (void)stage->boardCloseSpread(name, stage->boardSpreadSelected(name));
        }
    });
    return true;
}

bool BoardStage::spreadTakes(QPointF at) const
{
    if (m_onNow.isEmpty() || m_effect->m_table.isOpen()) return false;
    KWin::LogicalOutput *output = KWin::effects->screenAt(at.toPoint());
    if (!spreadOpenOn(output) || m_effect->isPanelPoint(at)) return false;
    // What floats over Spread, such as Search or a notification, keeps its own.
    const KWin::Window *top = KWin::input()->findToplevel(at);
    const KWin::EffectWindow *window = top ? top->effectWindow() : nullptr;
    return !window || window->isDesktop() || m_drawn.contains(window) || m_effect->floatsAsideForSpread(window);
}

void BoardStage::wheelTurns(QPointF at, int direction)
{
    coastStops();
    if (m_effect->m_desktopStage) (void)m_effect->m_desktopStage->boardPage(at, direction);
}

void BoardStage::wireSpreadInput()
{
    BoardSpreadInput &spread = m_input->spread;
    const auto displayAt = [](QPointF at) {
        KWin::LogicalOutput *output = KWin::effects->screenAt(at.toPoint());
        return output ? output->name() : QString();
    };
    spread.takes = [this](QPointF at) { return spreadTakes(at); };
    spread.pullsTable = [this](QPointF at) { return m_effect->m_inputRouter && m_effect->m_inputRouter->startsAtTopEdge(at); };
    spread.pointer = [] { return KWin::effects->cursorPos(); };
    spread.slide = [this, displayAt](QPointF at, double distance) {
        if (m_effect->m_desktopStage) (void)m_effect->m_desktopStage->boardSlideSpread(displayAt(at), distance);
    };
    spread.turn = [this](QPointF at, int direction) { wheelTurns(at, direction); };
    m_input->books = spread.books = [this](QPointF at) { return m_effect->m_desktopStage ? m_effect->m_desktopStage->boardBooksAt(at) : 0; };
    spread.zoom = [this, displayAt](QPointF at, double factor) {
        if (m_effect->m_desktopStage) (void)m_effect->m_desktopStage->boardZoomSpread(displayAt(at), factor, at);
    };
    spread.rise = [this](QPointF at) { return riseBegins(at); };
    spread.risen = [this](double travel) { riseMoves(travel); };
    spread.letRise = [this](double speed) { riseEnds(speed); };
    spread.liftRisen = [this](QPointF from, QPointF at) {
        const auto risen = std::exchange(m_rises, {});
        if (!liftInSpread(from)) {
            m_rises = risen;
            return false;
        }
        for (const Rise &rise : risen)
            if (rise.window != m_carry->window) m_rises.append(rise);
        carryMove(at);
        return true;
    };
    spread.dropRisen = [this] {
        for (Rise &rise : m_rises)
            if (rise.phase == Rise::Phase::Held) rise.phase = Rise::Phase::Returning;
        m_frames.start();
    };
    spread.coast = [this](QPointF at, double speed) { coastFrom(at, speed); };
    spread.halt = [this] { return coastStops(); };
    spread.lift = [this](QPointF at) { return liftInSpread(at); };
    spread.stackAt = [this, displayAt](QPointF at) {
        const auto *stage = m_effect->m_desktopStage;
        KWin::EffectWindow *front = stage ? stage->boardSpreadWindowAt(displayAt(at), at) : nullptr;
        const KWin::LogicalOutput *output = KWin::effects->screenAt(at.toPoint());
        const auto drawn = m_drawn.constFind(front);
        if (!everywhere() || !front || !output || drawn == m_drawn.cend() || stage->boardBehind(front).isEmpty()) return false;
        // The one in the middle: a stroke on any other slides the Board.
        const QRectF card = drawnNow(*drawn);
        const double middle = QRectF(output->geometry()).center().x();
        return card.left() <= middle && card.right() >= middle;
    };
    spread.stackUnder = [this, displayAt](QPointF at) {
        const auto *stage = m_effect->m_desktopStage;
        KWin::EffectWindow *front = stage && !m_carry ? stage->boardSpreadWindowAt(displayAt(at), at) : nullptr;
        return front && !stage->boardBehind(front).isEmpty();
    };
    spread.flip = [this, displayAt](QPointF at, int steps) {
        QTimer::singleShot(0, this, [this, at, steps, name = displayAt(at)] {
            auto *stage = m_effect->m_desktopStage;
            for (int each = 0; stage && stage->boardSpread(name) && each < std::abs(steps); ++each)
                if (KWin::EffectWindow *front = stage->boardSpreadWindowAt(name, at)) (void)stage->boardStepStack(front, steps > 0 ? 1 : -1);
        });
    };
    wireNotes();
    wireBars();
    // On the next turn, never inside the input filter's own callback.
    spread.tap = [this, displayAt](QPointF at) {
        QTimer::singleShot(0, this, [this, at, name = displayAt(at)] {
            auto *stage = m_effect->m_desktopStage;
            if (!stage || !stage->boardSpread(name)) return;
            // The top of a card behind a Stack's front brings it
            // forward, and Spread stays; any other opens.
            KWin::EffectWindow *window = stage->boardSpreadWindowAt(name, at, true);
            if (stage->boardFrontOf(window)) (void)stage->boardCallForward(window);
            else (void)stage->boardCloseSpread(name, window);
        });
    };
}

bool BoardStage::liftInSpread(QPointF at)
{
    const KWin::LogicalOutput *output = KWin::effects->screenAt(at.toPoint());
    if (m_carry || !output || !m_effect->m_desktopStage) return false;
    KWin::EffectWindow *window = m_effect->m_desktopStage->boardSpreadWindowAt(output->name(), at);
    const auto found = m_drawn.constFind(window);
    // One minimized has no place on the Board to be carried from.
    if (!window || !window->window() || found == m_drawn.cend() || found->asleep) return false;
    m_effect->m_desktopStage->boardRaise(window);
    startCarry(window, at);
    m_carry->fromSpread = true;
    m_input->ownPress = true;
    qInfo() << "Kadunce" << Revision << "Board on" << found->output << "lifts" << applicationIdentity(window)
            << "in Spread onto its place map";
    return true;
}

double BoardStage::peekShown(const Drawn &drawn) const
{
    if (!drawn.peeks || !drawn.front) return 0.0;
    double given = 0.0;
    for (const Room &room : m_rooms)
        if (room.card == drawn.front) given = std::max(given, room.given());
    return 1.0 - std::min(1.0, given);
}

QRectF BoardStage::peekBox(const Drawn &drawn) const
{
    const QRectF box = drawnNow(drawn);
    const auto front = carries(drawn.front) ? m_drawn.constFind(drawn.front.data()) : m_drawn.cend();
    if (front == m_drawn.cend()) return box;
    // It goes with its front, which may have shrunk in the hand.
    const QRectF was = drawnNow(*front), now = carriedBox();
    const double scale = was.width() > 0.0 ? now.width() / was.width() : 1.0;
    return QRectF(now.topLeft() + (box.topLeft() - was.topLeft()) * scale, box.size() * scale);
}

void BoardStage::drawSpread(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
                            const KWin::Region &deviceRegion, KWin::LogicalOutput *screen)
{
    if (!spreadOpenOn(screen)) {
        if (screen) drawNotes(renderTarget, viewport, deviceRegion, screen);
        return;
    }
    const Board::Spread &spread = *m_effect->m_desktopStage->boardSpread(screen->name());
    const auto partsOf = [&](const QRectF &box) {
        QList<QRectF> parts;
        for (const auto &dirty : deviceRegion.rects()) {
            const QRectF part = QRectF(viewport.mapFromDeviceCoordinates(KWin::RectF(dirty))).intersected(box);
            if (!part.isEmpty()) parts.append(part);
        }
        return parts;
    };
    // A card drawn smaller than its window has corners smaller by as much.
    const auto cornerOf = [this](const KWin::EffectWindow *window, const QRectF &box) {
        const double width = window->frameGeometry().width();
        return float(cardTuning().cornerRadius * (width > 0.0 ? std::min(1.0, box.width() / width) : 1.0));
    };
    const bool named = spread.showsNames();
    for (const Drawn &drawn : std::as_const(m_drawn)) {
        // An app that keeps its own size is marked, as its menu says.
        if (named || !drawn.window || !drawn.spread || !facesUp(drawn) || drawn.output != screen->name() || carries(drawn.window)
            || !m_effect->sizesItselfForCardStage(drawn.window)) continue;
        const QRectF box = drawnNow(drawn);
        if (box.intersects(QRectF(screen->geometry()))) m_effect->m_cardLabelRenderer.renderMark(renderTarget, viewport, box);
    }
    if (named) {
        for (const Drawn &drawn : std::as_const(m_drawn)) {
            if (!drawn.window || !drawn.spread || !facesUp(drawn) || drawn.output != screen->name() || carries(drawn.window)) continue;
            const QRectF box = drawnNow(drawn);
            if (!box.intersects(QRectF(screen->geometry()))) continue;
            m_effect->fillDestinationParts(renderTarget, viewport, partsOf(box), box, 0.62f, 0.f, QVector3D(0.055f, 0.055f, 0.07f),
                                           cornerOf(drawn.window, box));
            drawName(renderTarget, viewport, drawn.window, box);
        }
    }
    drawNotes(renderTarget, viewport, deviceRegion, screen);
    const auto tip = qScopeGuard([&] { drawTip(renderTarget, viewport, screen); });
    // The card the keys stand on, once they have been used.
    if (!spread.byKeys || m_carry) return;
    const auto found = m_drawn.constFind(m_effect->m_desktopStage->boardSpreadSelected(screen->name()));
    if (found == m_drawn.cend()) return;
    const QRectF card = drawnNow(*found), box = card.adjusted(-3, -3, 3, 3);
    // It stands 3 px outside the card, so its corner is that much rounder.
    const float corner = found->window ? cornerOf(found->window, card) + 3.f : 3.f;
    m_effect->fillDestinationParts(renderTarget, viewport, partsOf(box), box, 0.f, 0.95f, QVector3D(0.97f, 0.97f, 1.f), corner);
}

void BoardStage::drawName(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
                          KWin::EffectWindow *window, const QRectF &box)
{
    // Drawn at the display's own pixels, so the words stay sharp at any zoom.
    const double ratio = std::max(1.0, viewport.scale());
    Name &name = m_names[window];
    if (!name.texture || name.ratio != ratio) {
        QImage image((NameSize * ratio).toSize(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        image.setDevicePixelRatio(ratio);
        QPainter painter(&image);
        painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
        window->icon().paint(&painter, QRectF((NameSize.width() - NameIcon) / 2.0, 0, NameIcon, NameIcon).toRect());
        QFont font;
        font.setPixelSize(15);
        painter.setFont(font);
        painter.setPen(QColor(248, 248, 255, 235));
        const QRectF line(4, NameIcon + 8.0, NameSize.width() - 8.0, 24.0);
        painter.drawText(line, Qt::AlignCenter,
                         QFontMetrics(font).elidedText(m_effect->applicationDisplayName(window), Qt::ElideRight, int(line.width())));
        painter.end();
        name.texture = std::shared_ptr<KWin::GLTexture>(KWin::GLTexture::upload(image).release());
        if (name.texture) name.texture->setFilter(GL_LINEAR);
        name.ratio = ratio;
    }
    if (!name.texture) return;
    // A card narrower than its words shows them smaller, never cut by it.
    const double fit = std::min({1.0, (box.width() - 8.0) / (NameSize.width() * 0.6), (box.height() - 8.0) / NameSize.height()});
    if (fit < 0.3) return;
    const QSizeF size = NameSize * fit;
    const double scale = viewport.scale();
    const QPointF at = box.center() - QPointF(size.width(), size.height()) / 2.0;
    KWin::ShaderBinder binder(KWin::ShaderTrait::MapTexture);
    auto *shader = KWin::ShaderManager::instance()->getBoundShader();
    auto matrix = viewport.projectionMatrix();
    matrix.scale(scale, scale);
    matrix.translate(std::round(at.x() * scale) / scale, std::round(at.y() * scale) / scale);
    shader->setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, matrix);
    shader->setColorspaceUniforms(KWin::ColorDescription::sRGB, renderTarget.colorDescription(),
                                  KWin::RenderingIntent::Perceptual);
    const bool blended = glIsEnabled(GL_BLEND);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    name.texture->bind();
    name.texture->render(size);
    name.texture->unbind();
    if (!blended) glDisable(GL_BLEND);
}
}
