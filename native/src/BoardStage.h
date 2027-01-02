/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <array>
#include "AppStart.h"
#include <QElapsedTimer>
#include "BoardCamera.h"
#include "CardStageController.h"
#include "DesktopStageController.h"
#include "OpenedFrom.h"
#include "PendingLaunch.h"
#include "PlacementAim.h"
#include "StuckNotes.h"

#include <KConfigWatcher>
#include <KSharedConfig>

#include <QDBusContext>
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QTimer>

#include <memory>
#include <optional>
#include <vector>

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
struct NamedLight;
struct MakesWay;
class Effect;

// The camera's steps: one level in, one level out, back to the view before,
// and the window in use alone at the display's full size (or back to its place).
enum class BoardStep { In, Out, Back, Alone };

// How one window of a Board is drawn: where on its display, as what, and the
// frame KWin was given for it.
// The top of a Stack's card in Spread, which is the hand's (StackBars.h).
struct BoardBar {
    // From the front of those shown, 0; out of sight, -1, or but an edge.
    int rung = 0;
    bool edge = false;
    [[nodiscard]] bool shows() const { return rung >= 0 || edge; }
    double height = 0.0;
    // How much of the card shows over the nearest one in front; 0 for all.
    double covered = 0.0;
    // How much of its place's height the tops over the card have.
    double lift = 0.0;
    double out = 1.0;
    int place = 1, of = 1;
    // How many are out of sight behind it.
    int more = 0;
    bool held = false;
};
struct BoardDrawn {
    QPointer<KWin::EffectWindow> window;
    Board::Tier tier = Board::Tier::Live;
    // Where it is drawn on its display.
    QRectF screen;
    // The frame KWin keeps it at. A parked window's lies beyond every display.
    QRectF frame;
    // Its display shows Spread, so it is drawn whatever its tier.
    bool spread = false;
    // It waits behind the front window of a Stack, drawn nowhere.
    bool behind = false;
    // In Spread its edge shows beside that front window.
    bool peeks = false;
    QPointer<KWin::EffectWindow> front;
    std::optional<BoardBar> bar;
    // It fills the screen over the Board, at the frame KWin gave it.
    bool fills = false;
    // It ends above the keys on screen, not where its place does.
    bool shortForKeys = false;
};

// The gap two cards made of one would keep between them.
constexpr double RoomSeam = 3.0;

// The Board's side of the effect: the per-display switch (kaduncerc [Board]),
// its keys, and drawing each window of a Board where its place is on screen.
// Which window goes where is the desktop stage's (DesktopStageBoard.cpp).
class BoardStage : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "co.goodinput.Kadunce.Board")

