# Architecture

How Kadunce's code is built: which part holds what, how a window moves between
parts, and what keeps your windows safe. What a card does is in
[CARD-LIFECYCLE.md](CARD-LIFECYCLE.md).

Kadunce is a plugin inside KWin, Plasma's window manager, and a separate tray
program that switches it on and off. A **card** is a window Kadunce shows.
**Spread** is the view of a display's cards, a **layout** its windows side by
side, and a **Board** its cards in one row, several in view.

## What KWin does and what Kadunce does

- KWin owns the real windows: opening and closing them, focus, moving and
  resizing, displays, virtual desktops and recovery.
- Kadunce decides how windows stand and how they are shown. It adds no second
  window identity or desktop system.
- Spread is only drawn. It shows live windows as cards and never moves the real
  ones off the screen.
- A layout and the Board move and resize real windows, and can restore them.

## Main classes

| Class | What it does |
| --- | --- |
| `WorkspaceInputRouter` | Recognizes touch and pointer gestures, with their timers, and sends commands. It never changes the models or KWin directly. |
| `CardStageController` | Holds cards: the Active card, Spread, Stacks, the selection, new cards and changes that can be undone. It reaches the effect through `CardStageHost`. |
| `DesktopStageController` | Holds panes: each display's layout, who may join, dividers, moves in, and putting windows back |
| `BoardStage` | Handles every Board's input, drawing and settings, and its D-Bus object `/Kadunce/Board` |
| `Effect` | Connects all of this to KWin: loading, displays, shortcuts, the D-Bus context and drawing cards |

### One stage per display and workspace

Each virtual desktop has one layout stage, and one card stage for each display
that holds cards (`Effect::DisplayStage`). The stage is found by the display's
name, or by one shared key with `[Spread] OtherDisplays=windows`.

A stage calls the effect through its own `StageHost`. That opens a
`SessionScope` with its desktop and display, so `m_cardStage` and
`tabletOutput()` mean that display's stage and display. The scope is:

| During | The display |
| --- | --- |
| Input | Where the stroke began (`enterInputScope` in `WorkspaceInputRouter`) |
| Drawing | The screen being drawn |
| A window's callback | The one whose stage holds the window |
| Otherwise | The one last touched or focused |

### Table

`TableGesture` turns a stroke into an action. `TableLayout` places the tabs and
cards, so taps and drawing agree. `TablePresenter` draws `table/Table.qml` in
KWin's frames with `OffscreenQuickScene` and takes no input. Table creates,
renames and removes desktops through KWin. Kadunce only remembers which names
you typed (`TABLE.md`).

### Screen readers

Spread and Table are pictures, so `SpokenLine` reads them to a screen reader. It
exists only while one is listening. As KWin's task switcher does, it keeps an
undrawn scene, `spoken/SpokenLine.qml`, as Qt's focused window and speaks each
line as a focused item. Your keys and touches still go where they would.

- **Spread** says the chosen entry and its place in the row, with words from
  `SpreadReading.h`: the app and title, how many cards a Stack has, whether the
  card sleeps, and what stands beside or behind it.
- **Table** says what you carry and where, the chosen card, or the tab under
  your finger.
- Both say their name when they open, and each change as it happens.
- A workspace name being typed, and Search over Spread, speak for themselves.

### Models

`CardWorkspaceState<Handle>` is the one record of which cards are in Spread,
with its `SpreadModel`. `SpreadModel`, `SpreadLayout`, `BentoLayout` and the
planners for moves can be tested without KWin. `BoardLayout` holds a Board's
row, and `SpreadPairs.h` a Solo pair in Spread. Drawing reads the controllers
and never changes them.

The drawing code in `Effect` may move out, if that adds no second model, event
bus or saved state.

## Source layout

`Effect`, `CardStageController` and `DesktopStageController` each have a main
file named after the class and a private header their files share:
`EffectInternal.h`, `CardStageInternal.h` or `DesktopStageInternal.h`. The rest
is split by subject, and each file starts with the class it belongs to:

- `Effect`: the files that start with its name. The largest are `EffectDisplays`,
  `EffectTable`, `EffectCarry`, `EffectStacks`, `EffectPaint` and
  `EffectSavedLayouts`. The on-screen keys have `EffectKeys`,
  `EffectFloatingKeys` and `EffectKeysGlass`, and a display that comes back has
  `EffectDisplayReturn`.
- `CardStageController`: `CardStagePoses`, `CardStageKeyboard`,
  `CardStageCarry`, `CardStageBento`, `CardStageRow` and `CardStagePairs`.
- `DesktopStageController`: `DesktopStageArrivals`, `DesktopStageLayouts`,
  `DesktopStageDividers`, and `DesktopStageBoard` with the files that start with
  its name.
- `BoardStage`: the other files that start with `Board`, such as `BoardCarry`,
  `BoardSpreadStage` and `BoardPlacement`.

New code goes in the file for its subject, and a new subject gets a new file,
named the same way. No file in `native/src` is longer than 2,000 lines.
`tests/verify-source.sh` checks that, and reads each class's files as one, so
moving code between them breaks no check.

## Drawing

