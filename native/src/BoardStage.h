/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <array>
#include <QElapsedTimer>
#include "BoardCamera.h"

#include <KConfigWatcher>

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QTimer>

#include <memory>
#include <optional>

namespace KWin
{
class EffectWindow;
class GLTexture;
class LogicalOutput;
class Region;
class RenderTarget;
class RenderViewport;
class WindowPaintData;
}

namespace Kadunce
{
class BoardInput;
struct BoardCarry;
class Effect;

// The camera's steps: one level in, one level out, back to the view before,
// and the window in use alone at the display's full size (or back to its place).
enum class BoardStep { In, Out, Back, Alone };

// How one window of a Board is drawn: where on its display, as what, and the
// frame KWin was given for it.
struct BoardDrawn {
    QPointer<KWin::EffectWindow> window;
    Board::Tier tier = Board::Tier::Live;
    // Where it is drawn on its display.
    QRectF screen;
    // The frame KWin keeps it at. A parked window's lies beyond every display.
    QRectF frame;
};

// The Board's side of the effect: the per-display switch (kaduncerc [Board]),
// its keys, and drawing each window of a Board where its place is on screen.
// Which window goes where is the desktop stage's (DesktopStageBoard.cpp).
class BoardStage : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "co.goodinput.Kadunce.Board")

public:
    explicit BoardStage(Effect *effect);
    ~BoardStage() override;

    // On for the display, by its name or by the lasting identity it was
    // switched on under. Never on the primary card display or a built-in panel.
    [[nodiscard]] bool isOn(const KWin::LogicalOutput *output) const;
    [[nodiscard]] QString refusal(const KWin::LogicalOutput *output) const;
    // Meta+Alt+Up, Down, Left, Right and Return (deprecated: Meta+wheel pages);
    // Meta+Shift+Left and Right swap the window in use with its neighbour.
    bool answerKey(int key, Qt::KeyboardModifiers modifiers, bool repeat);

    // A display's Board windows now stand as `drawn`. Each travels from where
    // it was drawn to its new place; with `settleAfter` the stage is told
    // once that travel ends, so live windows are resized only then.
    void show(const QString &output, const QList<BoardDrawn> &drawn, bool settleAfter);
    void forget(KWin::EffectWindow *window);
    [[nodiscard]] bool holds(const KWin::EffectWindow *window) const;
    [[nodiscard]] bool parked(const KWin::EffectWindow *window) const;
    // Drawn moved or scaled this frame.
    [[nodiscard]] bool transforms(const KWin::EffectWindow *window) const;
    // Draws a Board window at its place; nothing for any other window.
    std::optional<bool> paintWindow(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
                                    KWin::EffectWindow *window, int mask, const KWin::Region &deviceRegion,
                                    KWin::WindowPaintData &data);
    [[nodiscard]] static int travelDuration() { return 220; }
    // A Board window's title bar is dragged on a Board display: the Board
    // takes the carry from KWin (BoardCarry.cpp). False for any other move.
    bool beginCarry(KWin::EffectWindow *window);
    [[nodiscard]] bool carries(const KWin::EffectWindow *window) const;
    // Over the windows: the place map of a carry on `screen`.
    void drawCarry(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
                   const KWin::Region &deviceRegion, KWin::LogicalOutput *screen);
    // The session may be ending (SessionEndHold.h): windows closing now are
    // not given up by the person.
    [[nodiscard]] bool sessionEnding() const;

public Q_SLOTS:
    Q_SCRIPTABLE bool board(const QString &output) const;
    // Switches a display's Board on or off; answers what it did.
    Q_SCRIPTABLE QString setBoard(const QString &output, bool on);
    // in, out, back or alone, as the keys do.
    Q_SCRIPTABLE bool step(const QString &which);
    // Every Board window: name, tier, drawn and frame rectangles.
    Q_SCRIPTABLE QString boardState() const;

private:
    enum class Repaint { Show, FrameChanged, Tick, Forget };
    void repaint(Repaint source, const QRectF &area = {});
    std::array<int, 4> m_repaints{};
    QElapsedTimer m_repaintClock;
    struct Drawn {
        QPointer<KWin::EffectWindow> window;
        QString output;
        Board::Tier tier = Board::Tier::Live;
        QRectF from;
        QRectF to;
        QRectF frame;
        QElapsedTimer clock;
        // The frame was changed and its client has not yet drawn it.
        std::optional<QElapsedTimer> resizing;
    };
    [[nodiscard]] QRectF drawnNow(const Drawn &drawn) const;
    [[nodiscard]] bool travelling(const Drawn &drawn) const;
    void reload();
    void watch(KWin::EffectWindow *window);
    void frameChanged(KWin::EffectWindow *window);
    void tick();
    void drawIcon(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
                  KWin::EffectWindow *window, const QRectF &box);

    Effect *m_effect;
    KConfigWatcher::Ptr m_watcher;
    // Display name to whether its switch reads on, and the lasting identity
    // it was switched on under.
    QHash<QString, QString> m_switchedOn;
    QSet<QString> m_onNow;
    QHash<const KWin::EffectWindow *, Drawn> m_drawn;
    QSet<const KWin::EffectWindow *> m_watched;
    QHash<const KWin::EffectWindow *, std::shared_ptr<KWin::GLTexture>> m_icons;
    QHash<QString, QTimer *> m_settles;
    QTimer m_frames;
    std::unique_ptr<BoardInput> m_input;
    void carryMove(QPointF at);
    void carryEnd(bool commit);
    void carryPage();
    std::unique_ptr<BoardCarry> m_carry;
};
}
