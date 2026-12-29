/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "FrostedBox.h"
#include "MotionTime.h"

#include <wayland/surface.h>

#include <QElapsedTimer>
#include <QPointer>
#include <QTimer>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <optional>

namespace Kadunce::FloatingGlass
{

inline constexpr int ToneChangeMs = 220;
inline constexpr int GlassFadeMs = 160;
// Docked keys make the window behind them grow or shrink, all at once, and it
// may do so a moment after they have settled. For this long after either, what
// is under the glass comes through in a share that halves every EaseHalfMs.
inline constexpr int EaseMs = 420;
inline constexpr int EaseHalfMs = 55;
// The brightness beneath is looked at this often while frames are drawn, and
// read a moment after it was asked for, so that no frame waits for it.
inline constexpr int LookAgainMs = 250;
inline constexpr int LookReadMs = 60;
// How long the glass waits where it is for its shape and the keys' surface to
// be of one mind.
inline constexpr int AgreeMs = 120;
inline constexpr int RedrawMs = 60;
inline constexpr int LookColumns = 16;
inline constexpr int LookRows = 8;
// Light above the one, dark below the other: between them it stays as it is.
inline constexpr double LightAbove = 0.62;
inline constexpr double DarkBelow = 0.48;

inline float share(const QElapsedTimer &since, int ms)
{
    const int over = motionDuration(ms, KWin::effects->animationTimeFactor());
    return !since.isValid() || over <= 0 ? 1.0F : float(std::clamp(double(since.elapsed()) / over, 0.0, 1.0));
}

// The pane under the keys: its shape, how far it has come in, and how
// bright the work beneath it is (EffectKeysGlass.cpp).
struct KeysGlass {
    KeysGlass()
    {
        read.setSingleShot(true);
        read.setInterval(LookReadMs);
        redraw.setSingleShot(true);
        redraw.setInterval(RedrawMs);
    }
    ~KeysGlass()
    {
        if (pixels) glDeleteBuffers(1, &pixels);
    }

    // Two steps of halving: shapes under the glass can still be told apart.
    FrostedBox box{2};
    // The card, and the size of the surface it was told for.
    struct Shape {
        QSizeF whole;
        QRectF card;
        double radius = 0.0;
    };
    Shape shape;
    // Told just ahead of the frame it belongs to, and taken up with it.
    std::optional<Shape> next;
    QPointer<KWin::SurfaceInterface> surface;
    QElapsedTimer apart;
    bool shown = false;
    QElapsedTimer shownSince;
    bool light = false;
    QElapsedTimer toneSince;
    QRectF drawn;
    QElapsedTimer easing;
    QElapsedTimer blended;

    std::unique_ptr<KWin::GLTexture> lookTexture;
    std::unique_ptr<KWin::GLFramebuffer> look;
    GLuint pixels = 0;
    QElapsedTimer looked;
    QTimer read;
    QTimer redraw;

    // Where the card is now. Its shape is told on the bus and its surface moves
    // on its own, so for a frame one can be ahead of the other as a resize
    // begins or ends: the card itself has not moved then, and neither does
    // the glass.
    // A docked card runs past its surface, and the screen, at the bottom.
    QRectF place(const QRectF &surface, bool docked)
    {
        const bool agree = std::abs(surface.width() - shape.whole.width()) < 1.5 && std::abs(surface.height() - shape.whole.height()) < 1.5;
        if (agree) apart.invalidate();
        else if (!apart.isValid()) apart.start();
        if (!agree && !drawn.isEmpty() && apart.elapsed() < AgreeMs) return drawn;
        return shape.card.translated(surface.topLeft()).intersected(docked ? surface.adjusted(0, 0, 0, shape.radius) : surface);
    }

    float strength(bool docked) const
    {
        // Docked keys come up from below the edge, glass and all.
        if (docked) return shown ? 1.0F : 0.0F;
        const float part = share(shownSince, GlassFadeMs);
        return shown ? part : 1.0F - part;
    }

    [[nodiscard]] bool eases() const { return share(easing, EaseMs) < 1.0F; }

    // How much of what is under docked glass now is let through this frame.
    float taken()
    {
        const int half = motionDuration(EaseHalfMs, KWin::effects->animationTimeFactor());
        // After a rest the frame before is long ago: this is a first, small step.
        const double past = blended.isValid() ? double(blended.elapsed()) : 0.0;
        const double since = past > 250.0 ? 8.0 : past;
        blended.start();
        return !eases() || half <= 0 ? 1.0F : float(1.0 - std::exp2(-since / half));
    }

    void askBrightness()
    {
        if (read.isActive() || (looked.isValid() && looked.elapsed() < LookAgainMs)) return;
        KWin::GLFramebuffer *under = box.smallest();
        if (!under) return;
        if (!look) {
            lookTexture = KWin::GLTexture::allocate(GL_RGBA8, QSize(LookColumns, LookRows));
            if (!lookTexture) return;
            look = std::make_unique<KWin::GLFramebuffer>(lookTexture.get());
            glGenBuffers(1, &pixels);
            glBindBuffer(GL_PIXEL_PACK_BUFFER, pixels);
            glBufferData(GL_PIXEL_PACK_BUFFER, LookColumns * LookRows * 4, nullptr, GL_STREAM_READ);
            glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        }
        if (!look->valid()) return;
        GLint reads = 0, draws = 0;
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &reads);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draws);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, under->handle());
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, look->handle());
        glBlitFramebuffer(0, 0, under->size().width(), under->size().height(), 0, 0, LookColumns, LookRows,
                          GL_COLOR_BUFFER_BIT, GL_LINEAR);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, look->handle());
        glBindBuffer(GL_PIXEL_PACK_BUFFER, pixels);
        glReadPixels(0, 0, LookColumns, LookRows, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, reads);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, draws);
        looked.start();
        read.start();
    }

    std::optional<double> brightness() const
    {
        if (!pixels) return std::nullopt;
        std::array<quint8, LookColumns * LookRows * 4> seen{};
        glBindBuffer(GL_PIXEL_PACK_BUFFER, pixels);
        const void *mapped = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, seen.size(), GL_MAP_READ_BIT);
        if (mapped) {
            std::copy_n(static_cast<const quint8 *>(mapped), seen.size(), seen.begin());
            glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
        }
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        if (!mapped) return std::nullopt;
        double sum = 0.0;
        for (size_t i = 0; i < seen.size(); i += 4) sum += 0.2126 * seen[i] + 0.7152 * seen[i + 1] + 0.0722 * seen[i + 2];
        return sum / (LookColumns * LookRows * 255.0);
    }
};

} // namespace Kadunce::FloatingGlass
