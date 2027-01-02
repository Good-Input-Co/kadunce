/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "OpenedFrom.h"
#include "BentoLayout.h"
#include "BoardCamera.h"
#include "BoardSpread.h"
#include "BoardView.h"
#include "BentoSidePlacement.h"
#include "LoneCardPlace.h"
#include "NaturalSize.h"
#include "OwnSize.h"
#include "BentoProjectionSession.h"
#include "CardOwnership.h"
#include "DeferredCommandGuard.h"
#include "PreparedCarrySource.h"
#include "RestoredMinimization.h"
#include "StackBars.h"
#include "StackScrub.h"

#include <effect/effectwindow.h>

#include <QElapsedTimer>
#include <QHash>
#include <QJsonArray>
#include <QList>
#include <QPointer>
#include <QSet>
#include <QStringList>
#include <QTimer>

#include <vector>
#include <functional>
#include <utility>

namespace KWin
{
class LogicalOutput;
}

namespace Kadunce
{
class BoardStage;
struct BoardDrawn;
enum class BoardStep;

// Cross-stage operations stay explicit. Desktop Stage owns physical monitor
// composition; its host owns tablet admission and product-wide window rules.
class DesktopStageHost
{
public:
    virtual ~DesktopStageHost() = default;

    [[nodiscard]] virtual bool isTabletOutputForDesktopStage(
        const KWin::LogicalOutput *output) const = 0;
    [[nodiscard]] virtual bool allowsDesktopStageOnOutput(
        const KWin::LogicalOutput *output) const = 0;
    [[nodiscard]] virtual bool isManagedWindowForDesktopStage(
        const KWin::EffectWindow *window) const = 0;
    // Where the windows of a display that goes away are sent.
    [[nodiscard]] virtual KWin::LogicalOutput *primaryOutputForDesktopStage() const = 0;
    [[nodiscard]] virtual KWin::LogicalOutput *tabletOutputForDesktopStage()
        const = 0;
    // Whether this display can hold individual cards at all. CARD-LIFECYCLE.md
    // §5 ends Bento into one, so the rule needs the capability rather than the
    // display's hardware identity. CARD-LIFECYCLE.md §11 gives every display
    // its own cards; only with `[Spread] OtherDisplays=windows` does a display
    // other than Spread's keep ordinary windows or per-output Bento instead.
    [[nodiscard]] virtual bool outputCanOwnCards(const KWin::LogicalOutput *) const {
        return false;
    }
    // Whether this display is sized Connected
    // (DisplaySizing.h), so a full layout there gives up the window used
    // longest ago. A host that draws no distinction answers that it is not.
    [[nodiscard]] virtual bool connectedOutputForDesktopStage(const KWin::LogicalOutput *) const {
        return false;
    }
    // CARD-LIFECYCLE.md §11, Every display: a display other than Spread's
    // that holds its own cards. Every window there is a card: those it shows
    // are its layout's panes, and the rest wait in Spread. Its layout keeps its
    // last pane, and a card carried there joins it rather than standing loose.
    // A host that draws no distinction answers that none does.
    [[nodiscard]] virtual bool holdsOwnCardsForDesktopStage(const KWin::LogicalOutput *) const {
        return false;
    }
    // §11, Every display: a layout let go there gives its windows back on
    // that display, whatever display their records name.
    [[nodiscard]] virtual bool releasesOnOwnDisplayForDesktopStage(const KWin::LogicalOutput *) const {
        return false;
    }
    // Whether such a display is sized Solo, so it shows one card at a time.
    [[nodiscard]] virtual bool showsOneCardForDesktopStage(const KWin::LogicalOutput *) const {
        return false;
    }
    // §11, Connected: what this window wants of a layout on `output`, its
    // natural size and its least (NaturalSize.h); none where windows there
    // take what the layout gives them.
    [[nodiscard]] virtual std::optional<NaturalNeed> naturalNeedForDesktopStage(
        const KWin::EffectWindow *, const KWin::LogicalOutput *) const {
        return std::nullopt;
    }
    // §11, Connected: a pane this window holds was resized to `share` of
    // `output`'s work area, which its application keeps from now on.
    virtual void teachNaturalWidthForDesktopStage(const KWin::EffectWindow *, const KWin::LogicalOutput *,
                                                  double) {}
    // When the person last used this window, later uses larger; 0 for never.
    [[nodiscard]] virtual long long lastUsedForDesktopStage(const KWin::EffectWindow *) const {
        return 0;
    }
    [[nodiscard]] virtual KWin::Rect activeTargetForDesktopStage(
        KWin::LogicalOutput *output) const = 0;
    virtual void prepareOutputForDesktopStage(
        KWin::LogicalOutput *output) = 0;
    // The display no longer has a Bento layout. Whatever else owns windows on
    // it can no longer be presenting one behind these panes.
    virtual void retireOutputFromDesktopStage(KWin::LogicalOutput *) {}
    // The per-display Board switch and drawing (BoardStage.h); none in a host without it.
    [[nodiscard]] virtual BoardStage *boardStage() const { return nullptr; }
    virtual QRectF bentoPresentationRect(KWin::EffectWindow *window) const {
        return window && !window->isMinimized() ? QRectF(window->frameGeometry()) : QRectF{};
    }
    virtual void animateBentoLayout(KWin::LogicalOutput *,
        const QList<QPointer<KWin::EffectWindow>> &, const QList<QRectF> &, const QList<QRectF> &) {}
    // A pane gave way to an arrival and became a card hidden behind the
    // layout; `drawn` is where it was drawn on `output` until then.
    virtual void paneYieldedForDesktopStage(KWin::EffectWindow *, KWin::LogicalOutput *, const QRectF &) {}
    // The layout fell to one pane and ended into card ownership; `drawn` is
    // where that pane was drawn on `output` until then.
    virtual void lastPaneLeftLayoutForDesktopStage(KWin::EffectWindow *, KWin::LogicalOutput *,
                                                   const QRectF &) {}
    // The layout's last pane left `output` for another display.
    virtual void layoutLeftForOtherDisplayForDesktopStage(KWin::LogicalOutput *) {}
    // §5: an arrival that made a pane yield has left the layout on `output`,
    // and the card that pane became may take its place again.
    virtual void displacedCardMayReturnForDesktopStage(KWin::EffectWindow *, KWin::LogicalOutput *) {}
    [[nodiscard]] virtual std::optional<NativeMoveSnapshot> activeRestoreForDesktopStage(
        KWin::EffectWindow *) const { return std::nullopt; }
    // CARD-LIFECYCLE.md §5: a displaced pane becomes a nonselected individual
    // card. While the display presents its layout that card is owned and
    // hidden, so it must not arrive through the path that makes a transferred
    // window the Active card. A host that cannot tell the difference may
    // forward this to `admitTransferredWindowToTablet`. Each of these doors
    // names the display whose cards take the window.
    virtual bool admitDisplacedPaneToTablet(
        KWin::EffectWindow *window, KWin::LogicalOutput *output,
        const std::function<bool()> &commitSource, const NativeMoveSnapshot *restore = nullptr) {
        return admitTransferredWindowToTablet(window, output, commitSource, restore);
    }
    // CARD-LIFECYCLE.md §7: the user minimized a pane, so it leaves Bento at
    // once and becomes a sleeping individual card. It is neither presented nor
    // selected, and it is never offered a pane again until the user wakes it.
    // A host whose card ownership cannot hold a sleeping window answers false,
    // and §5 then keeps the window where it is rather than shedding it to
    // nobody.
    virtual bool admitSleepingPaneToTablet(
        KWin::EffectWindow *, KWin::LogicalOutput *, const std::function<bool()> &,
        const NativeMoveSnapshot * = nullptr) {
        return false;
    }
    // `restore` is the record the window had while a Bento session still held
    // it. CARD-LIFECYCLE.md §5 keeps that record so release still returns the
    // window where it began, and after the session has published its shortened
    // plan the host can no longer find it for itself.
    virtual bool admitTransferredWindowToTablet(
        KWin::EffectWindow *window, KWin::LogicalOutput *output,
        const std::function<bool()> &commitSource, const NativeMoveSnapshot *restore = nullptr) = 0;
};

class DesktopStageController final
{
public:
    struct BoardAim;
    explicit DesktopStageController(DesktopStageHost *host);
    [[nodiscard]] std::optional<PreparedCarrySource> prepareNativeCarrySource(KWin::EffectWindow *window) const;
    [[nodiscard]] bool nativeCarrySourceValid(const PreparedCarrySource &source) const;
    [[nodiscard]] QString nativeCarryRefusal(KWin::EffectWindow *window) const;
    // What changed since `source` was prepared, for a carry that lost it.
    [[nodiscard]] QString nativeCarrySourceChange(const PreparedCarrySource &source) const;

