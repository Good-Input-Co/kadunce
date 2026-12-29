/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// The pane of glass the keys lie on (docs/ARCHITECTURE.md). The Keyboard says
// what shape its card has on its own surface; the glass is laid under that
// surface wherever it is drawn, so it travels with the keys. How bright the
// work beneath is decides whether the glass is light or dark, and the
// Keyboard is told, so that its keys can go with it.
#include "EffectInternal.h"
#include "KeysGlass.h"

#include <wayland/subcompositor.h>
#include <wayland/surface.h>

namespace Kadunce
{

using namespace FloatingGlass;

struct Effect::KeysGlass : FloatingGlass::KeysGlass {};

namespace
{
// Docked keys are drawn on their panel, floating ones on a child of it, which
// then has no size.
bool docked(const KWin::Window *panel)
{
    return panel->frameGeometry().width() >= 1.0 && panel->frameGeometry().height() >= 1.0;
}

// The panel once the keys are on screen.
const KWin::Window *shownPanel()
{
    const KWin::InputMethod *method = KWin::kwinApp()->inputMethod();
    const KWin::Window *panel = method && method->isVisible() ? method->panel() : nullptr;
    return panel && panel->readyForPainting() ? panel : nullptr;
}

// Where the surface the keys are drawn on stands. Their panel can have another
// child, the shade that shows where they would dock, so it is the one nearest
// the size the Keyboard gave.
struct KeysSurface {
    KWin::SurfaceInterface *surface = nullptr;
    QRectF box;
};
std::optional<KeysSurface> keysSurface(const KWin::Window *panel, const QSizeF &told)
{
    if (!panel || !panel->surface()) return std::nullopt;
    if (docked(panel)) {
        if (!panel->surface()->isMapped()) return std::nullopt;
        return KeysSurface{panel->surface(), QRectF(QPointF(panel->bufferGeometry().topLeft()), QSizeF(panel->surface()->size()))};
    }
    std::optional<KeysSurface> found;
    double least = 0.0;
    for (const auto &children : {panel->surface()->above(), panel->surface()->below()}) {
        for (const KWin::SubSurfaceInterface *child : children) {
            if (!child || !child->surface() || !child->surface()->isMapped()) continue;
            const QSizeF size(child->surface()->size());
            const double off = std::abs(size.width() - told.width()) + std::abs(size.height() - told.height());
            if (found && off >= least) continue;
            least = off;
            found = {child->surface(), QRectF(QPointF(panel->bufferGeometry().topLeft()) + child->position(), size)};
        }
    }
    return found;
}
}

bool Effect::keysGlass(double wide, double high, double x, double y, double width, double height, double radius, bool shown)
{
    if (!callerMayDrive()) return false;
    constexpr double Most = 16384.0;
    for (const double value : {wide, high, x, y, width, height, radius})
        if (!std::isfinite(value) || std::abs(value) > Most) return false;
    if (width < 0.0 || height < 0.0 || radius < 0.0 || !KWin::effects->isOpenGLCompositing()) return false;
    if (!m_keysGlass) {
        if (!KWin::effects->makeOpenGLContextCurrent()) return false;
        m_keysGlass = std::make_shared<KeysGlass>();
        m_keysGlass->box.create();
        connect(&m_keysGlass->read, &QTimer::timeout, this, &Effect::readKeysGlass);
        connect(&m_keysGlass->redraw, &QTimer::timeout, this, &Effect::repaintKeysGlass);
    }
    KeysGlass &glass = *m_keysGlass;
    if (!glass.box.ready()) return false;
    const KeysGlass::Shape told{QSizeF(wide, high), QRectF(x, y, width, height), radius};
    if (shown && glass.shown && followKeysSurface()) {
        // A new shape comes just ahead of the frame it belongs to and waits
        // for it; the timer is for a frame that never comes.
        glass.next = told;
        glass.redraw.start();
        return true;
    }
    glass.next.reset();
    glass.shape = told;
    if (glass.shown != shown) {
        glass.shown = shown;
        glass.shownSince.start();
        if (shown) glass.box.forget();
    }
    repaintKeysGlass();
    // Keys that ask for their glass hear which tone it has.
    tellKeysGlassTone();
    return true;
}

bool Effect::followKeysSurface()
{
    KeysGlass &glass = *m_keysGlass;
    const auto keys = keysSurface(shownPanel(), glass.shape.whole);
    if (!keys) return false;
    if (glass.surface == keys->surface) return true;
    if (glass.surface) disconnect(glass.surface, nullptr, this, nullptr);
    glass.surface = keys->surface;
    connect(keys->surface, &KWin::SurfaceInterface::committed, this, [this] {
        if (!m_keysGlass) return;
        if (!m_keysGlass->next) {
            // Docked keys on their way tell no new shape: their panel's top moves.
            const KWin::Window *panel = shownPanel();
            if (m_keysGlass->shown && panel && docked(panel) && std::abs(panel->frameGeometry().top() - m_keysGlass->drawn.top()) > 1.5) repaintKeysGlass();
            return;
        }
        m_keysGlass->redraw.stop();
        repaintKeysGlass();
    });
    return true;
}

void Effect::repaintKeysGlass()
{
    KeysGlass &glass = *m_keysGlass;
    if (glass.next) glass.shape = *std::exchange(glass.next, std::nullopt);
    if (const auto keys = keysSurface(shownPanel(), glass.shape.whole))
        KWin::effects->addRepaint(KWin::RectF(keys->box).toAlignedRect());
}

// Keys that asked while Kadunce was away, or whose glass goes with it, hear so.
void Effect::tellKeysGlassHere(bool here) const
{
    QDBusMessage said = QDBusMessage::createTargetedSignal(QStringLiteral("org.shuffle.Keyboard"),
        QStringLiteral("/Kadunce"), QStringLiteral("co.goodinput.Kadunce"), QStringLiteral("keysGlassHere"));
    said << here;
    QDBusConnection::sessionBus().send(said);
}

// A window under docked glass took another size.
void Effect::easeKeysGlass()
{
    if (m_keysGlass && m_keysGlass->shown) m_keysGlass->easing.start();
}

void Effect::tellKeysGlassTone() const
{
    QDBusMessage said = QDBusMessage::createTargetedSignal(QStringLiteral("org.shuffle.Keyboard"),
        QStringLiteral("/Kadunce"), QStringLiteral("co.goodinput.Kadunce"), QStringLiteral("keysGlassTone"));
    said << m_keysGlass->light;
    QDBusConnection::sessionBus().send(said);
}

void Effect::readKeysGlass()
{
    if (!m_keysGlass || !KWin::effects->makeOpenGLContextCurrent()) return;
    KeysGlass &glass = *m_keysGlass;
    const auto seen = glass.brightness();
    if (!seen) return;
    const bool light = glass.light ? *seen > DarkBelow : *seen > LightAbove;
    if (light == glass.light) return;
    glass.light = light;
    glass.toneSince.start();
    KWin::effects->addRepaint(KWin::RectF(glass.drawn).toAlignedRect());
    tellKeysGlassTone();
}

void Effect::drawKeysGlass(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
                           const KWin::EffectWindow *panel, double down)
{
    KWin::LogicalOutput *screen = m_paintingOutput;
    if (!m_keysGlass || !screen || !panel->window()) return;
    KeysGlass &glass = *m_keysGlass;
    const bool onEdge = docked(panel->window());
    const float strength = glass.strength(onEdge);
    const auto keys = strength > 0.0F && !glass.shape.card.isEmpty() ? keysSurface(panel->window(), glass.shape.whole) : std::nullopt;
    if (!keys) return;
    QRectF card = glass.place(keys->box, onEdge);
    // The panel is as tall as the keys on screen, and says so with each frame.
    const double top = panel->window()->frameGeometry().top();
    const bool travelling = down > 0.0 || (onEdge && top > card.top() + 1.5);
    // Docked, the glass ends where the keys' surface does, which is at the dock
    // while that stands below them, and is blurred from all it will cover.
    FrostedBox::Ease ease{card.intersected(keys->box), 1.0F};
    if (onEdge && top > card.top() + 1.5) card.setTop(top);
    card.translate(0.0, down);
    const QRectF seen = onEdge ? card.intersected(keys->box) : card;
    if (travelling) glass.easing.start();
    const QRectF bounds(screen->geometryF());
    QList<QRectF> parts;
    for (const auto &dirty : m_paintingRegion.rects()) {
        const QRectF part = QRectF(viewport.mapFromDeviceCoordinates(KWin::RectF(dirty))).intersected(bounds).intersected(seen);
        if (!part.isEmpty()) parts.append(part);
    }
    // Colours are lifted and brightness squeezed, towards black for light ink
    // or towards white, so a letter reads over anything.
    static constexpr FrostedBox::Veil Dark{0.0F, 0.0F, 1.7F, 0.50F, 0.40F};
    static constexpr FrostedBox::Veil Light{0.0F, 0.0F, 1.7F, 0.24F, 1.52F};
    const float turned = share(glass.toneSince, ToneChangeMs);
    const float light = glass.light ? turned : 1.0F - turned;
    FrostedBox::Veil veil = Dark;
    veil.contrast = std::lerp(Dark.contrast, Light.contrast, light);
    veil.gain = std::lerp(Dark.gain, Light.gain, light);
    if (!onEdge) glass.box.forget();
    else if (!parts.isEmpty()) ease.taken = glass.taken();
    if (!glass.box.paint(renderTarget, viewport, parts, card, glass.shape.radius, bounds, strength, veil, onEdge ? &ease : nullptr)) return;
    glass.drawn = card;
    m_frostDrawn[screen->name()].append(seen.intersected(bounds));
    const bool easing = onEdge && glass.eases();
    if (easing || turned < 1.0F || share(glass.shownSince, GlassFadeMs) < 1.0F)
        m_settingsFrostFading.append(seen.toAlignedRect());
    // A picture of part of the display says nothing of the whole card, and
    // neither does the edge that docked keys rise from: they keep the tone they had
    // until all has settled.
    if (glass.shown && !travelling && !easing && QRectF(viewport.renderRect()).contains(seen.intersected(bounds))) glass.askBrightness();
}

} // namespace Kadunce