- **Live content.** Cards use KWin's `OffscreenEffect` textures, scaled to fit.
  Behind each window is a backing: near black, or the window colors' ground in a
  light color scheme.
- **Shape.** A card takes the shape of its window's frame inside its place. The
  cut, the corners and the backing follow that frame exactly. The backing shows
  only through a see-through window, and nothing the window draws outside its
  frame shows. Margins in proportion are intended.
- **No stored pictures,** with two exceptions. A card that is leaving may keep
  its last picture while it moves. A card whose window is being resized in
  Spread keeps one (`KeptPicture.h`) until the app has drawn twice at its new
  size, or for at most 300 ms. An app's first frames at a new size can be empty.
- **Motion** starts from what is on the screen, so an interrupted move goes on
  from there. Input and models don't wait for it. Only the frames it needs are
  asked for.

`CARD-LIFECYCLE.md` says which windows are cards or panes.

## Records of where a window came from

Each window Kadunce moves has one record of where it stood. The controller that
placed the window owns it. Giving the window back, unloading, or handing the
window to another part uses it up. A change in how windows are shown never does.

- `WindowPlace` is the shape of every such record. Each stage and each carry
  adds to it and hands it on whole.
- A window's identity is its handle or UUID while the effect is loaded. Never
  use an array index as one.
- These records end as Kadunce unloads. What outlives it is each Board's row
  (`kaduncerc` `[BoardSaved]`, `CARD-LIFECYCLE.md` § What is kept) and where
  applications stood (`REQUESTS.md` § What is remembered). Neither holds a
  window's title or a way back to its Plasma place.

A card's state is kept in several places: its card stage, its row, the Stack
behind a pane and its layout. After every change, the card book (`CardBook.h`)
reads them all and logs each disagreement once as `Kadunce card book:`. A scene
that logs one fails. The card book reports and never repairs.

Kadunce stores a display only for the front card of a Stack, or its pane. The
cards behind use the same one, so a Stack can't be split across displays by
mistake. A Stack moves whole or not at all, because every card is checked first.

## Transfer transaction

Every move of a window from one owner to another follows this order:

1. Input names the destination and every window it means.
2. The source prepares a move that can be undone and is tied to its current
   state.
3. The destination checks its display, windows, minimum sizes, visibility and
   its own state, and prepares on a copy.
4. Every check is repeated when the move is made. The source removes the window
   only after the destination has accepted it.
5. The controllers publish the new state and let go of the input. Only then are
   real windows placed, and only by a destination that uses real sizes.
6. If the move is refused or canceled, the source keeps exactly the same
   windows, Stack order, selection and records.

After the destination has accepted, an interruption is its concern and never
brings back the old state.

**Between displays:** `admitCardFromOtherDisplay` on the receiving stage calls
`releaseCardToStage` on the sending one. The card's Stack follows in the same
order (`Effect::moveCardToDisplay`). A pane's Stack held by another display is
moved one turn later (`Effect::rejoinStack`), so two stages never keep one
Stack.

**Into a layout:**

- A layout already on the display gets the window first. If that layout is
  invalid, the move is refused. The window never lands on the desktop instead.
- Exchanging two panes swaps their identities and records in one prepared
  layout. A pane dropped back in its own place moves nothing.
- A side edge that makes a pair prepares only the two windows
  `CARD-LIFECYCLE.md` §5 names. Any other set of windows is refused.
- On a display kept as windows, a drop at an edge prepares every window there
  that fits, and the new one.
- Elsewhere on a display kept as windows, a window just lands on the desktop. On
  a display with cards it becomes a card, never part of a Stack
  (`CARD-LIFECYCLE.md` §6).

After a window lands on a monitor, Kadunce may go on drawing it briefly while
KWin's display and size still match. The input is already free. This drawing
never sets sizes, and stops at new input, a change of displays or a cancel.

### Carry session

A carry is one live move between Spread, a layout and the desktop. It holds:

- The window and the controller it came from
- The record of where the window stood, taken before anything changed
- The finger or pointer button, and where it picked the window up
- The source's windows, Stack order and selection, and a counter that shows if
  they changed
- The displays as they are
- The destination, every window it names, and its prepared plan

Rules:

- A carry has one outcome and one record, and ends once with no callback left.
- It keeps no copy of the models. What is drawn may follow the hand, but never
  changes who holds a window or where it goes back to. Each display clips its
  own drawing.
- Preparing never calls a shortcut that changes something, and never brings in
  another window, panel, display or guest.
- The move uses exactly the windows named and checked. None is looked up again
  on release.
- Real sizes aren't set again and again during the motion.
- Drawing and previews never decide whether a move is accepted.

## Input ownership

Every stroke or press has one owner until it is released or canceled. A panel,
an app, Search, Kadunce and KWin's own moves never take each other's releases.