    [[nodiscard]] bool hasActiveSession() const;
    [[nodiscard]] bool ownsWindow(KWin::EffectWindow *window) const;
    // A session's visible pane combination, which CARD-LIFECYCLE.md §5 makes
    // everything it owns awake. The two differ only where §5 could not shed a
    // §7 sleeping window, which is a display with no card owner to shed it to.
    [[nodiscard]] bool managesWindow(KWin::EffectWindow *window) const;
    // The display whose layout holds `window` as a pane; empty when none does.
    // It is the layout's record, so it is right while KWin still moves the
    // window there.
    [[nodiscard]] QString outputHoldingPane(const KWin::EffectWindow *window) const;
    // A pane KWin sent to another display some other way than a drag, such as
    // its window-to-screen shortcut, leaves its layout as a dragged one does.
    // False when `window` is no pane of another display's layout.
    bool handoffPaneToOutput(KWin::EffectWindow *window, KWin::LogicalOutput *destination);
    // A pane drawn smaller than its place, as a window still kept within the
    // bounds of the display it came from is, is asked for its place again.
    bool replacePaneShortOfPlace(KWin::EffectWindow *window);
    [[nodiscard]] bool hasSessionOnOutput(const QString &outputName) const;
    // A layout on the display whose panes have taken their places, as
    // Spread needs before it can hold the layout.
    [[nodiscard]] bool hasSettledSessionOnOutput(const QString &outputName) const;
    // Between a layout's panes, inside the box they fill together: the gutter a
    // press there must not reach whatever window lies behind the layout.
    [[nodiscard]] bool inPaneGutter(QPointF position) const;
    // CARD-LIFECYCLE.md §11, Connected: the display's layout was placed by a
    // side snap, so it keeps its places and can leave room open. Columns a
    // pair began (BentoColumns.h) leave none.
    [[nodiscard]] bool presentsPlacedLayoutOn(const QString &outputName) const;
    // The room a card arriving would fill in that layout on `output`, in
    // pixels, where the desktop shows; none when it leaves none.
    [[nodiscard]] std::optional<QRectF> openRoomOn(KWin::LogicalOutput *output) const;
    void restoreAllSessions();
    // Every layout placed again where it stands, as after the space between
    // panes changes. A layout being placed, or a pane in a person's hands,
    // waits for its own next placement.
    void relayAllSessions();
    // Each layout laid out in room the panels have since changed is laid
    // out again in the room there is now.
    void followWorkArea();
    // §11, Every display: a display holding its own cards begins its layout
    // with every window there, `preferred` shown first. False when it already
    // has one or has nothing to show.
    bool holdOutput(KWin::LogicalOutput *output, KWin::EffectWindow *preferred = nullptr);
    // The panes a display shows, in layout order; empty with no layout there.
    [[nodiscard]] QList<QPointer<KWin::EffectWindow>> panesOn(const QString &outputName) const;
    // Their shapes in the same order, in shares of the room the display
    // gives panes; empty with no layout there.
    [[nodiscard]] std::vector<BentoRect> paneShapesOn(const QString &outputName) const;
    // Saved layouts (docs/REQUESTS.md § Arranging): the panes a display shows
    // take the shapes kept for them, `shapes` in the order of `windows`, as
    // a divider let go leaves them. Only when the display shows exactly
    // those windows as panes and each shape leaves its window its minimum
    // size; otherwise nothing moves and `false` says so in the log.
    bool standPanesAt(KWin::LogicalOutput *output, const QList<KWin::EffectWindow *> &windows,
        const std::vector<BentoRect> &shapes);
    // The same of a whole Board (DesktopStageBoardSaved.cpp), read from the
    // Board itself: each place left to right, the front of a Stack first, the
    // run of books it is in, and where it stands in shares of the room its
    // display gives, those out of view beyond it.
    struct BoardSavedPlace {
        QList<KWin::EffectWindow *> windows;
        int run = -1;
        BentoRect shape;
        [[nodiscard]] bool inView() const { return shape.x > -.01 && shape.x + shape.width < 1.01; }
    };
    [[nodiscard]] QList<BoardSavedPlace> boardSaved(const QString &key) const;
    // Stands windows a Board holds as they were kept, whatever else is there
    // after them as it stood. One kept with no shape stands after the rest.
    bool boardStandAs(const QString &key, const QList<BoardSavedPlace> &places);
    // Its Spread is open or a card of it is in the hand: it is stood once that is over.
    [[nodiscard]] bool boardBusy(const QString &key) const;
    // §5: a layout down to one pane ends into card ownership where its display
    // holds Spread, as after Spread moves onto a display that showed one card.
    void endLonePanes();
    // Synchronous ownership transfer; no restoration or placement on success.
    bool transferTabletSessionToSpread(KWin::LogicalOutput *output,
        const std::function<bool(const BentoProjectionSession &,
                                 const std::function<bool()> &)> &accept);
    bool resumeProjectedSession(const BentoProjectionSession &projection,
        const std::function<bool()> &commitSource,
        const std::function<void()> &releaseSource);
    // CARD-LIFECYCLE.md §5 and §10: the carried pane leaves Bento for card
    // ownership in one published step, and §5's one-remaining-pane rule then
    // ends a layout with nothing left to compose. `sourceValid` is the carry's
    // own last refusal; a false answer publishes nothing. `waitBehind` keeps
    // the pane a hidden card behind a layout that outlasts it (§8: nothing is
    // shown on top of live panes); otherwise it is presented.
    bool extractPaneToCards(KWin::EffectWindow *window,
        const std::function<bool()> &sourceValid, bool waitBehind = false);
    // §11, Every display: a pane of a display holding its own cards taken out
    // of what it shows waits in Spread, still that display's card.
    bool yieldPaneToSpread(KWin::EffectWindow *window);
    void stopPendingSettle();
    void cancelRestoredMinimizations();

    // Read-only §14 observation. Reduces each live session to the identities
    // that decide ownership; it never exposes or mutates session state.
    [[nodiscard]] std::vector<BentoOwnershipView> ownershipView() const;

    [[nodiscard]] QStringList outputStageState() const;
    bool toggleOnOutput(const QString &outputName);
    // `both`: the middle grab where a line between rows meets a line between
    // columns, moving both together; `index` is a pane whose right edge is the
    // column line, `rowIndex` one whose bottom is the row line, `wholeRow`
    // whether four panes meet so the row line runs on both sides, and `pill`
    // its round plate.
    struct GrabRail { QString output; int index; bool vertical; QRectF pill; QRectF hitArea;
        bool both = false; int rowIndex = -1; bool wholeRow = false; bool alone = false; };
    QList<GrabRail> grabRails() const;
    // The middle grab's round plate, and how near a line between rows comes to
    // one in another column to stand level with it, in logical pixels.
    static constexpr double MiddleGrabRadius = 18.0;
    static constexpr double RowSnapReach = 16.0;
    // Why the layout on `output` draws no dividers, for the workspace
    // context; empty when nothing withholds them.
    [[nodiscard]] QString dividersWithheld(KWin::LogicalOutput *output) const;
    bool beginRail(QPointF position);
    void updateRail(QPointF position);
    void finishRail(bool commit);
    // Clicked, a divider stays as it is; the room beside a window that fills
    // its view turns the view.
    void clickRail();
    // Two full-height panes side by side on `outputName`: `window` takes
    // `share` of the width, the other the rest, as a divider moved there would.
    bool setPaneShare(const QString &outputName, KWin::EffectWindow *window, double share);
    // The share of the width `window`'s pane has in its layout there.
    [[nodiscard]] std::optional<double> paneShare(const QString &outputName, KWin::EffectWindow *window) const;
    // The pane's share while its layout stands at widths the person gave it.
    [[nodiscard]] std::optional<double> givenPaneShare(const QString &outputName, KWin::EffectWindow *window) const;
    QList<QRectF> railPreview(const QString &output) const;
    // What a held divider draws on `output` beside its preview: each line's
    // pill, and the middle grab's plus on its round plate, plates first.
    struct RailMark { QRectF box; float radius; float fill; };
    QList<RailMark> railMarks(const QString &output) const;
    bool handoffLeadToOutput(const QString &sourceName,
                             const QString &destinationName);

    // Returns true when an existing session grew to show the new window as a
    // pane. False leaves it for card ownership; nothing is ever parked.
    bool handleWindowAdded(KWin::EffectWindow *window);
    void handleWindowClosed(KWin::EffectWindow *window);
    // The window left this stage's virtual desktop by other means. Its layout
    // lets it go back to where it stood before the layout, as §13 would, and
    // reflows or ends as for a closed pane.
    void releaseWindow(KWin::EffectWindow *window);
    void handleWindowMinimizedChanged(KWin::EffectWindow *window);
    void handleScreenRemoved(KWin::LogicalOutput *output);
    void handleScreenAdded(KWin::LogicalOutput *output) { m_retiredOutputs.removeAll(output); }
    void handleWindowMoveResizeStarted(KWin::EffectWindow *window);
    void handleWindowMoveResizeStepped(KWin::EffectWindow *window,
                                       const KWin::RectF &geometry);
    void handleWindowMoveResizeFinished(KWin::EffectWindow *window);
    // §5, a pane that fills the screen: each change of a pane's size or of
    // how it fills the screen is noted, and in the moment after it starts or
    // stops filling it, or is first placed, it is held to the work area or to
    // its pane (OwnSize.h), so an application that asks again for the size it
    // had a moment before, as RuneLite does, covers no pane beside it.
    void keepPaneInPlace(KWin::EffectWindow *window);

    // Card Stage has already committed removal before asking Desktop Stage to
    // accept this physical client. False means leave it as an ordinary window.
    [[nodiscard]] bool admitCardWindow(KWin::EffectWindow *window,
                                       KWin::LogicalOutput *output,
                                       const KWin::RectF &geometry);
    // CARD-LIFECYCLE.md §8: a card the user calls forward on a display that is
    // presenting its layout joins that layout. `commitSource` is card
    // ownership giving the card up, and it is asked only after this session has
    // proved on a value copy that it can show the card. With `growOnly` a full
    // layout refuses the card rather than give it another pane's slot; without
    // `takesFocus` the window in use stays in use.
    // With `ownPlace`, a card a pane's arrival pushed out takes its own slot
    // back while that arrival stands there; only a card woken from the dock asks.
    // CARD-LIFECYCLE.md §5: a display sized Solo showing a full pair keeps
    // both panes; what opens or is called there becomes a card of its own.
    [[nodiscard]] bool keepsFullPair(const KWin::LogicalOutput *output) const;
    [[nodiscard]] bool admitCardToLiveBento(KWin::EffectWindow *window,
        const std::function<bool()> &commitSource, bool growOnly = false, bool takesFocus = true,
        bool ownPlace = false);
    // CARD-LIFECYCLE.md §11, Connected: a Stack fills one pane, and stepping
    // it puts the next card in that pane's slot. Nothing else moves; the pane
    // leaving becomes a card through the same path as any yielded pane; a
    // closing pane only gives up its slot, so its Stack stays in the layout.
    [[nodiscard]] bool replacePaneWithCard(KWin::EffectWindow *pane, KWin::EffectWindow *card,
                                           const std::function<bool()> &commitSource,
                                           bool closing = false);
    // §11, Connected: a pane let go on another pane joins that pane's Stack in
    // front. It takes the other's slot, and the other becomes a card behind
    // it. The slot it left goes to `next`, the next card of its own Stack,
    // whom `commitSource` gives up; with none, its room is given up as a
    // closing pane's is.
    [[nodiscard]] bool stackPaneOnto(KWin::EffectWindow *pane, KWin::EffectWindow *onto,
                                     KWin::EffectWindow *next,
                                     const std::function<bool()> &commitSource);
    // The pane of `output`'s layout under `position`, other than `except`.
    // The panes the layout on `output` shows, in its order.
    [[nodiscard]] QList<KWin::EffectWindow *> panesOn(const KWin::LogicalOutput *output) const;
    [[nodiscard]] KWin::EffectWindow *paneAt(const KWin::LogicalOutput *output, QPointF position,
                                             const KWin::EffectWindow *except = nullptr) const;