public:
    explicit BoardStage(Effect *effect);
    ~BoardStage() override;

    // Every display that holds cards has a Board, whatever was saved for it
    // before. [Board] Always=false brings back one switch for each: on by the
    // display's name or by the lasting identity it was switched on under.
    [[nodiscard]] static bool always(const KSharedConfig &config);
    [[nodiscard]] bool isOn(const KWin::LogicalOutput *output) const;
    // Every display, the built-in one too, may have a Board of whole views
    // ([Board] AnyDisplay with WholeViews). What only that needs waits for it.
    [[nodiscard]] bool everywhere() const;
    // How a window opens there: as the display is sized, and with no choice
    // made one taller than it is wide shares its height.
    // The next first window of one of these applications opens beside the card
    // in front, in Spread the middle one, where both fit, though new ones open
    // alone. Asked once, and not for long.
    bool openBeside(const QStringList &applicationIds);
    struct Beside {
        PendingLaunch application;
        QPointer<KWin::EffectWindow> front;
        QElapsedTimer since;
        Board::Books::Opens opens = Board::Books::Opens::Beside;
    };
    // A window about to be placed was opened from that card, and lands where
    // the person chose for the two applications (OpenedFrom.h).
    void openedFrom(const KWin::EffectWindow *window, KWin::EffectWindow *card, OpenedFrom::Lands lands);
    void forgetOpenedFrom(const KWin::EffectWindow *window);
    [[nodiscard]] std::optional<Beside> takeBeside(const KWin::EffectWindow *window);
    [[nodiscard]] Board::Books::Opens opensOn(const KWin::LogicalOutput *output) const;
    // Where the keys on screen begin, while they type into this window.
    [[nodiscard]] std::optional<double> keysTopFor(KWin::LogicalOutput *output, const KWin::EffectWindow *window) const;
    // Thrown out of Spread, it stays out of sight while its app closes.
    [[nodiscard]] bool thrownAway(const KWin::EffectWindow *window) const;
    // Closed in Spread, and drawn here until it has faded.
    [[nodiscard]] bool fading(const KWin::EffectWindow *window) const { return leavingOf(window); }
    // A finished screenshot stands over the Board's windows at its own size:
    // a place of its own would move the person's work out of view.
    [[nodiscard]] bool floatsOver(const KWin::EffectWindow *window, const QString &identity) const;
    // Whether any display has a Board, connected or not. What came with
    // the Board to a display of cards is on only then: a pair as one entry of
    // Spread and kept whole, paging beside it, the tablet's map, and the rail.
    [[nodiscard]] bool switchedOn() const { return m_always || !m_switchedOn.isEmpty(); }
    [[nodiscard]] static bool anySwitchedOn(const KSharedConfig &config);
    [[nodiscard]] QString refusal(const KWin::LogicalOutput *output) const;
    // The card of a Stack in the hand in Spread, by name and place, and where.
    struct HeldName { QString text; const KWin::LogicalOutput *output = nullptr; };
    [[nodiscard]] std::optional<HeldName> heldName() const;
    // Meta+Shift and an arrow move or fill the window in use, and Meta+Shift+B
    // sets it side by side with the next or apart from it.
    bool answerKey(int key, Qt::KeyboardModifiers modifiers, bool repeat);

    // What a press at `at`, on a Board display, would take: a line between
    // places (1 columns, 2 rows, 3 both) or the outer gutter that pages the
    // view (-1 left, 1 right, 0 with nothing there to page to).
    struct Press { int line = 0; int side = 0; };
    [[nodiscard]] std::optional<Press> pressAt(QPointF at) const;
    // The width the wheel gave the card in the hand, a share of the view.
    [[nodiscard]] double carryWide() const;
    // Whether a card in the hand is held where the row in Spread slides.
    [[nodiscard]] bool turnsRow() const;

    // A display's Board windows now stand as `drawn`. Each travels from where
    // it was drawn to its new place; with `settleAfter` the stage is told
    // once that travel ends, so live windows are resized only then.
    void show(const QString &output, const QList<BoardDrawn> &drawn, bool settleAfter);
    // Windows already shown are drawn at new places, gliding there or at once;
    // their frames are left alone.
    void place(const QList<BoardDrawn> &drawn, bool travel);
    void forget(KWin::EffectWindow *window);
    [[nodiscard]] bool holds(const KWin::EffectWindow *window) const;
    // The windows minimized on a display, and drawing them in its Spread.
    [[nodiscard]] QList<KWin::EffectWindow *> asleepOn(const KWin::LogicalOutput *output) const;
    void keepAsleep(const QString &output, const QList<BoardDrawn> &asleep, double pulled);
    void dropAsleep(KWin::EffectWindow *window);
    [[nodiscard]] bool parked(const KWin::EffectWindow *window) const;
    // A parked window is asked for each size once.
    [[nodiscard]] bool asked(const KWin::EffectWindow *window, QSizeF size) const;
    void ask(const KWin::EffectWindow *window, QSizeF size);
    // Parked, and KWin still counts it to its Board's display.
    [[nodiscard]] bool parkedAtHome(const KWin::EffectWindow *window) const;
    // Some display's cards hold it, so the Board takes it from them (BoardGather.cpp).
    // A window whose application alone says how large it is, as a game does.
    [[nodiscard]] bool sizesItself(const KWin::EffectWindow *window) const;
    // §4, Apps that size themselves: the size one of them has in its place,
    // first the one it had before the Board, then what it or a person gives it.
    [[nodiscard]] std::optional<QSizeF> ownSize(const KWin::EffectWindow *window) const;
    void learnOwnSize(const KWin::EffectWindow *window, const WindowPlace &before);
    void sizingChanged(KWin::EffectWindow *window);
    [[nodiscard]] bool heldAsCard(const KWin::EffectWindow *window) const;
    // Whether a window is shown at its own size, not as a picture or in Spread.
    // Its place grew and it is still drawn where it was.
    [[nodiscard]] bool staysPut(const KWin::EffectWindow *window) const;
    [[nodiscard]] bool standsLive(const KWin::EffectWindow *window) const;
    // The application window last in use, whatever has the keys now.
    [[nodiscard]] KWin::EffectWindow *lastUsed() const { return m_lastUsed; }
    // Its dialog has the keys, so it is the one in use.
    void usedByDialog(KWin::EffectWindow *lead);
    // Effect::nothingInUse, for the controller.
    [[nodiscard]] static bool nothingInUse();
    // The one in use before it: a window just opened is in use itself.
    [[nodiscard]] KWin::EffectWindow *usedBefore() const { return m_usedBefore; }
    // Drawn moved or scaled this frame.
    [[nodiscard]] bool transforms(const KWin::EffectWindow *window) const;
    // Dialogs (BoardDialogs.cpp). Whether a Board window stands in view, is
    // on its way or in hand, or is seen elsewhere than where it stands or not
    // at all; nothing for one on no Board.
    enum class Lead { Stands, Comes, Away };
    // The application window a dialog belongs to; any other window itself.
    [[nodiscard]] KWin::EffectWindow *leadOf(KWin::EffectWindow *window) const;
    [[nodiscard]] std::optional<Lead> leadStands(const KWin::EffectWindow *lead) const;
    // Drawn with its application's card, not where it stands.
    [[nodiscard]] bool drawsOnCard(const KWin::EffectWindow *dialog) const;
    // Learns where on its card a dialog is; whether the card now stands
    // elsewhere than the dialog followed it to, and bringing it there.
    [[nodiscard]] bool dialogStrays(KWin::EffectWindow *dialog, const KWin::EffectWindow *lead);
    void bringDialog(KWin::EffectWindow *dialog, const KWin::EffectWindow *lead);
    void forgetDialog(const KWin::EffectWindow *dialog) { m_dialogPlaces.remove(dialog); }
    // Of the windows in view on a display, the one last in use; and that one
    // where this window's Board is.
    [[nodiscard]] KWin::EffectWindow *inViewOn(const QString &output) const;
    [[nodiscard]] KWin::EffectWindow *besideWaiting(const KWin::EffectWindow *lead) const;
    // The window in use there was minimized: one in view takes the keys.
    void keysAfterMinimizing(const QString &output);
    // In Spread or in hand, one picture of the whole window is drawn.
    [[nodiscard]] bool drawsWhole(const KWin::EffectWindow *window) const;
    // Draws a Board window at its place; nothing for any other window.
    std::optional<bool> paintWindow(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
                                    KWin::EffectWindow *window, int mask, const KWin::Region &deviceRegion,
                                    KWin::WindowPaintData &data);
    [[nodiscard]] static int travelDuration() { return 220; }
    [[nodiscard]] static int travelFor(double distance, double screen);
    // A Board window's title bar is dragged on a Board display: the Board
    // takes the carry from KWin (BoardCarry.cpp). False for any other move.
    bool beginCarry(KWin::EffectWindow *window);
    [[nodiscard]] bool carries(const KWin::EffectWindow *window) const;
    // One the person moved, sized or stacked keeps to this display.
    void placedByHand(KWin::EffectWindow *window) const;
    // A window carried from another display is over `output`: on a Board
    // display its place map names where it would go. False on any other.
    bool visit(KWin::EffectWindow *window, KWin::LogicalOutput *output, QPointF at);
    // Where a window that just landed was let go on the map, told once.
    std::optional<DesktopStageController::BoardAim> takeLanding(const KWin::EffectWindow *window);
    // The carry of `window` over the display is over: it lands soon or not at all.
    void visitorLetGo(const KWin::EffectWindow *window);
    // A tab pulled out of `source` and let go stands beside it, where the
    // place map named nowhere else.
    bool settlePulledOut(KWin::EffectWindow *window, KWin::EffectWindow *source);
    // An application another program carries is over `at` (BoardPlacement.cpp):
    // Place where the map names one, None where it offers none, and nothing
    // where no Board answers.
    std::optional<PlacementAimKind> aimAsked(QPointF at);
    // The box it would land in there, lit yet or not; nothing where none is offered.
    [[nodiscard]] std::optional<QRectF> askedPlace() const;
    // Its carry is over, with nothing done.
    void dropAsked();
    // Let go where it was last aimed: the place is kept for its window.
    void letGoAsked(const QStringList &applicationIds, const QString &windowId);
    // Refused, it goes nowhere; a launch taken keeps its place until its
    // window opens, and one no longer waited for loses it.
    void forgetAsked();
    void keepAsked() { m_placed = std::exchange(m_letGo, std::nullopt); }
    void forgetLaunch();
    // Kept waiting for past the usual, with its room still open.
    [[nodiscard]] bool stillStarting() const;
    // Puts the window it was for in that place, from wherever it stands.
    bool landAsked(KWin::EffectWindow *window, KWin::LogicalOutput *output);
    // Escape ends it; whether there was one.
    bool escapeAsked();
    // The least size an application's window needs, told as one arrives.
    void noteNeed(const KWin::EffectWindow *window, QSizeF need);
    // The half of a card an aim beside it takes.
    static QRectF sideOf(const DesktopStageController::BoardAim &aim);
    // Over the windows: the place map of a carry on `screen`.
    // Over the window in hand, which would hide them.
    void drawMarks(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
                   const KWin::Region &deviceRegion, KWin::LogicalOutput *screen);
    void drawCarry(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
                   const KWin::Region &deviceRegion, KWin::LogicalOutput *screen);
    // The session may be ending (SessionEndHold.h): windows closing now are
    // not given up by the person.
    [[nodiscard]] bool sessionEnding() const;

    // Everything a Board display holds some other way comes onto its Board,
    // from the next turn (BoardGather.cpp).
    void gatherSoon();
    // A Board window given back to the desktop (BoardRelease.cpp): by the
    // keys, or let go at `at` on the bottom edge. False for one on no Board.
    bool giveToDesktop(KWin::EffectWindow *window, std::optional<QPointF> at = std::nullopt);
    [[nodiscard]] bool isLoose(const KWin::EffectWindow *window) const;
    // Where the window in hand would stand on the desktop, let go now.
    [[nodiscard]] std::optional<QRectF> desktopAimOn(const KWin::LogicalOutput *output) const;
    // A Board window goes to another display, which holds it its own way.
    void sendAway(KWin::EffectWindow *window, KWin::LogicalOutput *there);
    // Sent, by its Board or by KWin's own key or menu, and its client has yet
    // to draw the size that takes it there.
    [[nodiscard]] bool leaving(KWin::EffectWindow *window);
    void noteSent(KWin::EffectWindow *window, KWin::LogicalOutput *there);
    [[nodiscard]] bool displaysJustChanged() const;

    // Spread on Board displays (BoardSpreadStage.cpp). The display meant is
    // the one the effect's calls are scoped to; nothing, where its Board is off.
    [[nodiscard]] std::optional<bool> spreadHere() const;
    // Asked for by name, even the window in use: its Spread closes on it.
    void called(KWin::EffectWindow *window);
    // Meta+Shift+B found no card to stand beside, for want of room if any.
    void saysUnpaired(bool room);
    bool toggleSpread();
    // A gesture pulls the Board back under the fingers, then keeps it so or
    // lets it spring back.
    bool followSpread(double progress);
    bool finishSpread(bool open);
    [[nodiscard]] bool spreadOpenOn(const KWin::LogicalOutput *output) const;
    [[nodiscard]] bool spreadOpenAnywhere() const;
    // Spread is open and no hand still pulls it so.
    [[nodiscard]] bool spreadFormed() const { return spreadHere().value_or(false) && !m_followsSpread; }
    // Whether Gooseberry's own notes step aside: Spread draws them, and goes
    // on doing so on each card in view as it closes, until they stand there.
    [[nodiscard]] bool notesAside() const;
    // The stage the keys act on: a Board display's open Spread before
    // `otherwise`, the display in use first.
    [[nodiscard]] QString spreadKeysStage(const QString &otherwise) const;
    // Plain keys are Spread's now: Search, Table and a grab have none of them.
    [[nodiscard]] bool spreadTakesKeys() const;
    // What a display's Spread tells the panels.
    [[nodiscard]] KWin::EffectWindow *spreadSelected() const;
    // Where a display's Spread has a card, or will once it stops moving, for
    // what points at it; none for one that waits behind a Stack's front.
    [[nodiscard]] std::optional<QRectF> spreadPlace(const KWin::EffectWindow *window) const;
    // What a screen reader hears of its chosen card; empty with none.
    [[nodiscard]] QString spokenLine(const KWin::LogicalOutput *output) const;
    // The display whose Spread that is: the one in use, else any with it open.
    [[nodiscard]] KWin::LogicalOutput *spokenDisplay() const;
    [[nodiscard]] bool spreadEmptyHere() const;

    // Lets saved places go whose windows have not come back in this time.
    void forgetPlacesIn(int ms);
    // The application a rail names a window by, never its title; or nothing.
    [[nodiscard]] QString railName(KWin::EffectWindow *window) const;
    // The rows of cards as they stand this frame; a change tells the rails.
    void noteCardRow(const QString &row);

    // Reads which displays the switch is on for, and starts or ends each.
    void reload();