| Input | Owner until it ends |
| --- | --- |
| KWin moving or resizing a window | KWin, unless Kadunce takes it over (below) |
| A press on a Plasma panel | Plasma |
| A touch inside a guest | The guest |
| A touch outside an open guest | Kadunce. Lifting in place may close the guest. Moving cancels that. |
| A touch on Spread or around the Active card | Kadunce |
| A touch at the bottom edge | The app, until it clearly moves up and KWin cancels the app's touch |
| A release that matches nothing | Where it began. It never opens a card. |
| Open Table | Kadunce, with all keys and touches. A name being typed has the text focus. |
| Spread opening with the on-screen keys up | Kadunce puts the keys away, unless Search is there |
| On-screen keys typing into a window over the Active card | The keys' room stays until they go. Gone unannounced, they have 250 ms to return. |
| On-screen keys whose window is gone | Kadunce sends `keysSentAway`, and the keyboard hides |
| Floating keys | The keyboard, told by `typingLineMoved`, `workScrolled` |
| Glass under keys | Kadunce: `keysGlass`, `keysGlassTone`, `keysGlassHere` |

- Canceling touch or pointer never clears the other's hold, timer or window.
- Every timer names its device and stroke, and checks both before it acts.
- A Board's waiting steps belong to its workspace's `DesktopStageController`,
  never to the `BoardStage`, which outlives it when a workspace is removed.
- A canceled touch is followed until the finger lifts, so its release goes where
  it began.
- A pointer keeps its owner until the last button is released.

`WorkspaceInputRouter` reads a touchscreen's top and bottom edges, even one
added later. Elsewhere Plasma's touch edges call Kadunce (`INPUT.md` § Spread).

### Taking over a window drag

A drag belongs to KWin until it clearly means a card. Kadunce then cancels
KWin's move once. For a touch, KWin's move filter must keep no finger, or it
would swallow the next one (`StaleTouchRelease.h`). All of these must still
match:

- The exact window
- The button or finger that began it, and the window it began on
- The same KWin move
- The counters of the controllers and the workspace, and the displays
- A move, not a resize, a keyboard move or another request
- A valid place to land

Wayland apps are matched by the serial of the move. X11 apps are matched by
`_NET_WM_MOVERESIZE`, after KWin has accepted it. Kadunce only watches these
requests. If the match is unclear, the drag stays with KWin.

### What Kadunce switches off

While it is on, Kadunce switches these off in memory and gives them back when it
unloads:

- Tiling and maximizing at the screen edges
- Separate desktops for each display, and the pop-up when you change desktop
- KDE's Overview (`DECISIONS.md` § KDE's Overview is set aside while Kadunce
  runs)
- The top left corner, unless you gave it another job

Custom tiles with `Shift`, and KWin's own window keys, stay with KWin.

A window closing, a display leaving, another program taking the window,
unloading or competing input cancels the gestures and timers it affects.

## Displays and the dock

Spread and layouts can run on any display. What an edge means depends on what the
display shows and can hold, never on its name or hardware. Each display and
desktop has its own state. Changing one leaves the others alone.

Kadunce uses the real work area and the frames of docks at the bottom. A dragged
window can use the top and bottom edges even under a panel. Other input on a
panel or dock stays with it.

A window given back to the desktop may be moved once, to stay 10 px clear. One
that is too large is never resized, but its title bar stays in reach.

## Other programs

- Programs read Kadunce through `workspaceContext`, a versioned, read-only call
  (`TETTEGOUCHE-CONTEXT.md`). They can't join its cards or change who holds a
  window.
- A guest, such as Search in the middle of Spread, has a separate versioned
  protocol.
- A placement request names an app and a point (`REQUESTS.md`). Kadunce decides
  what the point means, and moves the window as if you had carried it.
- Kadunce reads stuck notes from Gooseberry, the notes app. Spread draws them
  and handles taps, but keeps none.
- Table uses KWin's virtual desktops. A preview hides the windows of other
  desktops and switches nothing. Entering one runs as the full-screen effect, so
  KDE's slide doesn't play.
- The Shuffle Keyboard uses the system's input method for key maps, languages
  and typing.

## Safety and teardown

The tray program runs outside KWin, so it works when the plugin doesn't. It has
one checked switch and doesn't handle windows.

- **On** loads the installed effect.
- **Off** asks KWin to unload the effect safely, and saves that Cards is off. If
  KWin can't confirm, the switch stays on, so the desktop is never left half
  switched.
- **Settings** opens from here too, and keeps no settings in the plugin. Its
  words come from the `kadunce-control` translations.

On unload, input stops first while the controllers still exist. Then every
window is put back, as `CARD-LIFECYCLE.md` §11 lists. The effect goes last. No
timer, observer or callback outlives its owner.

`TESTING.md` says what each check proves and how to use a private compositor.

## Invariants

Code and other pages cite these by number.

1. A window is on one display and has one record of where it came from.
2. Spread never takes what another display shows, and never resizes a window on
   another display (`CARD-LIFECYCLE.md` §2). A window it resizes on its own
   display keeps its picture until the app has drawn at the new size.
3. The destination accepts before the source removes.
4. Drawing reads state and never changes it.
5. Input sends commands and never changes models directly.
6. Each display and desktop keeps its own layout and cards.
7. Other programs can't take a window through the context calls.
8. Switching off puts windows back before the effect unloads.
9. A failure in the tray switch blocks a release.
10. Every change of owner or view follows `CARD-LIFECYCLE.md`.