    enum class CardDropIntent { OpenSpace, ActivateBento, NativeDesktop };
    // Opaque receiver reservation. Copies share consumption: a preview cannot
    // be replayed, including when source commitment is rejected.
    class PreparedDrop {
    public:
        std::optional<BentoSidePlacement> sidePlacement() const { return side; }
        KWin::EffectWindow *namedPartner() const { return pairPartner.data(); }
        KWin::EffectWindow *card() const { return window.data(); }
        KWin::LogicalOutput *destinationOutput() const { return output.data(); }
        bool detachesToDesktop() const { return intent == CardDropIntent::NativeDesktop && leavingBento; }
        bool showsPlacementOutline() const { return intent != CardDropIntent::NativeDesktop || leavingBento; }
        bool placesAlone() const { return alone; }
    private:
        friend class DesktopStageController;
        QPointer<KWin::EffectWindow> window;
        QPointer<KWin::LogicalOutput> output;
        KWin::RectF geometry;
        KWin::Rect outputGeometry;
        KWin::Rect area;
        quint64 generation = 0;
        std::weak_ptr<const int> owner;
        std::shared_ptr<bool> consumed = std::make_shared<bool>(false);
        CardDropIntent intent = CardDropIntent::OpenSpace;
        std::optional<BentoSidePlacement> side;
        bool hadSession = false;
        bool leavingBento = false;
        // §11, Connected: the card is placed at its side alone, with nothing
        // else on the display an input to the solve.
        bool alone = false;
        QPointer<KWin::EffectWindow> localTarget;
        // §11, Connected: the wheel turned while the pane was held away from
        // the edges gives its column this share of the width, in its place.
        std::optional<double> columnShare;
        // CARD-LIFECYCLE.md §3: a side snap that pairs names the one card it
        // pairs with, so solving, preview and revalidation all see exactly two
        // windows instead of everything the display happens to own.
        QPointer<KWin::EffectWindow> pairPartner;
        QList<QPointer<KWin::EffectWindow>> residents;
        QList<QSizeF> minimumSizes;
        QList<KWin::RectF> sourceGeometries;
    };
    [[nodiscard]] std::optional<PreparedDrop> prepareCardDrop(
        KWin::EffectWindow *window, KWin::LogicalOutput *output,
        const KWin::RectF &geometry, CardDropIntent intent = CardDropIntent::OpenSpace,
        std::optional<BentoSidePlacement> side = {},
        KWin::EffectWindow *pairPartner = nullptr, bool alone = false) const;
    [[nodiscard]] bool cardDropValid(const PreparedDrop &drop) const;
    [[nodiscard]] std::optional<PreparedDrop> prepareLocalCardDrop(
        KWin::EffectWindow *window, KWin::LogicalOutput *output,
        const KWin::RectF &geometry, QPointF contact,
        std::optional<double> columnShare = std::nullopt) const;
    // Whether the layout on `output` stands in placed columns holding `window`,
    // so the wheel can set its column's width in place.
    [[nodiscard]] bool holdsInPlacedColumns(const KWin::LogicalOutput *output,
                                            const KWin::EffectWindow *window) const;
    // Read-only layout solve: no placement, source removal or application token.
    // With `plan`, also where each other pane of that layout would stand.
    [[nodiscard]] std::optional<KWin::RectF> cardDropPreview(const PreparedDrop &drop,
        QList<QPair<QPointer<KWin::EffectWindow>, KWin::RectF>> *plan = nullptr);
    // §3: Bento begins by pairing the carried window with the Active card. The
    // source gives both up in `commitSource`, after the pair layout is proven
    // and before it is published.
    bool activatePreparedTabletDrop(const PreparedDrop &drop,
        const NativeMoveSnapshot *restore,
        const std::function<bool()> &commitSource);
    bool transferNativeCarryToDesktop(const PreparedCarrySource &source,
                                     const PreparedDrop &drop);
    bool transferPreparedCard(const PreparedDrop &drop,
        const std::function<bool()> &commitSource,
        const std::function<void()> &releaseSource);
    // Two panes of one display's layout trade places, as one let go on the
    // other at once does.
    bool swapPanes(KWin::EffectWindow *window, KWin::EffectWindow *other);
    // CARD-LIFECYCLE.md §11, Connected: a pane already in its display's
    // layout is placed by `side` as a side snap would place it.
    bool placePaneBySide(KWin::EffectWindow *window, KWin::LogicalOutput *output,
                         BentoSidePlacement side);
    // §11, Connected: the place of `window` where it stands alone in its
    // display's layout, and the place the keys or the wheel ask for it.
    [[nodiscard]] std::optional<BentoRect> aloneRectOf(KWin::EffectWindow *window) const;
    bool placeAloneAt(KWin::EffectWindow *window, BentoRect wanted, const char *how);
    // ActivateBento is an explicit, already-validated placement request, not
    // inferred from coordinates. Input/preview adoption is a separate boundary.
    // Synchronous callbacks only: commitSource mutates only source model state;
    // releaseSource runs native/visual cleanup after both owners are published.
    bool transferCardWindow(KWin::EffectWindow *window, KWin::LogicalOutput *output,
                           const KWin::RectF &geometry, const std::function<bool()> &commitSource,
                           const std::function<void()> &releaseSource,
                           CardDropIntent intent = CardDropIntent::OpenSpace,
                           const NativeMoveSnapshot *restore = nullptr,
                           std::optional<BentoSidePlacement> side = {});

private:
    // A layout's restore record: the place, and how the window sleeps.
    struct RestoreSnapshot : WindowPlace {
        QPointer<KWin::EffectWindow> window;
        bool valid = false;
        bool userMinimized = false;
        // Minimized by Kadunce because a layout on a display that cannot own
        // cards had no room for it. It waits in the dock, owned, and comes back
        // as an arrival; release gives it back unminimized.
        bool parked = false;
    };

    struct Session {
        QPointer<KWin::EffectWindow> sideWindow;
        std::optional<BentoSidePlacement> side;
        QString outputName;
        QList<QPointer<KWin::EffectWindow>> windows;
        QList<RestoreSnapshot> snapshots;
        std::vector<BentoRect> rects;
        bool applying = false;
        bool participationDirty = false;
        // One window snapped to a side of a display without cards takes half
        // of it, until a second window joins (DECISIONS.md § A display without
        // cards organizes everything it shows).
        bool lone = false;
        // CARD-LIFECYCLE.md §11, Connected: the columns side snaps placed. A
        // pane leaving opens its room, an arrival fills open room, and one
        // with no room to fill lays the whole layout out again.
        std::optional<BentoPlacedColumns> placed;
        // The panes as a split the person gave left them (setPaneShare); a
        // flow reading columns from panes still standing so keeps those widths.
        std::vector<BentoRect> givenRects;
        // §11, Connected: the card a side snap placed last, and the side it
        // was snapped to. It outlasts the snap: a full layout never gives it
        // up to an arrival, and laid out again past minimum sizes it keeps
        // that side. A Stack stepping in its pane keeps both; it is forgotten
        // once nothing stands in that place.
        QPointer<KWin::EffectWindow> snappedWindow;
        std::optional<BentoSidePlacement> snappedSide;
        // This plan places its one window at `side` alone.
        bool placeAlone = false;
        // §11, Connected: the place of the card standing alone, width and
        // height, as the person last gave it (LoneCardPlace.h). It stands
        // as given while that card stands alone, whatever its columns say.
        QPointer<KWin::EffectWindow> aloneWindow;
        std::optional<BentoRect> aloneRect;
        // The room the panes were last laid out in, so a panel taking or
        // giving room after them lays them out again (followWorkArea).
        std::optional<KWin::Rect> laidArea;
        quint64 applicationToken = 0;
    };
    // Each pane's rectangle as it stands now.
    [[nodiscard]] std::vector<BentoPixelRect> sessionPixels(const Session &session,
                                                            const KWin::Rect &area) const;
    struct RailDrag {
        GrabRail rail;
        Session original;
        Session preview;
        quint64 generation;
        KWin::Rect area;
        QPointF contact;
    };
    std::optional<RailDrag> m_railDrag;
    // Displays whose layout a departure asked to end while a pane was moved
    // or a divider held; settleAfterInteraction asks again.
    QSet<QString> m_heldDepartures;
    bool m_railRevealed = false;
    bool railValid() const;