Q_SIGNALS:
    // What rail() answers for a display has changed.
    Q_SCRIPTABLE void railChanged(const QString &output, const QString &rail);

public Q_SLOTS:
    Q_SCRIPTABLE bool board(const QString &output) const;
    // Switches a display's Board on or off; answers what it did.
    Q_SCRIPTABLE QString setBoard(const QString &output, bool on);
    // out and back page; in and alone bring the window in use into view.
    Q_SCRIPTABLE bool step(const QString &which);
    // The Board on a display as a rail shows it, in Board pixels: its columns
    // ([left, width]) and the application each is of (names), and of each card in it from the top (books), its whole width, and the part in view (offset, view).
    // Empty where there is none, and while one window fills the screen. On a
    // display of cards it is their row, each entry a screen wide, and it `steps` from one to the next
    // rather than sliding (CardRail.cpp).
    Q_SCRIPTABLE QString rail(const QString &output) const;
    // Slides the Board so that `offset` is at the display's left edge, at
    // once, or, with `rest`, to the nearest place it rests.
    Q_SCRIPTABLE bool slideTo(const QString &output, double offset, bool rest);
    // Brings a column, by its place in rail(), on screen and into use.
    Q_SCRIPTABLE bool goTo(const QString &output, int column);
    // One screenful right (1) or left (-1).
    Q_SCRIPTABLE bool page(const QString &output, int direction);
    // The application a requester is about to carry (REQUESTS.md): the map
    // then offers only places it fits. `windowId` is empty if not running.
    Q_SCRIPTABLE void carryApplication(const QStringList &applicationIds, const QString &windowId);
    // Every Board window: name, tier, drawn and frame rectangles.
    Q_SCRIPTABLE QString boardState() const;