    // `unadopted` reports the display's own windows a first layout cannot show.
    // They are still Native, so nothing is taken from them; CARD-LIFECYCLE.md §5
    // has the caller give them to card ownership once the layout is published.
    // A preview passes nullptr and ignores them.
    [[nodiscard]] std::optional<Session> prepareCardAdmission(
        KWin::EffectWindow *window, KWin::LogicalOutput *output,
        const KWin::RectF &geometry, const NativeMoveSnapshot *restore = nullptr,
        std::optional<BentoSidePlacement> side = {},
        KWin::EffectWindow *pairPartner = nullptr,
        QList<QPointer<KWin::EffectWindow>> *unadopted = nullptr, bool alone = false);
    [[nodiscard]] std::optional<Session> prepareLocalPlacement(const PreparedDrop &drop) const;
    // CARD-LIFECYCLE.md §5: the windows a published plan no longer names, with
    // the records this session still holds for them. Captured before the plan
    // is published and handed over after it, so a gesture that fails changes
    // nothing and a gesture that commits never loses a record.
    struct PendingEviction {
        QPointer<KWin::EffectWindow> window;
        NativeMoveSnapshot record;
        QString sourceKey;
        RestoreSnapshot snapshot;
        // The window the plan admitted in its place, when one did.
        QPointer<KWin::EffectWindow> arrival;
    };
    [[nodiscard]] QList<PendingEviction> captureEvictions(
        const Session &live, const Session &published,
        KWin::EffectWindow *arrival = nullptr) const;
    void publishEvictions(const QList<PendingEviction> &pending);
    // §5: a pane an arrival made yield waits behind the layout as a card, and
    // comes back to the layout when that arrival leaves it, if it still waits
    // there and the layout has room for it.
    struct Displacement {
        QString outputName;
        QPointer<KWin::EffectWindow> arrival;
        QPointer<KWin::EffectWindow> yielded;
    };
    QList<Displacement> m_displaced;
    // A pane put to sleep, and the place it left: beside `by`, at `place`.
    // Called back into that layout, it takes that place again.
    struct SleptPlace {
        QString outputName;
        QPointer<KWin::EffectWindow> window;
        QPointer<KWin::EffectWindow> by;
        PanePlace place = PanePlace::Left;
        // The layout's plan as it slept, and the panes awake then: woken while
        // the same panes are awake, the layout stands as it did.
        std::optional<BentoPlacedColumns> plan;
        QList<QPointer<KWin::EffectWindow>> awake;
    };
    QList<SleptPlace> m_sleptPlaces;
    void noteSleptPlace(const QString &key, KWin::EffectWindow *window);
    void returnDisplacedCards(const QString &key);
    // §5: a window leaves for the display that can hold it as a card. Where
    // none can, nothing leaves and the layout keeps the combination it has.
    [[nodiscard]] bool canPlaceEvictedCard() const;
    // DECISIONS.md § A display without cards organizes everything it shows: a
    // layout there sends what it has no room for to the dock, never to another
    // display and never loose beside it.
    [[nodiscard]] bool parksOverflow(const QString &key) const;
    void parkWindow(const QString &key, KWin::EffectWindow *window,
                    const RestoreSnapshot *record = nullptr);
    void minimizeParked(const QString &key);
    // Asks the layout again for every window the dock holds and shows those it
    // now has room for. The caller publishes the result.
    bool wakeParked(const QString &key);
    bool admitArrival(Session *session, KWin::EffectWindow *window,
                      const RestoreSnapshot &snapshot);
    // CARD-LIFECYCLE.md §8: a layout that cannot grow gives the arrival one
    // slot. The slot is the smallest whose pixel size satisfies the arrival's
    // minimum, so a window that only fits the wide pane takes the wide pane;
    // `nullopt` when no slot does, which is the arrival §8 answers with a card
    // instead. §11, Connected: the fitting slot used longest ago, never the
    // snapped card's.
    [[nodiscard]] std::optional<int> slotForArrival(const Session &session,
                                                    KWin::EffectWindow *arrival) const;
    // §11, Connected: an arrival no pane fits still joins where the whole
    // layout, laid out again, can hold it. The panes used longest ago leave
    // for Spread one at a time, never the snapped card, until that layout
    // shows the arrival and every pane left; only those leave. Solved on
    // `candidate`, a value copy of the live session, which gains the arrival.
    // False changes nothing: no such layout exists, and §8 makes the arrival
    // a card.
    [[nodiscard]] bool autoFillYielding(Session &candidate, const RestoreSnapshot &arrival) const;
    // The pane cap every solve on `output` reads (BentoLayout.h): its
    // sizing's, Connected or Solo, where it plays cards; none for a display
    // without cards, whose work area decides.
    [[nodiscard]] std::optional<int> paneCap(const KWin::LogicalOutput *output) const;
    // Put the arrival in that slot on a value copy. The layout keeps its shape
    // and every other pane keeps its place, so exactly one window changes and
    // the panes the user did not touch do not move.
    [[nodiscard]] bool takeSlotAtCap(Session &candidate, int slot,
                                     const RestoreSnapshot &arrival) const;
    // §5: shorten a value copy by what one solve cannot show, so the layout
    // asked for is one it can show in full. Nothing is published and no owner
    // moves. False is §5's no-card-display case: the caller keeps what it had.
    [[nodiscard]] bool shortenToShowable(Session &session, const RestoreSnapshot &arrival,
        std::optional<BentoSidePlacement> side, KWin::EffectWindow *sideWindow) const;
    // §7: a minimize or wake changes what a layout owns awake, so it re-solves
    // before publishing. Settled by whoever observed it, because it can owe an
    // eviction and applySession is already committed to placing panes.
    void settleParticipation(const QString &key);
    // §5 and §7 wait while a pane is moved or a divider held. Once that ends,
    // what happened meanwhile is settled: a pane minimized then leaves as a
    // sleeping card, and a layout left with one pane ends. True when the
    // layout on that display ended, so nothing is left to publish.
    [[nodiscard]] bool settleAfterInteraction(const QString &key);

    [[nodiscard]] QString outputKey(const KWin::LogicalOutput *output) const;
    [[nodiscard]] KWin::LogicalOutput *outputForKey(const QString &key) const;
    [[nodiscard]] KWin::Rect stageArea(KWin::LogicalOutput *output) const;
    [[nodiscard]] KWin::Rect workspaceArea(KWin::LogicalOutput *output) const;
    [[nodiscard]] Session *sessionForOutput(KWin::LogicalOutput *output);
    [[nodiscard]] const Session *sessionForOutput(
        const KWin::LogicalOutput *output) const;
    [[nodiscard]] QList<QPointer<KWin::EffectWindow>> collectWindows(
        KWin::LogicalOutput *output, KWin::EffectWindow *preferred) const;
    [[nodiscard]] RestoreSnapshot makeSnapshot(
        KWin::EffectWindow *window) const;
    bool activate(KWin::LogicalOutput *output,
                  KWin::EffectWindow *preferred = nullptr,
                  std::optional<BentoSidePlacement> side = {});
    void restoreSession(const QString &key, bool outputRemoving = false);
    // A place moved and shrunk into the room panels leave on output.
    [[nodiscard]] static KWin::RectF fittedIntoWorkArea(const KWin::RectF &geometry,
        KWin::LogicalOutput *output);
    // Where a window is given back on `target`: on the display its place was
    // taken on, that place, fitted clear of panels when it is its own; on any
    // other, carried there as a card's is (ReleasePlace.h), never pinned to
    // an edge.
    [[nodiscard]] static KWin::RectF givenBackPlace(const RestoreSnapshot &snapshot,
        KWin::LogicalOutput *target, bool ownDisplay);
public:
    // Where the last display to go away had its layout's window given back,
    // which KWin's own evacuation can overwrite before a card is made of it.
    [[nodiscard]] std::optional<KWin::RectF> placeGivenBack(const KWin::EffectWindow *window) const
    {
        for (const auto &[given, place] : m_givenBack)
            if (given && given == window) return place;
        return std::nullopt;
    }
private:
    QList<std::pair<QPointer<KWin::EffectWindow>, KWin::RectF>> m_givenBack;
    // A window given back that was minimized before its layout is minimized
    // again: now, when KWin already holds its restored state, which returns
    // true, else once KWin does.
    bool reminimizeRestored(KWin::Window *client, const RestoreSnapshot &snapshot);
    // Activating, the keys go to `focus` where the layout shows it, else to
    // its first pane.
    // §11, Connected: each pane a divider or an edge resized keeps that width
    // for its application, beside `before`, the places the panes stood.
    void teachResizedPanes(const Session &session, const std::vector<BentoRect> &before);
    bool resizeAloneByEdge(Session &session, KWin::EffectWindow *window); bool resizeAlone(Session &session, KWin::EffectWindow *window, double width, bool dividerOnLeft);
    // The one door for a card standing alone: `wanted`, kept to its minimum
    // and the display, becomes its place (LoneCardPlace.h).
    bool setAloneRect(Session &session, KWin::EffectWindow *window, BentoRect wanted) const;
    bool applySession(Session &session, bool activateLead, KWin::EffectWindow *focus = nullptr);
    void scheduleSettle();
    void settleSessions();
    // CARD-LIFECYCLE.md §5: a pane that will not fit the rect it was given is
    // a window the layout cannot show, so it leaves for card ownership and the
    // layout keeps the panes that did settle. §13 keeps the native desktop for
    // release and disable, so no settle returns a session to Plasma.
    void shedUnsettledPanes(const QString &key);
    // Every pane stands on its rect, or with `shortOfPlace` within it.
    bool sessionGeometryMatches(const Session &session, bool shortOfPlace = false) const;
    void removeWindow(KWin::EffectWindow *window, bool restoreSnapshot);
    bool handoffWindowToOutput(KWin::EffectWindow *window,
                               KWin::LogicalOutput *destination,
                               const KWin::RectF &destinationGeometry,
                               CardDropIntent intent = CardDropIntent::OpenSpace,
                               std::optional<BentoSidePlacement> side = {});
    // A solve reports what it cannot show; it never moves an owner. CARD-LIFECYCLE.md
    // §5 gives such a window to card ownership, which is a cross-stage transaction
    // and therefore the publisher's work, not the solve's. A preview passes nullptr.
    bool reflowSession(Session &session,
                       KWin::EffectWindow *preferred = nullptr, bool requirePreferred = false,
                       bool invalidateApplication = true,
                       QList<QPointer<KWin::EffectWindow>> *evicted = nullptr);
    bool planSession(Session &session, KWin::EffectWindow *preferred,
                     bool requirePreferred,
                     QList<QPointer<KWin::EffectWindow>> *evicted = nullptr) const;
    // Which door card ownership opens for an evicted window.
    enum class EvictedAs { AwakeCard, SleepingCard, HomedCard };
    // CARD-LIFECYCLE.md §5: a window the layout cannot show becomes an awake
    // individual card on the display that can hold one. That is the same
    // destination-first transfer a deliberate carry makes, so it is the
    // publisher's work and never the solve's. A refusal changes nothing: §5
    // keeps the combination rather than shedding a window with no owner to
    // become, which is the case with no card-owning display attached.
    // `destination` is the only difference between §5's awake remainder and
    // §7's minimized pane, so the transfer itself is written once.
    bool evictToTablet(const QString &sourceKey, KWin::EffectWindow *window,
                       const std::function<bool()> &sourceValid = {},
                       EvictedAs destination = EvictedAs::AwakeCard);
    // CARD-LIFECYCLE.md §5: Bento ends at one visible pane, and that pane
    // becomes an individual card rather than an ordinary desktop window. Call
    // it after a shortening has published, never inside one: ending is itself
    // a cross-stage transfer. A display that cannot own cards has nowhere for
    // the pane to go, so its session keeps the combination it has.
    void endLayoutIntoCardOwnership(const QString &key);
    void retireEmptiedLayout(const QString &key);
    // Whether a layout holding `session` ends into card ownership, as above,
    // or goes on presenting what it holds: a display holding its own cards and
    // a placed card's room keep a layout of one, and a sleeping pane keeps it.
    [[nodiscard]] bool layoutEndsIntoCards(const Session &session) const;
    // CARD-LIFECYCLE.md §5: a layout shows its whole combination or it is not
    // that layout. `probe` is the value the caller is about to ask for,
    // including any arrival it is adding; one solve names what that value
    // cannot show, and each of those windows leaves for card ownership while
    // this session still holds its record. Nothing is published here.
    bool shedUnshowable(const QString &key, Session probe,
                        KWin::EffectWindow *preferred, bool requirePreferred);
    // `wholeLine` false moves a line between rows only in the pane's own
    // column; a line between columns always moves whole.
    void adjustRail(Session &session, KWin::EffectWindow *window,
                    const KWin::RectF &start, const KWin::RectF &finish, bool wholeLine = true);