private:
    void noteRails();
    QHash<QString, QString> m_railsTold;
    bool m_railsDue = false;
    void gather();
    struct Loose {
        QPointer<KWin::EffectWindow> window;
        // Its title bar was taken since: let go elsewhere, it comes back.
        bool taken = false;
        QPointF letGo;
    };
    QList<Loose> m_loose;
    [[nodiscard]] bool staysLoose(KWin::EffectWindow *window);
    void looseTaken(KWin::EffectWindow *window);
    [[nodiscard]] QRectF looseBox(const KWin::EffectWindow *window, KWin::LogicalOutput *output, QPointF at) const;
    [[nodiscard]] bool aimsAtDesktop();
    // A held title bar shows its Stack (BoardLadder.cpp).
    void armLadder();
    void showLadder(bool still);
    void foldLadder();
    [[nodiscard]] bool ladderShown() const;
    [[nodiscard]] bool ladderHolds() const;
    [[nodiscard]] bool ladderFollows(QPointF at);
    [[nodiscard]] bool ladderTurns(double turned);
    // The wheel turned with a card in the hand makes it wider or narrower.
    bool carrySizes(double turned);
    [[nodiscard]] bool ladderLetGo(bool commit);
    void giveBackToCards();
    // The last place a window from another display was held over.
    struct Visitor {
        QPointer<KWin::EffectWindow> window;
        QString output;
        DesktopStageController::BoardAim aim;
        QElapsedTimer since; // started as it is let go: in the hand it waits
        QPointF came; // where the hand came onto the display
    };
    std::optional<Visitor> m_visitor;
    std::unique_ptr<NamedLight> m_visitorLight;
    // What a requester carries, and where it was let go until its window is there.
    struct Asked {
        std::optional<PendingLaunch> application;
        QPointer<KWin::EffectWindow> window;
        bool running = false;
    };
    Asked m_asked;
    bool m_askEscaped = false;
    struct Placed {
        Asked what;
        QString output;
        DesktopStageController::BoardAim aim;
        QElapsedTimer since;
        bool landed = false;
    };
    std::optional<Placed> m_letGo;
    const KWin::EffectWindow *m_landed = nullptr; // compared, never followed
    std::optional<Placed> m_placed;
    // The card beside keeps its room open for one just started, until its
    // window comes, is waited for no longer, or a person needs what is behind.
    bool m_roomHeld = false;
    // While it is held: whether the application is still starting, and what
    // hears one of its windows, open all along, answer in its stead.
    AppStart m_start;
    std::unique_ptr<QObject> m_answers;
    void closeHeldRoom(bool commit);
    void tendHeldRoom();
    // A press where the card seems not to be closes the room, and reaches nothing.
    bool pressInHeldRoom(QPointF at);
    QHash<QString, QSizeF> m_needs;
    [[nodiscard]] static Asked askedFor(const QStringList &applicationIds, const QString &windowId);
    void endAsked(bool commit);
    // Whose place a carry is about: a window that waits in a Stack goes with it.
    [[nodiscard]] KWin::EffectWindow *carriedAs() const;
    void settleRooms(bool commit, const QString &going = QString());
    bool m_gatherDue = false;
    bool m_gathering = false;
    int m_gatherTries = 0;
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
        int travel = travelDuration();
        // The frame was changed and its client has not yet drawn it.
        std::optional<QElapsedTimer> resizing;
        // Sent to another display, and when.
        std::optional<QElapsedTimer> sent;
        QPointer<KWin::LogicalOutput> sentTo;
        // Sent, it never went.
        bool stayed = false;
        QSizeF before;
        // How often it was asked again for that frame, having kept a size of
        // its own.
        int again = 0;
        // The size it was last asked for while parked.
        QSizeF asked;
        bool spread = false;
        bool fills = false;
        bool shortForKeys = false;
        bool behind = false;
        bool peeks = false;
        QPointer<KWin::EffectWindow> front;
        // Its top in a Stack in Spread, since when it has one, and
        // whether it goes as the card travels back.
        std::optional<BoardBar> bar;
        QElapsedTimer barSince;
        bool barLeaves = false;
        // Its place changed size while it stood there live: its picture keeps
        // its own size, cropped by the place, until its client has drawn it.
        bool cropped = false;
        // Its place grew: it does once its client has drawn that size, so no
        // part of it is ever empty. It stays where it was for as long as most
        // take to; after that it goes to its place no larger than it is.
        bool waits = false;
        bool stays = false;
        // The size its window had as it set off.
        QSizeF own;
        // Let go by the hand: it sets off at its window's own scale, and so is
        // cropped too.
        bool ownScale = false;
        // The window let go over it goes in front of it: it stays in sight
        // until that one is there.
        bool covered = false;
        // The row it stands in made its place another shape with a card in
        // the hand: its picture fills the place at the row's scale, cut or
        // with the card's own backing, until its client has drawn the shape.
        QElapsedTimer reshaped;
        // Minimized, and held drawn while Spread shows it (BoardAsleep.cpp).
        std::shared_ptr<KWin::EffectWindowVisibleRef> asleep;
        QElapsedTimer cameIn;
        double pulled = 1.0;
    };
    // Where on its card a dialog is, its middle as a share of the card, and
    // the card's frame when it was last brought there.
    struct DialogPlace {
        QRectF card;
        QPointF at{0.5, 0.5};
        // The card as it last stood short for the keys on screen.
        QRectF shortCard;
    };
    QHash<const KWin::EffectWindow *, DialogPlace> m_dialogPlaces;
    [[nodiscard]] bool drawnElsewhere(const KWin::EffectWindow *lead) const;
    // Those of a card just drawn with its corner there, at its scale.
    bool paintDialogs(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, KWin::EffectWindow *lead,
                      QPointF corner, double scale, double opacity, const KWin::Region &clip);
    bool m_viewTold = false;
    // Drawn as KWin has it: it fills the screen, or is being resized.
    [[nodiscard]] static bool asItIs(const Drawn &drawn);
    // Where it is on its way to its place, and where it is drawn: as much
    // higher or lower as a finger holds it.
    [[nodiscard]] QRectF placedNow(const Drawn &drawn) const;
    [[nodiscard]] QRectF drawnNow(const Drawn &drawn) const;
    [[nodiscard]] bool boardUnder(QPointF at) const;
    [[nodiscard]] bool travelling(const Drawn &drawn) const;
    [[nodiscard]] double asleepShown(const Drawn &drawn) const;
    [[nodiscard]] bool asleepComesIn() const;
    [[nodiscard]] bool inPlace(const Drawn &drawn, const QRectF &frame) const;
    void watch(KWin::EffectWindow *window);
    void frameChanged(KWin::EffectWindow *window);
    // From where it is, to its place: no larger yet, or as large as that.
    void goOn(Drawn &drawn, bool grows);
    // An application may open at the size it remembers, whatever it was
    // asked. It is asked again a few times, then stands at the size it keeps.
    void askAgain();
    void tick();
    // Of a card behind a Stack's front: where it is drawn, with a front in
    // hand; and how much of it shows, none while the front makes room.
    [[nodiscard]] QRectF peekBox(const Drawn &drawn) const;
    // The tops of a Stack's cards in Spread (BoardBars.cpp): how far they are
    // out, and where a card's window is, cut below by the cards in front.
    static void setBar(Drawn &drawn, const std::optional<BoardBar> &bar);
    [[nodiscard]] double barShown(const Drawn &drawn) const;
    struct Barred { QRectF box; QRectF bar; QRectF picture; QRectF seen; double scale = 1.0, shown = 0.0; };
    // Whether the card before it is where it hides all but its top.
    [[nodiscard]] bool barCovered(const Drawn &drawn, const QRectF &box) const;
    [[nodiscard]] std::optional<Barred> barred(const Drawn &drawn, const QRectF &box) const;
    // Whether it is the card a place in Spread shows whole.
    [[nodiscard]] static bool facesUp(const Drawn &drawn) { return drawn.bar && drawn.spread ? drawn.bar->rung == 0 : !drawn.behind; }
    bool paintBarred(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, KWin::EffectWindow *window,
                     int mask, const KWin::Region &deviceRegion, KWin::WindowPaintData &data, const Drawn &drawn, const Barred &card);
    // The mark on a card's top: lit under the pointer, filling as it is held,
    // and offered on each while another card is carried over them.
    struct BarSpot { bool named = false; double filled = 0.0; float up = 1.0F; };
    [[nodiscard]] std::optional<BarSpot> barSpot(const Drawn &drawn, const Barred &card) const;
    void drawSpot(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, const KWin::Region &deviceRegion,
                  const BoardBar &bar, const Barred &card, const BarSpot &spot, double opacity);
    // The pointer resting on a card's top, and the tooltip that names its card.
    std::optional<QPointF> m_pointing;
    QPointer<KWin::EffectWindow> m_pointed;
    QElapsedTimer m_pointedSince, m_tipSince;
    struct Tip { QString of; std::shared_ptr<KWin::GLTexture> texture; QSizeF size; };
    Tip m_tip;
    void notePointed();
    [[nodiscard]] bool barsStir() const;
    void drawTip(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, const KWin::LogicalOutput *screen);
    // What the Context Bar was last told of the card held.
    QString m_heldTold;
    void noteHeld();
    void wireBars();
    // One pulled or turned since it was held.
    bool m_barMoves = false;
    [[nodiscard]] QString heldBarAt() const;
    // The card of the title bar held or under the hand goes into the hand.
    bool takeCard(QPointF from, QPointF at);
    bool rungsTurn(double turned);
    void rungsRest();
    [[nodiscard]] double peekShown(const Drawn &drawn) const;
    void drawIcon(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
                  KWin::EffectWindow *window, const QRectF &box);

    Effect *m_effect;
    KConfigWatcher::Ptr m_watcher;
    // Whether the primary display and a built-in panel may have a Board too
    // ([Board] AnyDisplay).
    bool m_anyDisplay = false;
    bool m_always = true;
    // Display name to whether its switch reads on, and the lasting identity
    // it was switched on under.
    QHash<QString, QString> m_switchedOn;
    QSet<QString> m_onNow;
    // A panel's popup, or a notification: while one has the keys, the plain
    // ones are its own.
    [[nodiscard]] static bool isPopup(const KWin::EffectWindow *window);
    // Whether the keys came to this window as something else let them go,
    // rather than by a person calling it.
    [[nodiscard]] bool handedBack(KWin::EffectWindow *window);
    // The application window last in use, whatever has the keys now, and the
    // popup that has had them since.
    QPointer<KWin::EffectWindow> m_lastUsed;
    // The desktop in use because a person went to it.
    QPointer<KWin::EffectWindow> m_desktopTaken;
    QPointer<KWin::EffectWindow> m_usedBefore;
    QPointer<KWin::EffectWindow> m_popup;
    // A display's row of cards as its rail shows it.
    struct CardRail {
        struct Column { int entry = 0; double x = 0.0; double width = 0.0; QPointer<KWin::EffectWindow> window; };
        QList<Column> columns;
        double screen = 0.0;
        int entries = 0;
        int at = 0;
        bool spread = false;
    };
    [[nodiscard]] CardRail cardRailHere(KWin::LogicalOutput *output) const;
    [[nodiscard]] std::optional<CardRail> cardRail(const QString &output) const;
    [[nodiscard]] QString cardRailState(const QString &output) const;
    bool cardGoTo(const QString &output, int entry, KWin::EffectWindow *window);
    bool cardGoToEntry(const QString &output, const CardRail &rail, int entry);
    bool cardGoToColumn(const QString &output, int column);
    bool cardSlideTo(const QString &output, double offset, bool rest);
    bool cardPage(const QString &output, int direction);
    QElapsedTimer m_railPaged;
    QString m_cardRow;
    bool m_popupHadKeys = false;
    QHash<const KWin::EffectWindow *, Drawn> m_drawn;
    QSet<const KWin::EffectWindow *> m_watched;
    void noteOwnFrame(KWin::EffectWindow *window, bool byHand = false);
    QHash<const KWin::EffectWindow *, OwnSizeRecord> m_ownSizes;
    QElapsedTimer m_ownClock;
    QHash<const KWin::EffectWindow *, std::shared_ptr<KWin::GLTexture>> m_icons;
    QHash<QString, QTimer *> m_settles;
    QTimer m_frames;
    QTimer m_again;
    // The keys came, went, changed height or type into another window: once
    // they rest, the Board under them makes room or takes it back.
    void watchKeys();
    QTimer m_keysRest;
    QMetaObject::Connection m_keysFrame;
    std::unique_ptr<BoardInput> m_input;
    void carryMove(QPointF at);
    void carryEnd(bool commit);
    void carryPage();
    // What the hand names now, the middle of a card it rests on included.
    void carryAim();
    // At which side edge of its display the hand is, and whether views go by there.
    void drawOut();
    [[nodiscard]] int carryEdge() const;
    [[nodiscard]] bool carryPasses() const;
    [[nodiscard]] QRectF carriedBox() const;
    [[nodiscard]] bool carryStirs() const;
    // Over the rest of a Board pulled back (DesktopStageBoardHand.cpp).
    void carryUp();
    void carryRises();
    // The side the row in Spread slides to under the hand, while there is more
    // there; waited for, and then a frame at a time.
    [[nodiscard]] double carryLean() const;
    [[nodiscard]] int carryTurns() const;
    void carrySides();
    bool carrySlides();
    // The row on its way out under a card pulled down, or back in.
    bool carryZooms();
    [[nodiscard]] int carryAgainMs() const;
    // Where the place it left is drawn.
    void homeStands(bool travel);
    [[nodiscard]] QRectF homeNow() const;
    // Held near a side of the display it is drawn smaller, and stays on it.
    // A fine line round it, to tell it from a card of its own colour.
    void drawCarriedEdge(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, const KWin::Region &deviceRegion, const QRectF &box);
    [[nodiscard]] double carryNear() const;
    [[nodiscard]] double carryOver() const;
    [[nodiscard]] bool carryTucks() const;
    bool carryTuck();
    [[nodiscard]] QRectF tucked(const QRectF &box) const;
    void carryParts();
    [[nodiscard]] KWin::LogicalOutput *displayHere() const;
    void wireSpreadInput();
    // A mouse wheel moves a Board one book, pulled back for Spread or not.
    void wheelTurns(QPointF at, int direction);
    // A finger drawn in from the outer gutter takes the Board with it, a
    // view's width at the most, and let go it turns or goes back.
    void turnFollows(QPointF from, double by);
    void turnEnds(int side, double by, double speed);
    struct Turn {
        QString output;
        double offset = 0.0;
        double width = 0.0;
    };
    std::optional<Turn> m_turn;
    // A finger in Spread (BoardSpreadTouch.cpp): a card lifted off the Board
    // by a stroke up or down, and a Board that slides on once let go. Speeds
    // from the hand are pixels per millisecond.
    struct Rise {
        enum class Phase { Held, Returning, Thrown };
        QPointer<KWin::EffectWindow> window;
        double y = 0.0;
        double speed = 0.0;
        // Whether it has a Stack or a neighbour to come away from.
        bool parts = false;
        Phase phase = Phase::Held;
        // Thrown past the display's edge, out of sight while its app closes.
        bool gone = false;
        QElapsedTimer asked, drew;
    };
    struct Coast {
        QString output;
        double speed = 0.0;
        // What it loses a second, to stand still where the Board rests.
        double slowing = 0.0;
    };
    [[nodiscard]] bool riseBegins(QPointF at);
    void riseMoves(double travel);
    void riseEnds(double speed);
    void throwCard(KWin::EffectWindow *window, double speed);
    [[nodiscard]] double risenBy(const KWin::EffectWindow *window) const;
    // A card whose app closed in Spread: held from KWin while it fades where
    // Spread drew it, going on up if it was thrown. Once faded it stays unseen
    // until everything else holding it lets go too.
    struct Leaving {
        std::unique_ptr<KWin::EffectWindowDeletedRef> held;
        // Let go before what holds the window, as a card asleep is held by both.
        Drawn drawn;
        QRectF box;
        double speed = 0.0;
        QElapsedTimer since;
        [[nodiscard]] double shown() const;
        [[nodiscard]] QRectF now() const;
    };
    void leavesSpread(KWin::EffectWindow *window);
    [[nodiscard]] const Leaving *leavingOf(const KWin::EffectWindow *window) const;
    // Lets go of those that have faded; whether any still shows.
    bool leavingStirs();
    std::vector<Leaving> m_leaving;
    void coastFrom(QPointF at, double speed);
    // Whether it was sliding too fast for the touch that stops it to be a tap.
    bool coastStops();
    // Moves them on; whether any still moves.
    bool spreadStirs();
    QList<Rise> m_rises;
    std::optional<Coast> m_coast;
    QElapsedTimer m_stirred;
    // Tells the panels when a display's Spread opened or closed.
    void noteSpread();
    QSet<QString> m_spreadTold;
    // Fingers are pulling the Board back and have not let go.
    bool m_followsSpread = false;
    void startCarry(KWin::EffectWindow *window, QPointF at);
    bool answerSpreadKey(int key, Qt::KeyboardModifiers modifiers, bool repeat);
    [[nodiscard]] bool spreadTakes(QPointF at) const;
    // In Spread any part of a card lifts it onto the place map.
    bool liftInSpread(QPointF at);
    void drawSpread(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
                    const KWin::Region &deviceRegion, KWin::LogicalOutput *screen);
    // Stuck notes on its cards (BoardNotes.cpp).
    [[nodiscard]] QList<NotesCard> notesCards() const;
    [[nodiscard]] KWin::EffectWindow *notesCardWindow(const QUuid &id) const;
    void wireNotes();
    struct NotesStay {
        QList<QPointer<KWin::EffectWindow>> cards;
        QElapsedTimer since;
    };
    QHash<QString, NotesStay> m_notesStay;
    // The card a tap in Spread asked the notes up on.
    QUuid m_notesAsked;
    void keepNotes(const QString &output);
    // Lets go of those standing by now; whether any are still waited for.
    bool notesStir();
    void noteLetGo(QPointF at, bool still);
    void drawNotes(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
                   const KWin::Region &deviceRegion, KWin::LogicalOutput *screen);
    void drawName(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
                  KWin::EffectWindow *window, const QRectF &box);
    struct Name {
        std::shared_ptr<KWin::GLTexture> texture;
        double ratio = 1.0;
    };
    QHash<const KWin::EffectWindow *, Name> m_names;
    // A card makes room at the side a window in hand would take, and takes
    // it back as the hand leaves; a corner passed can have two at once.
    struct Room {
        QPointer<KWin::EffectWindow> card;
        Board::Side side = Board::Side::Right;
        bool wanted = true;
        double from = 0.0;
        QElapsedTimer since;
        // For a column of its own, every card steps aside whole.
        // How far each other card moves, and how much wider and higher it is.
        QHash<const KWin::EffectWindow *, QRectF> steps;
        // Those of before the wheel gave the one in hand another width, left
        // as gradually as they were taken.
        QHash<const KWin::EffectWindow *, QRectF> were;
        QElapsedTimer resteps;
        [[nodiscard]] double given() const;
        [[nodiscard]] QRectF step(const KWin::EffectWindow *window) const;
        [[nodiscard]] bool resizes() const;
    };
    QList<Room> m_rooms;
    void aimRooms(const QString &output, const DesktopStageController::BoardAim &aim, QPointF at = {});
    void makeRooms(const QString &output, const DesktopStageController::BoardAim &aim);
    // The row in Spread parts for a place the hand has rested on.
    bool partsAt(const QString &output, const DesktopStageController::BoardAim &aim, QPointF at);
    struct Opened {
        QPointer<const KWin::EffectWindow> window;
        QPointer<KWin::EffectWindow> card;
        OpenedFrom::Lands lands = OpenedFrom::Lands::AsBefore;
        QElapsedTimer since;
    };
    // Taken once, as the window is placed: in front of the card, or otherwise.
    std::optional<Opened> takeOpenedFrom(const KWin::EffectWindow *window, bool inFront);
    QList<Opened> m_openedFrom;
    std::optional<Beside> m_beside;
    std::unique_ptr<MakesWay> m_makesWay;
    // The marks on the card under the hand (BoardMarks.cpp): which of its five
    // places the one in hand can take, and since when they show.
    struct Marks {
        QString output;
        Board::WindowId on = Board::NoWindow;
        DesktopStageController::BoardAim::Kind kind = DesktopStageController::BoardAim::Kind::None;
        DesktopStageController::BoardOffers offers;
        QElapsedTimer since;
    };
    Marks m_marks;
    void markCard(const QString &output, KWin::EffectWindow *carried, const DesktopStageController::BoardAim &aim, QSizeF need);
    // A window from elsewhere over a Board's Spread: the row parts for it as
    // for one lifted there, until it is gone from the hand or has landed.
    bool guestParts(const QString &output, const DesktopStageController::BoardAim &aim, QPointF at);
    void seeOffGuest();
    QTimer m_guestGone;
    QString m_guestAt;
    DesktopStageController::BoardAim m_guestAim;
    // Of a card drawn at `box`: how far its picture moves off the room, and
    // what is left of it to see. Nothing for one that gives none.
    struct InRoom {
        QPointF shift;
        QRectF seen;
    };
    [[nodiscard]] std::optional<InRoom> inRoom(const KWin::EffectWindow *window, const QRectF &box) const;
    std::unique_ptr<BoardCarry> m_carry;
};
}