    DesktopStageHost *m_host;
    std::shared_ptr<const int> m_carrySourceIdentity = std::make_shared<const int>(0);
    // The last answer a carry preview onto a display without cards logged, so
    // a drag reports each change of answer once rather than every frame.
    QString m_lastOverflowPreview;
    DeferredCommandGuard m_applicationGuard;
    bool m_restoring = false;
    bool m_parking = false;
    std::vector<std::unique_ptr<RestoredMinimization>> m_restoredMinimizations;
    QList<QPointer<KWin::LogicalOutput>> m_retiredOutputs;
    QTimer m_settleTimer;
    bool m_settleDue = false;
    // The placement each output has already been given a second grace for. A
    // client that moves itself inside the grace reads as unsettled, so every
    // placement is asked for once more before the layout answers for it.
    QHash<QString, quint64> m_settleRetries; QHash<const KWin::EffectWindow *, QElapsedTimer> m_refusingPanes; // larger than its place since
    QHash<QString, Session> m_sessions;
    QPointer<KWin::EffectWindow> m_interactionWindow;
    KWin::RectF m_interactionStart;
    QString m_interactionOutput;
    QString m_pendingDropOutput;
    bool m_interactionResize = false;
    // keepPaneInPlace: how each pane was last seen to fill the screen, and
    // which are about to be looked at.
    QHash<const KWin::EffectWindow *, PaneHoldRecord> m_paneHolds;
    QSet<const KWin::EffectWindow *> m_paneLooks;
    void settlePaneInPlace(const QPointer<KWin::EffectWindow> &window);
    QElapsedTimer m_paneClock;

public:
    // The Board (DesktopStageBoard.cpp): on a display whose switch is on,
    // windows take places on a Board instead of Bento's layouts.
    bool boardStep(BoardStep step, QPointF at);
    void boardSwitched(const QString &outputName, bool on);
    // Windows the display holds some other way take places on its Board, in
    // the order given, each `release`d by its owner first. Returns how many.
    int boardGather(const QString &outputName, const QList<KWin::EffectWindow *> &windows, KWin::EffectWindow *inUse,
                    const std::function<bool(KWin::EffectWindow *)> &release);
    // The layout there is a Board's.
    [[nodiscard]] bool boardLaidOut(const QString &outputName) const { return m_boards.contains(outputName); }
    void boardClearLayout(const QString &outputName) { if (!boardLaidOut(outputName)) restoreSession(outputName); }
    void boardSettle(const QString &outputName);
    // A window on a Board whose views are whole asked for more than its place
    // was given for: it is placed again.
    void boardNeedGrew(KWin::EffectWindow *window);
    // Meta+wheel over a Board display: the next (+1) or previous (-1)
    // screenful. Returns whether the pointer was over a Board display.
    bool boardPage(QPointF at, int direction, bool asked = true);
    // In the outer gutter of a Board display, beside the first or last
    // window wholly on screen (a sliver of a column partly shown included):
    // -1 at the left, 1 at the right, 0 elsewhere.
    [[nodiscard]] int boardGutterSide(QPointF at) const;
    [[nodiscard]] bool boardCanPage(QPointF at, int direction) const;
    // The Board's lines a press at `at` would take: 1 between columns, 2
    // between rows, 3 both, where they meet.
    // With `edges`, those of a window alone in its view, else any line.
    [[nodiscard]] int boardLineAt(QPointF at, bool edges = false) const;
    // How wide the book of a window in view is, the least it takes and the
    // most the wheel gives it, in shares of the view `across` pixels wide.
    struct BoardWidth { double share = 1.0; double least = 0.0; double most = 1.0; double across = 0.0; double gap = 0.0; };
    [[nodiscard]] std::optional<BoardWidth> boardWidthOf(const QString &key, const KWin::EffectWindow *window) const;
    bool boardWiden(const QString &key, const KWin::EffectWindow *window, double share);
    // The same for one carried there from another display, at the place named.
    [[nodiscard]] std::optional<BoardWidth> boardGuestWidth(const QString &key, KWin::EffectWindow *window, const BoardAim &aim) const;
    [[nodiscard]] bool boardLineHeld() const { return m_boardRail.has_value(); }
    // A layout takes it to another workspace: its place waits for it.
    void boardKeepPlaceOf(const KWin::EffectWindow *window)
    {
        // None is asked for any more.
        if (!window) m_boardKeepsPlaceOf.clear();
        else m_boardKeepsPlaceOf.insert(window);
    }
    // An unplugged display gives `window` its place back as it returns, and no
    // other one does. An empty key: none.
    void boardParkAgain();
    void boardWaitedFor();
    // On its way to another display, it is not put back where it waited.
    [[nodiscard]] bool handsOver(const KWin::EffectWindow *window) const { return window && m_handsOver == window; }
    void boardReturnsTo(const QString &key, KWin::EffectWindow *window);
    // The place kept on `key` for one of a Stack is `front`'s, unless it has
    // one of its own there.
    void boardHomeGoesTo(const QString &key, KWin::EffectWindow *member, KWin::EffectWindow *front);
    // The windows whose apps keep the held line from going further, on which
    // display, and whether they would be narrower or shorter.
    struct LineStop {
        KWin::LogicalOutput *output = nullptr;
        QList<KWin::EffectWindow *> windows;
        bool across = true;
    };
    [[nodiscard]] LineStop boardLineStop() const;
    // A window on a Board came into use: its place is brought on screen.
    // Whether the window was the last in use, and a panel's popup or Search
    // only had the keys meanwhile.
    void boardReveal(KWin::EffectWindow *window, bool handedBack = false);
    // A window on a Board was maximized or made full screen, or given back:
    // it stands over the Board while it is in use, and then in its place.
    void boardFillChanged(KWin::EffectWindow *window);
    // The Board as the dock's rail shows it, and a slide along it: at once
    // under a finger, or to the nearest resting place.
    [[nodiscard]] QString boardRailState(const QString &key) const;
    bool boardSlideTo(const QString &key, double offset, bool rest);
    bool boardGoToColumn(const QString &key, int column);
    // A window carried and let go where nothing takes it glides back to its
    // place, still in use. The Board goes back to `offset`, where the carry
    // began, when it is cancelled or that place is no longer whole in view.
    void boardPutBack(const QString &key, KWin::EffectWindow *carried, double offset, bool cancelled);
    [[nodiscard]] double boardOffset(const QString &key) const;
    // Where the view rests next on that side of `offset`.
    [[nodiscard]] double boardOffsetBeside(const QString &key, double offset, int side) const;
    // Where a window stands in a place: all of it, or its middle when the
    // window cannot be as large, or sizes itself and is smaller.
    [[nodiscard]] QRectF boardStanding(const QRectF &place, const KWin::EffectWindow *window) const;
    // An application whose window has one size only.
    [[nodiscard]] static bool keepsOneSize(const KWin::EffectWindow *window);
    // The last window a Board held has left it for another display.
    void boardEmptied(const QString &key);
    // How long a saved Board keeps places for windows after the last that
    // came back; boardForgetLate lets them go, saving the Board while `shown`.
    static constexpr int BoardKeepsPlacesMs = 20000;
    bool boardForgetLate(const QString &key, bool shown);
    // Lets every waiting place go, Spread and a window filling the screen end,
    // and the window in use is brought into view.
    void boardTidy(const QString &key);
    // Whether a Board shows views to turn there: not pulled back, nor under a
    // window that fills the screen. And one turned by a person's own hand.
    [[nodiscard]] bool boardUsesViews(const QString &key) const;
    void boardTurned(const QString &key);
    // The Board there lets its windows go and is no longer kept in memory.
    void boardDiscard(const QString &key);
    // Meta+Shift+Left or Right: the window in use trades places with its
    // neighbour on that side. False when the window in use is on no Board.
    bool boardSwapActive(KWin::EffectWindow *active, Board::Side side);
    // The windows waiting behind a Board window in its place, front to back,
    // and the front one a window waits behind.
    [[nodiscard]] QList<KWin::EffectWindow *> boardBehind(const KWin::EffectWindow *front) const;
    // Which of its Stack's cards the front is, from 1.
    [[nodiscard]] int boardStackPosition(const KWin::EffectWindow *front) const;
    [[nodiscard]] KWin::EffectWindow *boardFrontOf(const KWin::EffectWindow *window) const;
    // Whose place on its Board a window stands in: its own, or its front's.
    [[nodiscard]] Board::WindowId boardPlaceOf(const KWin::EffectWindow *window) const
    {
        const KWin::EffectWindow *front = boardFrontOf(window);
        return m_boardIds.value(front ? front : window, Board::NoWindow);
    }
    // One already in its place goes where a window opened from `card` does.
    bool boardStandBy(KWin::EffectWindow *window, KWin::EffectWindow *card, OpenedFrom::Lands lands);
    // A window goes in front of another's Stack, its own behind it coming
    // too. Refused where the place cannot give one of them its size.
    [[nodiscard]] bool boardStacksOn(const QString &key, const KWin::EffectWindow *window, Board::WindowId onto, QSizeF need = {}) const;
    bool boardStack(KWin::EffectWindow *window, KWin::EffectWindow *onto, int at = 0, bool use = true);
    bool boardOrderStack(KWin::EffectWindow *front, const QList<KWin::EffectWindow *> &order);
    bool boardStepStack(KWin::EffectWindow *front, int delta);
    bool boardCallForward(KWin::EffectWindow *window);
    bool boardPullOut(KWin::EffectWindow *front);
    // One card of a Stack leaves it, wherever in it, for another card's
    // Stack, or with none named for a place beside the one it leaves. On a
    // workspace not shown nothing is used.
    bool boardTakeCard(KWin::EffectWindow *window, KWin::EffectWindow *onto, bool use);
    // Whether a Board shows there, so a press on a line is its line's.
    [[nodiscard]] bool boardHoldsRailAt(QPointF position);
    // Those in one view with `window`, itself included, from the left and the
    // top, where each stands, and the size of its place where it is to keep
    // it. Alone where a view is not whole.
    struct BoardStands { QPointer<KWin::EffectWindow> window; QRectF at; QSizeF size; };
    [[nodiscard]] QList<BoardStands> boardViewOf(KWin::EffectWindow *window, bool wholeRun = false) const;
    // The display whose Board keeps a saved place for this window, none where
    // two might: one it is on already comes first.
    // With `titledOnly`, by its title too.
    [[nodiscard]] KWin::LogicalOutput *boardWaitingFor(KWin::EffectWindow *window, bool titledOnly = false) const;
    // Reads what every Board kept, as the session starts: one is otherwise
    // opened by the first window to stand on it, and until then waits for none.
    void boardReadSaved();
    // They come here from another workspace, and stand together again.
    void boardKeepTogether(const QList<BoardStands> &view);
    // The windows a Board showed when its display was unplugged, from the
    // left; asked for as it is plugged in again, and then forgotten.
    [[nodiscard]] const QHash<QString, QList<QPointer<KWin::EffectWindow>>> &boardUnplugged() const { return m_boardUnplugged; }
    [[nodiscard]] QList<QPointer<KWin::EffectWindow>> boardTakeUnplugged(const QString &key) { return m_boardUnplugged.take(key); }
    // The window whose place on its Board is next to this one's on that side.
    [[nodiscard]] KWin::EffectWindow *boardNeighbour(const KWin::EffectWindow *window, Board::Side side) const;
    // Whether a window shares its place or its view, and it leaving them for
    // a view of its own just after.
    [[nodiscard]] bool boardCanPart(const KWin::EffectWindow *window) const;
    bool boardPart(KWin::EffectWindow *window);
    // By the keys: a card alone in its view gets the card beside it for
    // company, and one with company a view of its own, with its Stack.
    bool boardPairOrPart(KWin::EffectWindow *window);
    // One that shares its view has a view to itself, as a full card, and goes
    // back to its share. False where there is nothing to take or give back.
    bool boardTakeView(KWin::EffectWindow *window);
    bool boardGiveViewBack(KWin::EffectWindow *window);
    // `members` wait behind `front` once both are on its Board.
    void boardFollow(KWin::EffectWindow *front, const QList<KWin::EffectWindow *> &members);
    void boardLeaves(const QList<KWin::EffectWindow *> &members);
    void boardStays(KWin::EffectWindow *front, const QList<KWin::EffectWindow *> &members);
    // Where a Board window stood before the Board had it, and its leaving
    // the Board for the stage that takes it.
    // The Stacks of a Board switched off, each front first, told once.
    [[nodiscard]] QList<QList<QPointer<KWin::EffectWindow>>> takeBoardStacks() { return std::exchange(m_boardStacksLeft, {}); }
    [[nodiscard]] std::optional<NativeMoveSnapshot> boardRecord(KWin::EffectWindow *window) const;
    bool boardGiveUp(KWin::EffectWindow *window);
    // The display whose Board holds a window, empty when none does.
    [[nodiscard]] QString boardHolding(const KWin::EffectWindow *window) const;
    [[nodiscard]] bool boardHoldsActive(const KWin::EffectWindow *active) const;
    // The size it had before the Board, for one given back to the desktop.
    [[nodiscard]] QSizeF boardSizeBefore(const KWin::EffectWindow *window) const;
    // A Board display's Spread is its Board pulled back (BoardSpread.h,
    // DesktopStageBoardSpread.cpp). `pulled` is how far: a gesture opens it
    // part way, and only a whole one stays.
    [[nodiscard]] const Board::Spread *boardSpread(const QString &key) const;
    bool boardOpenSpread(const QString &key, double pulled = 1.0);
    // Closes onto `chosen`, brought on screen and into use, or back to the
    // screenful the display showed before.
    bool boardCloseSpread(const QString &key, KWin::EffectWindow *chosen = nullptr);
    // One that travels comes to rest, a whole view in the middle.
    bool boardSlideSpread(const QString &key, double distance, bool travel = false);
    // How far that is from here, going `ahead` further first; 0 at
    // rest, with a card in the hand, or where no view is whole.
    [[nodiscard]] double boardToRest(const QString &key, double ahead) const;
    bool boardZoomSpread(const QString &key, double factor, QPointF about, bool travel = false);
    // By one book, which stands in the middle then.
    bool boardTurnSpread(const QString &key, int direction);
    // A card lifted there (DesktopStageBoardHand.cpp): the row stands as it
    // did until the hand rests over a place, closes up behind the card as it
    // parts for that one, slides as it leans to a side,
    // and is drawn smaller, up to `out` of 1, as it is pulled down. That
    // answers with how much smaller the row now is than when it was lifted.
    bool boardTakeUp(const QString &key, KWin::EffectWindow *window, QPointF from);
    [[nodiscard]] bool boardInHand(const QString &key) const;
    [[nodiscard]] bool boardParted(const QString &key) const;
    // Where the row ends at the bottom, drawn as it was when a card was lifted.
    [[nodiscard]] double boardFoot(const QString &key) const;
    // The top of the row once it is as far out as a card pulled down takes it.
    [[nodiscard]] double boardSmallTop(const QString &key) const;
    // Whether that is the place the row has already opened.
    [[nodiscard]] bool boardOpenAt(const QString &key, const BoardAim &aim) const;
    // Slides the row in Spread under a card in the hand, so far on screen, to
    // what stands on that side; false once its end shows.
    bool boardSlideHand(const QString &key, double distance);
    [[nodiscard]] bool boardCanSlideHand(const QString &key, int direction) const;
    // Where on screen the place it was lifted from is, while it is open.
    [[nodiscard]] QRectF boardHomePlace(const QString &key) const;
    double boardPull(const QString &key, double out, QPointF about);
    enum class LetGo { Returns, Lands, Home, Leaves };
    void boardLetGo(const QString &key, LetGo how, QPointF at);
    // The same row parts for a window that is not in it, carried in from
    // another display or the dock; false where that display has no such row.
    bool boardHost(const QString &key);
    void boardSeeOff(const QString &key);
    [[nodiscard]] bool boardHosts(const QString &key) const;
    bool boardStepSpread(const QString &key, Board::Side side);
    [[nodiscard]] KWin::EffectWindow *boardSpreadWindowAt(const QString &key, QPointF at, bool behindToo = false) const;
    // The title bars of a Stack in Spread (DesktopStageBoardBars.cpp): the one
    // under a point, and the Stack it is in, by its front.
    struct BoardBarAt { KWin::EffectWindow *front = nullptr; KWin::EffectWindow *card = nullptr; int index = 0; };
    [[nodiscard]] std::optional<BoardBarAt> boardBarAt(const QString &key, QPointF at) const;
    // One held: the hand's travel up and the wheel's notches pass it through
    // the others, and it goes in where it is let go.
    bool boardHoldBar(const QString &key, const BoardBarAt &bar);
    [[nodiscard]] KWin::EffectWindow *boardHeldBar(const QString &key) const;
    [[nodiscard]] int boardHeldFrom(const QString &key) const;
    bool boardMoveBar(const QString &key, double travel, int notches);
    void boardLetBar(const QString &key, bool commit);
    // One card of a Stack goes into the hand, the rest staying as they stand;
    // put back, everything is as it was.
    bool boardTakeCard(const QString &key, KWin::EffectWindow *card, QPointF from);
    // The same on the desktop, for a Stack's front: the next has the place.
    bool boardDrawOut(const QString &key, KWin::EffectWindow *front);
    void boardReturnCard(const QString &key);
    void boardKeepCard(const QString &key);
    // The place open among a Stack's title bars for the card in the hand, and
    // on to those further in; which way there are more under the hand.
    [[nodiscard]] QRectF boardOpenRung(const QString &key) const;
    bool boardRungsOn(const QString &key, int by);
    [[nodiscard]] int boardRungsMore(const QString &key) const;
    // Over the rest, with the cards behind it in their order under it.
    void boardRaise(KWin::EffectWindow *front) const;
    [[nodiscard]] KWin::EffectWindow *boardSpreadSelected(const QString &key) const;
    // The front card of each place in its Spread, in the order of the row.
    [[nodiscard]] QList<KWin::EffectWindow *> boardSpreadRow(const QString &key) const;
    // The one Delete closes; from then on the chosen card is outlined.
    [[nodiscard]] KWin::EffectWindow *boardSpreadCloses(const QString &key);
    [[nodiscard]] bool boardEmpty(const QString &key) const;
    // Draws every window where its place is now, gliding there or at once.
    void boardPlaceAll(const QString &key, bool travel);

private:
    // A card lifted in Spread, and the rest of the Board without it.
    struct BoardOnDisplay;
    struct BoardInHand {
        Board::WindowId id = Board::NoWindow;
        bool guest = false; // it comes from elsewhere, and left no place here
        QList<Board::WindowId> of; // who stood on the Board as it was lifted
        // The row as it is drawn. The place the card was lifted from stays
        // open in it, and another opens where the hand rests.
        Board::Layout row;
        double closes = 0.0; // as in BoardAim
        // As it stands with no place open but the one it was lifted from.
        [[nodiscard]] Board::Layout resting(const BoardOnDisplay &board) const;
        QSharedPointer<const BoardAim> open;
        // The hand rests at that place, and how far along the Board the row
        // is drawn so that it is under the hand.
        bool parted = false;
        double along = 0.0;
        // Where it was picked up, and how the row and the card stood then.
        QPointF from;
        double scale = 1.0;
        Board::Spread was;
        // The middle of the row with no place open but its own.
        double rest = 0.0;
        double home = 0.0;
        bool slid = false;
        // It has been well down since, and the row out with it.
        bool pulled = false;
        // It has gone to a side since. Only up and down, over a card it stood
        // above or below, it has chosen neither side of that one.
        bool aside = false;
        // It came out of a Stack, and has no place in the row.
        bool taken = false;
    };
    struct BoardOnDisplay {
        Board::Layout layout;
        // The screenful of the Board its display shows (BoardView.h).
        Board::View view;
        QHash<Board::WindowId, QPointer<KWin::EffectWindow>> windows;
        // The windows waiting behind the front one of a Stack, by that one.
        QHash<Board::WindowId, QList<QPointer<KWin::EffectWindow>>> behind;
        [[nodiscard]] bool waits(const KWin::EffectWindow *window) const
        {
            return std::any_of(behind.cbegin(), behind.cend(), [window](const auto &stack) {
                return std::any_of(stack.cbegin(), stack.cend(), [window](const auto &member) { return member == window; });
            });
        }
        // Pulled back, while its display shows Spread, and how far.
        std::optional<Board::Spread> spread;
        std::optional<BoardInHand> hand;
        double pulled = 1.0;
        // A Stack's title bar held in Spread.
        struct HeldBar { Board::WindowId front = Board::NoWindow; StackScrub scrub; };
        std::optional<HeldBar> held;
        // The title bars the hand is over with a card, the first one shown,
        // and the place open among them.
        struct Rungs { Board::WindowId onto = Board::NoWindow; int start = 0, open = 0; };
        std::optional<Rungs> rungs;
        // A card taken out of its Stack, and the Board as it was before.
        struct Taken {
            Board::WindowId id = Board::NoWindow, onto = Board::NoWindow, selected = Board::NoWindow;
            int at = 0;
            Board::Layout layout;
            QHash<Board::WindowId, QList<QPointer<KWin::EffectWindow>>> behind;
            QSet<Board::WindowId> all;
        };
        std::optional<Taken> taken;
        // Drawn out on the desktop, it has no place until it is let go.
        [[nodiscard]] bool inHandOnly(Board::WindowId id) const { return taken && taken->id == id && !layout.contains(id); }
        // The Board as Spread shows it, with the windows minimized off it
        // standing among the rest, and who those are; none while there are none.
        std::optional<Board::Layout> shelf;
        QHash<Board::WindowId, QPointer<KWin::EffectWindow>> asleep;
        QList<Board::Books::Sleeper> sleepers;
        [[nodiscard]] const Board::Layout &row() const { return spread && shelf ? *shelf : layout; }
        [[nodiscard]] KWin::EffectWindow *windowOf(Board::WindowId id) const
        {
            const auto held = windows.constFind(id);
            return held != windows.cend() ? held->data() : asleep.value(id).data();
        }
        // The window in use as Spread opened: focus handed back to it, by
        // Search closing, picks nothing. Nor does focus moving on by itself
        // as a window closes.
        QPointer<KWin::EffectWindow> inUse;
        QElapsedTimer lost;
        // How often a person paged it: by a wheel, a key or the screen's edge,
        // not with a window in hand. The dock's rail opens as it changes.
        int paged = 0;
        // The window a person maximized or made full screen, over the Board.
        QPointer<KWin::EffectWindow> filled;
        // The two the keys last set apart: the same key puts them together.
        QPointer<KWin::EffectWindow> parted, partedFrom;
        // The one a key last gave a whole view, whom it shared one with, and
        // the Board before and after: the key back puts it there again.
        struct Whole {
            QPointer<KWin::EffectWindow> window, mate;
            Board::WindowId id = Board::NoWindow;
            Board::Side side = Board::Side::Right;
            Board::Books before, after;
        };
        std::optional<Whole> whole;
        // Where a rectangle on the Board is on its display.
        [[nodiscard]] QRectF onScreen(const QRectF &onBoard, QPointF standsBy = {}) const
        {
            const QRectF from = view.toScreen(onBoard.translated(standsBy));
            if (!spread) return from;
            const QRectF to = spread->cardAt(row(), onBoard);
            return QRectF(from.topLeft() + (to.topLeft() - from.topLeft()) * pulled,
                          from.size() + (to.size() - from.size()) * pulled);
        }
        // The saved Board, its places waiting for their windows, which take
        // no room until each comes back. Let go once none has come back for
        // a while (`opened`), or a person has arranged the Board since
        // (`keptAt`, its changes by hand when it last gave the Board).
        std::optional<Board::Layout> kept;
        int keptAt = 0;
        QElapsedTimer opened;
        // The Stacks of the saved Board, each front to back. Those that have
        // come back stand together again as the rest do.
        struct KeptCard {
            QString app;
            TitleMark title;
            QString self;
            Board::WindowId id = Board::NoWindow;
        };
        QList<QList<KeptCard>> stacksKept;
        // Those minimized when it was saved, until the windows they stood
        // between are back: each by its own mark, and its neighbours'.
        QJsonArray asleepKept;
        TitleMark reclaimed; // of the place taken last
        // Several windows arrive together: each goes beside the one before it.
        bool gathering = false;
    };
    // The Stacks a saved Board keeps, and one of their cards coming back:
    // behind those of its Stack that are ahead of it, or, given a place of
    // its own, in front of those that belong behind it.
    [[nodiscard]] QJsonArray boardStacksSaved(const BoardOnDisplay &board, bool keeps) const;
    static void boardStacksRead(BoardOnDisplay &board, const QJsonArray &saved);
    bool boardBackBehind(BoardOnDisplay &board, KWin::EffectWindow *window, const Board::Arrival &coming);
    void boardBackInFront(BoardOnDisplay &board, KWin::EffectWindow *window, Board::WindowId id, bool reclaimed);
    // One that came back with its Stack another way is waited for no longer.
    void boardStackCardCame(BoardOnDisplay &board, const KWin::EffectWindow *window) const;
    // The window to take over when the one in use is no longer whole in view:
    // the whole one nearest the middle; none when nothing need change.
    KWin::EffectWindow *boardTakesOver(const BoardOnDisplay &board) const;
    // The window a column, at its place on the Board, is brought into use with.
    [[nodiscard]] Board::WindowId boardColumnWindow(const BoardOnDisplay &board, const QRectF &place) const;
    bool m_boardUnderFinger = false;
    QHash<QString, BoardOnDisplay> m_boards;
    QHash<const KWin::EffectWindow *, Board::WindowId> m_boardIds;
    // Where a minimized Board window stood: beside which window, on which
    // side of it, and its share of the two. Restoring returns it there.
    struct BoardAddress {
        Board::WindowId beside = Board::NoWindow;
        Board::Side side = Board::Side::Right;
        double share = 0.5;
        // It stood in a Stack with that window instead.
        bool stacked = false;
    };
    QHash<const KWin::EffectWindow *, BoardAddress> m_boardAddresses;
    // Minimized off a Board of whole views, which knows it by its id there.
    [[nodiscard]] QJsonArray boardAsleepSaved(const BoardOnDisplay &board, const QString &key) const;
    void boardAsleepRead(BoardOnDisplay &board, const QString &key);
    struct BoardAway { QPointer<KWin::EffectWindow> window; Board::WindowId id = Board::NoWindow; QString key; };
    QHash<const KWin::EffectWindow *, BoardAway> m_boardAway;
    // The place a window left on each display it went from, its own there if
    // it comes back.
    QHash<std::pair<const KWin::EffectWindow *, QString>, BoardAway> m_boardHomes;
    [[nodiscard]] bool boardSendAway(BoardOnDisplay &board, const QString &key, Board::WindowId id, bool keeps);
    // Leaving for another workspace, these keep their place here too.
    QSet<const KWin::EffectWindow *> m_boardKeepsPlaceOf;
    void boardComeHome(const BoardOnDisplay &board, const QString &key, KWin::EffectWindow *window);
    // The window an arrival opens beside.
    [[nodiscard]] Board::WindowId boardBeside(const BoardOnDisplay &board, const KWin::EffectWindow *arrival) const;
    // Adds an arrival to a Board, in its saved place where one waits for it;
    // answers whether one did.
    static bool boardPlace(BoardOnDisplay &board, const Board::Arrival &arrival, Board::WindowId inUse);
    // The saved Board as it still holds beside what is on the Board now.
    static void boardTrimKept(BoardOnDisplay &board);
    void boardRemember(const QString &key, KWin::EffectWindow *window);
    bool boardReturn(BoardOnDisplay &board, KWin::EffectWindow *window, const Board::Arrival &coming,
                     const std::optional<Board::Books> &before);
    Board::WindowId m_nextBoardWindow = 1;
    QSet<QString> m_boardLogged;
    // Stacks on a Board (DesktopStageBoardStacks.cpp).
    [[nodiscard]] static QString boardAppOf(const KWin::EffectWindow *window);
    // The window itself, by which it finds its own place when Kadunce starts
    // again while it stayed open, and whether one of those is still here.
    [[nodiscard]] static QString boardSelfOf(const KWin::EffectWindow *window);
    [[nodiscard]] static bool boardWindowHere(const QString &self);
    // Boards saved with their windows' titles keep marks instead (TitleMark.h).
    static void clearSavedTitles();
    [[nodiscard]] QSizeF boardNeed(const BoardOnDisplay &board, const KWin::EffectWindow *front) const;
    // Of a Stack's cards the one that needs the most, its front where none
    // needs more: what keeps the Stack's place from going smaller.
    [[nodiscard]] KWin::EffectWindow *boardWidest(const BoardOnDisplay &board, KWin::EffectWindow *front, bool across) const;
    // A window leaves its Board. The next of its Stack has its place, and is
    // returned; alone, its place closes.
    KWin::EffectWindow *boardTakeOut(BoardOnDisplay &board, Board::WindowId id);
    // At that place among them, counted from the front.
    bool boardJoin(BoardOnDisplay &board, Board::WindowId id, Board::WindowId onto, int at = 0);
    // The same for one that has only just come: where every view is whole, the
    // rest stand as they did `before` it.
    bool boardJoinFrom(BoardOnDisplay &board, const std::optional<Board::Books> &before, const Board::Arrival &coming,
                       Board::WindowId onto, int at = 0);
    bool boardShowFront(const QString &key, KWin::EffectWindow *front, bool use);
    // Members on their way to a front window's Board, and off this one.
    struct BoardFollow {
        QPointer<KWin::EffectWindow> front;
        QList<QPointer<KWin::EffectWindow>> order;
        QElapsedTimer since;
    };
    QHash<const KWin::EffectWindow *, BoardFollow> m_boardFollows;
    QList<QPointer<KWin::EffectWindow>> m_boardLeaving;
    QList<QList<BoardStands>> m_boardTogether;
    QHash<QString, QList<QPointer<KWin::EffectWindow>>> m_boardUnplugged;
    const KWin::EffectWindow *m_handsOver = nullptr;
    void boardUnplug(const QString &key);
    void boardStandTogether(BoardOnDisplay &board, KWin::EffectWindow *window, Board::WindowId id);
    // Those that never went are given back a place.
    void boardLeaversStay(const QList<QPointer<KWin::EffectWindow>> &leavers);
    QList<QList<QPointer<KWin::EffectWindow>>> m_boardStacksLeft;
    bool boardTakesFollower(BoardOnDisplay &board, const Session &session, KWin::EffectWindow *window);
    void boardMeasure(Board::Layout &layout, KWin::LogicalOutput *output);
    [[nodiscard]] bool isBoardSession(const Session &session) const;
    Board::WindowId boardId(KWin::EffectWindow *window);
    // In Spread the title bars of a Stack's cards stand over its front.
    static void boardFan(const BoardOnDisplay &board, QList<BoardDrawn> &drawn);
    // A Stack's cards as they are shown, from the front, one held at its new
    // place and an open place empty.
    struct BoardBars {
        QList<QPointer<KWin::EffectWindow>> cards;
        int start = 0, held = -1, open = -1;
    };
    [[nodiscard]] static BoardBars boardBars(const BoardOnDisplay &board, Board::WindowId front);
    [[nodiscard]] QRectF boardPlaceOf(const BoardOnDisplay &board, Board::WindowId front) const;
    [[nodiscard]] std::optional<BoardAim> boardAimRung(const BoardOnDisplay &board, const Board::Layout &closed, const Board::Arrival &coming,
                                                       Board::WindowId target, QPointF at, bool front) const;
    static bool boardOpenRungs(BoardOnDisplay &board, const BoardAim &aim);
    static void boardRaiseAll(const QList<QPointer<KWin::EffectWindow>> &cards);
    BoardOnDisplay &openBoard(const QString &key);
    bool boardAdmits(KWin::EffectWindow *window, bool returning = false);
    void boardStandDown(KWin::EffectWindow *window);
    // Those that opened on a Board, and when.
    QList<std::pair<QPointer<KWin::EffectWindow>, QElapsedTimer>> m_boardOpened;
    bool boardRemoved(const QString &key, KWin::EffectWindow *window);
    bool boardMinimizedChanged(KWin::EffectWindow *window);
    static void boardHolds(Session &session);
    bool boardKeeps(Session &session, const char *path);
    // A divider held on a Board display: the line between two places.
    struct BoardRail {
        QString key;
        // Both ways where lines meet; each with where it began.
        QList<Board::Divider> lines;
        QList<double> startedAt;
        // The Board as it would be, drawn as glass while the lines are held;
        // the windows stay where they are until they are let go.
        std::optional<Board::Layout> preview;
        QList<Board::WindowId> windows;
        // While the hand is past where a line stops, whose apps stop it.
        QList<Board::WindowId> stopping;
        bool across = true;
    };
    std::optional<BoardRail> m_boardRail;
    [[nodiscard]] QList<QRectF> boardRailPreview() const;
    // A Board's lines as a layout's dividers, and where its columns and rows
    // meet; while some are held, where they would stand.
    [[nodiscard]] QList<GrabRail> boardGrabRails(const QString &key) const;
    bool boardBeginRail(const QString &key, QPointF position);
public:
    // Where a window carried by its title bar over a Board display would go:
    // beside a card on one of its sides, in a card's place (swap), or along
    // the Board's own edge. None over its own card, or off the Board.
    struct BoardAim {
        // Whole: the display's top edge, which gives it the whole screen.
        // Home: the place it left on this display. Stand: where one with a
        // view to itself would stand in it. First: where it would stand as the
        // only card of a display that holds none.
        enum class Kind { None, Beside, Swap, Edge, Stack, Alone, Whole, Home, Desktop, Stand, First };
        Kind kind = Kind::None;
        Board::WindowId target = Board::NoWindow;
        Board::Side side = Board::Side::Right;
        // On screen: the card under the hand (the Board shown, for an edge),
        // and the zone it names.
        QRectF card;
        QRectF named;
        std::optional<PanePlace> place;
        Board::Stand stand;
        // The width the wheel gave it in the hand, a share of the view.
        double wide = 0.0;
        // Where it opens a column of its own, or where views are whole: the
        // place it would stand in, and where each card would then stand.
        struct Step { QRectF card; KWin::EffectWindow *window = nullptr; QRectF to; };
        QRectF lands;
        QList<Step> steps;
        // Lifted in Spread: the Board with the card there, and how far along
        // it is drawn (BoardInHand).
        QSharedPointer<const Board::Layout> after;
        double shift = 0.0;
        // And how far that place moves as the one it left closes up, once it
        // is let go there.
        double closes = 0.0;
        // In Spread, the place among a Stack's title bars it goes in at.
        std::optional<int> rung;
    };
    // Whether that display could show the window at all. Asked before a window
    // goes there, so one with no cards is measured now.
    [[nodiscard]] bool boardCanHold(const QString &key, const KWin::EffectWindow *window);
    [[nodiscard]] static double boardFarthest(const BoardOnDisplay &board);
    // The place a window left on that display, where the view there shows it.
    [[nodiscard]] BoardAim boardAimHome(const QString &key, const KWin::EffectWindow *window) const;
    [[nodiscard]] BoardAim boardAimFirst(const BoardOnDisplay &board, const Board::Arrival &coming) const;
    // Its own place, as wide as the wheel made it in the hand.
    [[nodiscard]] static BoardAim boardAimSized(const BoardOnDisplay &board, Board::WindowId window, double wide);
    [[nodiscard]] BoardAim boardAim(const QString &key, KWin::EffectWindow *carried, QPointF at,
                                    const BoardAim &previous, QSizeF need = {}) const;
    // Over the Board, as its maximize button does, until another is used.
    void boardFill(KWin::EffectWindow *window);
    [[nodiscard]] bool boardFills(const KWin::EffectWindow *window) const;
    // Carried off the top edge again, one that fills the screen has its place back.
    void boardUnfill(const QString &key, KWin::EffectWindow *window);
    static void boardAimLands(const BoardOnDisplay &board, const Board::Arrival &coming, BoardAim &aim);
    // Where every view is whole (DesktopStageBoardBooks.cpp).
    [[nodiscard]] static bool boardWholeViews();
    [[nodiscard]] bool boardEverywhere() const;
    [[nodiscard]] BoardAim boardAimBooks(const BoardOnDisplay &board, const Board::Arrival &coming, QPointF at,
                                         const BoardAim &previous) const;
    static bool boardAimLandsBooks(const BoardOnDisplay &board, const Board::Arrival &coming, BoardAim &aim);
    // Where in its view one carried there would stand, from under the hand.
    [[nodiscard]] static BoardAim boardAimStands(const BoardOnDisplay &board, const Board::Arrival &coming, QPointF at, double wide);
    // Takes a window with a view to itself a step to that side in it.
    bool boardStepAlone(KWin::EffectWindow *window, Board::Side side);
    [[nodiscard]] static BoardOnDisplay boardAsShown(const BoardOnDisplay &board);
    static void boardKeepHand(BoardOnDisplay &board);
    // Lays the windows minimized off it among the rest, for its Spread.
    void boardShelve(BoardOnDisplay &board, const QString &key);
    // Which places of a card one in hand can take, and whether its Stack can.
    struct BoardOffers {
        QRectF card;
        bool left = false, right = false, top = false, bottom = false, middle = false, stacks = false;
    };
    [[nodiscard]] BoardOffers boardOffers(const QString &key, KWin::EffectWindow *carried, Board::WindowId target, QSizeF need) const;
    // How many books the row under a point has.
    [[nodiscard]] int boardBooksAt(QPointF at) const;
    [[nodiscard]] BoardAim boardAimInHand(const BoardOnDisplay &board, const Board::Arrival &coming, QPointF at,
                                          const BoardAim &previous) const;
    // Parts the row for what `aim` names, or closes it; whether it is parted.
    bool boardPartFor(const QString &key, const BoardAim &aim, std::optional<QPointF> hand = {});
    // Where in view the window, and each card there, would stand in `after`.
    static void boardAimShows(const BoardOnDisplay &board, const Board::Layout &after, Board::WindowId window, BoardAim &aim);
    static bool boardLand(Board::Layout &layout, Board::WindowId id, const BoardAim &aim);
    bool boardPutAway(BoardOnDisplay &board, const QString &key, KWin::EffectWindow *window, Board::WindowId id);
    void boardForgetAway();
    bool boardDrop(const QString &key, KWin::EffectWindow *carried, const BoardAim &aim);
    // Beside the window it came out of, or beside the Stack that holds it.
    bool boardSetBeside(KWin::EffectWindow *window, KWin::EffectWindow *source, Board::Side side);
    [[nodiscard]] KWin::EffectWindow *boardWindow(const QString &key, Board::WindowId id) const;
    // What a hand can pull there: the lines between windows, and the edges of
    // one alone in its view that has another size.
    [[nodiscard]] QList<Board::Divider> boardLines(const BoardOnDisplay &board, const Board::View &view, const Board::Layout &layout) const;
    // On screen, every Board card of the display but `except`.
    [[nodiscard]] QList<QRectF> boardCards(const QString &key, const KWin::EffectWindow *except) const;
private:
    void boardUpdateRail(QPointF position);
    void boardFinishRail(bool commit);
    bool applyBoard(Session &session, bool activate, KWin::EffectWindow *focus, bool geometryNow = true);
    void saveBoard(const QString &key) const;
    [[nodiscard]] QString boardKeyAt(QPointF at) const;
};

} // namespace Kadunce
