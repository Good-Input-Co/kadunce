# Kadunce's D-Bus interface

How other programs read what Kadunce shows and tell it what to do. Kadunce, the
KWin effect that shows windows as cards, talks over D-Bus to the other parts of
the Shuffle desktop. Most of this page serves Tettegouche, the search app.
Placing, bringing back and arranging apps is in [REQUESTS.md](REQUESTS.md).

Read Kadunce's state with `workspaceContext`, and bring a window forward with
`activateApplicationWindow`. The dock on a display opens and closes its Spread
with `showCardLineOn(output)` and `showActiveOn(output)`. The later sections
cover guests, Stacks, claims, menus and notes.

## Endpoint

The installed KWin effect exports this session D-Bus method:

```text
service:   org.kde.KWin
path:      /Kadunce
interface: co.goodinput.Kadunce
method:    workspaceContext
result:    compact UTF-8 JSON string
```

It reads and never changes anything. Tettegouche calls it when it opens, on each
`workspaceContextChanged` signal, and before it acts on a choice.

To bring forward a window from that answer, call
`activateApplicationWindow(windowId)` on the same object. It takes only an
application's current `windowId`, wakes the window if it is minimized, and
returns `true` only when the window is active and in sight.

A window on another workspace follows the choice in Settings:

| What happens | Answer |
| --- | --- |
| The window comes here, or you're taken to it | `true` |
| It stays, because its app offers New window or Settings says "Don't change" | `false`. Nothing is raised, no keys move and the guest stays open. The caller opens the app afresh. |

### Who may call

Any program on the session bus may:

- Read what Kadunce shows
- Claim a top edge or the context line for itself
- Change settings (§ Settings)
- Have its own window carried (§ A tab pulled out)

Only the desktop's own programs may make these calls:

| Group | Calls |
| --- | --- |
| Windows and Spread | `activateApplicationWindow`, `showCardLine`, `showActive`, `showCardLineOn`, `showActiveOn` |
| Stacks and layouts | `stepStackTo`, `takeOutOfStack`, `toggleBentoOnOutput`, `handoffBentoLeadToOutput` |
| Table | `toggleTable`, `previewDesktop`, `commitDesktopPreview` |
| On-screen keys | `raiseKeyboard`, `keyboardHeading`, `keysGlass` |
| Input | `inputCounts` |
| Placement | Every call of `REQUESTS.md`, except the version numbers and the settings in § Opened from a card |
| Window menu | `claim` |
| The Board | `slideTo`, `goTo`, `page`, `carryApplication` |
| Held windows | `hold`, `show`, `place`, `fold`, `follow`, `close`, `release` |

Those programs are `plasmashell`, `kscreenlocker_greet`, `tettegouche`,
`shuffle-keyboard`, `plasma-keyboard`, `split-rock-core` and `shuffle-settings`.
They must be installed under `/usr` or in your `~/.local/bin`. Kadunce reads the
caller's program from its process. Any other caller gets
`org.freedesktop.DBus.Error.AccessDenied`, and nothing changes.

While the screen is locked, any program may call `raiseKeyboard`. The keys reach
only the lock screen then, and kscreenlocker 6.8 hides its program, so Kadunce
can't recognize it. The guest calls have a rule of their own (§ Launcher guest
protocol 4).

## Version 1 payload

The answer carries the schema `co.goodinput.kadunce.workspace-context` and the
integer `version: 1`. A reader must reject a major version it doesn't know, and
never guess at fields.

- `focus`: the focused window's identity, app and title, and whether Kadunce
  holds it as a card, or else `null`. While you type in a Gooseberry note over a
  window, `focus` names that window, with `notes` set to `true`.
- `applications`: the app windows on the current workspace, minimized ones too
  (§ Each application).
- `elsewhere`: other workspaces' application windows (`windowId`, `appId`);
  `activateApplicationWindow` brings one here, or answers `false`.
- `cardStage`: the stage of the display in use (the one last touched or
  focused). See § A card stage.
- `desktopStage`: whether any display has a layout.
- `table`: whether Table is open (`open`). Opening and closing send a signal.
- `notice`: what Kadunce says for a moment, or `null` (§ Notices).
- `displayContext`: every display (§ Displays).
- `spreadPaintOrder`, `spreadPaintCounts`: how Spread was last drawn, for tests.

`workspaceContextChanged` is sent when a window opens, closes or is activated,
and with the first frame drawn after what is shown changes.

`windowId` and `cardId` are KWin's internal UUID, and stay the same for the life
of the window. Never save `cardIndex`, a Stack position or a title as an
identity.

### Each application

| Field | Meaning |
| --- | --- |
| `windowId`, `appId`, `title`, `output` | Its identity, app, title and display |
| `focused`, `minimized` | Its state |
| `lastActivated` | A number that rises with each activation while the effect is loaded. Optional: without it, order by focused, selected, then front-most. |
| `hasCard`, `pane` | Whether it is a card, or a pane in a layout |
| `stage` | The display whose cards include it, or empty |
| `cardId`, `cardIndex`, `entry`, `spreadRect`, `selected` | For a card, its place in that display's Spread |
| `stackId`, `stackPosition`, `stackSize` | For a card, its Stack |
| `paneStack`, `paneStackPosition` | For a pane, the cards waiting behind it, and which card of the Stack shows |
| `sizesItself` | Whether it keeps its own size. `setSizesItselfForWindow(windowId, sizes)` sets that for its app. |

### A card stage

A card stage is one display's cards: whether it is active, its presentation, the
selected card's UUID, and the UUIDs in the selected Stack, in order.

| `presentation` | What the display shows |
| --- | --- |
| `inactive` | No cards |
| `active` | One Active card |
| `cardLine` | Spread |
| `bento` | A layout, with its cards hidden |
| `desktop` | The Plasma desktop, with its cards hidden |

- `spreadClosing` is `true` while `cardLine` is on its way to `active`. It is
  sent as closing begins, so a panel can leave together with Spread.
- `spreadEmpty` is `true` while Spread is open with no card.
- `spreadEntry` is the entry in the middle of Spread, or else `null`:

| Field | Meaning |
| --- | --- |
| `cardId` | The card |
| `name` | The name Spread writes under it. For a pane, its app, then `with` and the panes beside it. |
| `bento` | Whether it is a pane |
| `stackPosition`, `stackSize` | Counted from 1, so `1` of `1` for a lone card. While you hold a card in its Stack, the place it will land in. |
| `sleeping` | Whether it is minimized |

### Notices

A notice has a `kind`, a `text` and an `output`, which is empty for every
display.

| `kind` | When |
| --- | --- |
| `refused` | A gesture sprang back |
| `hint` | A key did nothing |
| `held` | You hold a Stack's card. The text names it. |
| `stopped` | You press a line between cards past an app's smallest size. It adds the app's `name` and `windowId`, both empty for several apps. |
| `returnToDesktop` | A card held over the bottom edge would leave |
| `offer` | An empty half offers your other cards |
| `dissolves` | An empty workspace goes when you leave it |

### Displays

`edgeBackend` is `z13-direct` when Kadunce reads the screen edges, which it does
whenever a touchscreen drives a display. Otherwise it is `plasma-native`.
`z13-direct` is an old name that other programs still read.

`primaryDisplay` names the primary display. `spreadDisplay` names the one you
chose, and is empty if you let Kadunce choose. Each entry of `displays` has:

| Field | Meaning |
| --- | --- |
| `name`, `geometry` | The display |
| `role` | `tablet` for the display in use, otherwise `external` |
| `primary`, `touchscreen`, `holdsCards` | What the display is |
| `sizing`, `sizingChosen` | How it takes new windows (`CARD-LIFECYCLE.md` §2), and whether you chose that |
| `bentoActive` | Whether it has a layout |
| `presentation` | `layout`, a value of § A card stage, or `none` |
| `shows` | The windows it shows that way |
| `cardStage` | For a display with cards, its card stage, with `spreadOpen` |

A context line or dock reads the `cardStage` of its display, and falls back to
the top-level one. `showCardLine` and `showActive` act on the display in use.

## Query example

```bash
qdbus6 org.kde.KWin /Kadunce co.goodinput.Kadunce.workspaceContext
```

## Settings

Each call is followed at once and saved in `kaduncerc`:

| Read | Change | What it sets |
| --- | --- | --- |
| `spreadDisplay()` | `setSpreadDisplay(output)` | The primary display. Empty lets Kadunce choose. |
| `displaySizing(output)` | `setDisplaySizing(output, choice)` | `solo` or `connected` (`CARD-LIFECYCLE.md` §2). Empty lets Kadunce choose. |
| `sizingChoices()` | `setSizingChoice(key, choice)` | Whether an app sizes itself: `1`, `0`, or `-1` to forget. `key` is its id, or `launcher:` and a name. |
| `showsKeyboardOutline()` | `setShowsKeyboardOutline(shows)` | The keyboard outline |
| `keyboardOutlineStyle()` | `setKeyboardOutlineStyle(style)` | `Soft` or `Accent` |

The Board's `setBoard` is in § The Board, and what opened windows do is in
`REQUESTS.md` § Opened from a card.

## A tab pulled out

An app asks for these while the left button is down on one of its tabs. `pid` is
its process, `grabX` and `grabY` where the tab is held.

- `carryOpenedWindow(token, pid, appId, grabX, grabY)` carries the window that
  process opens for the tab, within moments.
- `carryActiveWindow(token, pid, appId, grabX, grabY)` carries a window with one
  tab whole.
- `carryCardReady(token)` says the page in the carried window is drawn.

## Launcher guest protocol 4

A **guest** is a launcher that holds the middle of Spread while you search. It
never becomes a card. It draws itself, and Kadunce moves the cards beside it.

```text
launcherGuestProtocolVersion() -> integer
beginLauncherGuest(uniqueOwner) -> compact JSON reply
updateLauncherGuest(horizontalDelta)
resizeLauncherGuest(width, height)      // protocol 4
setLauncherGuestExpanded(expanded)      // fades the cards beside it
finishLauncherGuest(horizontalDelta) -> committed boolean
prepareLauncherGuestLaunch(applicationIds, requestToken) -> accepted boolean
cancelLauncherGuestLaunch()
endLauncherGuest()
```

Call `launcherGuestProtocolVersion` first. Begin only if it returns `3` or `4`.
Otherwise the launcher shows its own window.

### Beginning

- `uniqueOwner` is the caller's own unique bus name. Any other is refused. Later
  calls count only from the same connection, so no program can move or end
  another one's guest.
- Kadunce accepts a guest only while Spread is shown. It doesn't open Spread for
  it (`CARD-LIFECYCLE.md` §4, Spread).
- The reply holds `protocol: 4`, `accepted: true`, the `output`, and the `card`,
  `active` and `row` geometries.
- The guest centers on `row`, the middle card's place, at the size it gives with
  `resizeLauncherGuest`. The cards beside it move to one gap from its edges.
- A refused launcher shows its own window. The refusal may name the `output` you
  are working on. Until the launcher signals `shown(false)` on `/Launcher`,
  Kadunce calls its `open` there when Spread opens, and it can begin again.

### While it is open

- Kadunce moves the cards beside the guest with your sideways drag. A finished
  swipe selects the card you moved to.
- A press outside the launcher and the on-screen keys goes to Kadunce, never to
  the app under it (`INPUT.md` § Spread).
- New windows leave the guest and the selected card in place.
- If the launcher's process goes away, Spread comes back.

### Launching an app

1. The launcher calls `prepareLauncherGuestLaunch` with the app and a token.
2. Kadunce keeps the guest until a window that matches the desktop file id or
   its StartupWMClass is ready to draw. It doesn't wait for the app's content.
3. Kadunce calls `completeGuestLaunch(requestToken)` on `/Launcher` at the
   unique name given at the start, never at the well-known name. The launcher
   animates out and the new window comes to the front.
4. If no window comes within ten seconds, both sides stop waiting and the
   launcher cancels.

A token names one request, and an old answer can't end a newer guest. Activating
an unrelated window doesn't complete a launch.

`bridgeUnavailable` is sent before the effect unloads. On that, or when Kadunce
leaves the bus, Tettegouche goes back to its own window. Neither side restarts
KWin or begins again by itself. Tettegouche ignores context replies that come
out of order.

The guest's motion is in `ITASCA-VISUAL-LANGUAGE.md` § Kadunce geometry.

## Companion guests

Any app can hold the middle of Spread the same way. It gives an object of its
own for Kadunce's calls. Begin only if the version is exactly `1`.

```text
companionGuestProtocolVersion() -> integer
beginCompanionGuest(uniqueOwner, objectPath, interfaceName) -> compact JSON reply
```

The reply is the launcher guest's, with `protocol: 1`. Kadunce calls
`dismissGuest` and `completeGuestLaunch(requestToken)` on that object.
Everything else works as for the launcher guest.

- Spread has one middle. A new guest takes it, and Kadunce sends the old one
  `dismissGuest` first. This goes for the launcher too.
- With Spread closed, a companion is refused and draws its own card. An app it
  launches comes to the front without Spread showing.
- When a guest closes, KWin gives focus back to the card that had it. For a
  second after that, Kadunce doesn't open the card for it, so another guest can
  still take the middle.
- A companion must be a layer-shell surface, as the launcher is. An ordinary
  window is a card and can't hold the middle.

## Stack requests

A context line that shows a Stack can step it and take its front card out:

```text
stepStackTo(windowId) -> bool
takeOutOfStack(windowId) -> bool
```

- `stepStackTo` brings that card to the front in place and gives it the keys, as
  `Meta+Tab` does (`INPUT.md` § Side by side). It returns `true` for a card already in
  front, and `false` for a window in no Stack in view.
- `takeOutOfStack` takes the front card out, as `Meta+Shift+U` does. It stands
  beside the Stack. It returns `false` for a window that isn't at the front.

The cards of a Stack are the `applications` with the same `stage` and `stackId`,
in the order of `stackPosition`. For a pane they are the pane and its
`paneStack`.

## Top-edge claims

Pulling down from the top edge opens Table. A touch on a panel there belongs to
the panel until it pulls. A panel whose own pull does something else can keep a
strip of the edge:

```text
claimTopEdge(key, outputName, x, y, width, height) -> bool
clearTopEdgeClaim(key)
```

The strip is in that display's own logical coordinates. A touch that starts in
it goes to the panel, however it moves. A new claim with the same key replaces
the old one. All of a caller's claims end when it leaves the bus. Kadunce
refuses a claim without a key, a display or an area.

## Context-line claims

A status bar can show in words what Kadunce would otherwise draw on a display:

```text
claimContextLine(key, outputName) -> bool
clearContextLineClaim(key)
```

While a display is claimed, Kadunce leaves these out there:

- The names and Stack places under Spread's cards
- The note for a refused gesture
- `return to desktop` on a card leaving at the bottom edge

Sleeping cards stand in Spread at full strength. Outlines, title bars and
previews stay. While any display is claimed, hints don't go to Plasma's popup.

The words are in the workspace context, claimed or not, as
`cardStage.spreadEntry` and `notice`. Each change sends
`workspaceContextChanged` once. A notice lasts about two and a half seconds.
Claims are replaced and end as top-edge claims do. Kadunce refuses one without a
key or display.

## Window menu

A shell can draw the menu of a window's title bar:

```text
path:      /Kadunce/WindowMenu
interface: co.goodinput.Kadunce.WindowMenu
claim() -> bool
release()
perform(windowId, action, argument) -> bool
signal wanted(window)
signal over(windowId)
```

One caller holds the claim until it releases it or leaves the bus. Meanwhile
every way to open KWin's menu sends `wanted`: a right-click, the app's icon, the
app itself and `Alt+F3`. Holding a finger on the title bar does too. Table, and
a display in Spread, send nothing.

The claimant's next popup gets the keys. If none comes in 1.5 seconds, KWin's
menu opens. `over` ends a menu because its window closed, the displays changed,
or KWin's menu opened.

`window` is JSON:

| Field | Meaning |
| --- | --- |
| `windowId`, `application`, `title` | The window |
| `x`, `y`, `output`, `area` | Where the menu goes |
| `opened` | `pointer`, `hold`, `icon` or `keys` |
| `sincePress` | Milliseconds since the press |
| `pressedAt` | When the press was, in milliseconds on the steady clock |
| `card` | `false` for a window that isn't a card |
| `displays`, `workspaces` | Where it can go |
| `canMaximize`, `maximized` and others | What it can do, and its state |

`native/src/WindowMenu.cpp` lists every field and the actions of `perform`.

## The Board

A Board has an object of its own, for a dock or scroll bar that shows the row:

```text
path:      /Kadunce/Board
interface: co.goodinput.Kadunce.Board
board(output) -> bool
setBoard(output, on) -> what it did
step(which) -> bool
rail(output) -> JSON
slideTo(output, offset, rest) -> bool
goTo(output, column) -> bool
page(output, direction) -> bool
carryApplication(applicationIds, windowId)
boardState() -> JSON, for tests
signal railChanged(output, rail)
```

- `rail` gives the row's columns, the app each is for, its whole width and the
  part in view. It is empty when there is no row, or while one window fills the
  screen.
- `slideTo` moves the row to `offset`. With `rest` it stops at the nearest
  place.
- `goTo` brings a column into view and use. `page` moves one screen, `1` right
  or `-1` left.
- `carryApplication` is described in `REQUESTS.md` § Where a point leads.

## Typing in Spread

When you type in Spread, Search opens with your text. This applies while nothing
else has the keys, and to keys that type text without `Ctrl`, `Alt` or `Meta`.

```text
service:   io.github.carlsonjm.Tettegouche
path:      /Launcher
method:    typeToSearch(text)
```

Until Search has the keys, for at most a second and a half after the last text,
Kadunce sends what follows the same way. Nothing you type reaches the card
behind Spread.

Kadunce never starts the service. Without Tettegouche, typing in Spread does
nothing. If Tettegouche has no `typeToSearch`, Kadunce calls `toggleToType`,
which opens Search without the text.

## Input counts

`inputCounts` returns how many keys, clicks and touches each app has received
since Kadunce started. It never says which key or where. Counts are listed by
the `appId` of the focused window, or `desktop` if there was none. Shuffle's
wallpaper uses it to move with your typing. Reading resets nothing, so a reader
keeps the last totals and uses the difference. Only the programs in § Who may
call can read it.

```json
{"schema":"co.goodinput.kadunce.input-counts","version":1,"counts":{"org.kde.konsole":214}}
```

## Stuck notes from Gooseberry

Gooseberry, the notes app, can stick notes to a window. Spread draws them on the
window's card. Kadunce finds Gooseberry while it runs and never starts it.
Without it, Spread draws no notes and nothing else changes.

```text
service:   io.github.carlsonjm.gooseberry
path:      /StuckNotes
interface: io.github.carlsonjm.Gooseberry.StuckNotes
```

| Call or signal | When Kadunce uses it |
| --- | --- |
| `Windows()` | Gooseberry appears on the bus, a new sender signals, or Spread opens |
| signal `WindowsChanged(windows)` | It replaces everything Kadunce knows. Kadunce keeps no notes. |
| `Write(noteId, windowId, caption, app)` | You tap a note. The card opens with that note ready to type in. If the call fails, Kadunce uses `Show`. |
| `Show(windowId, caption, app)` | You tap a card's pile of notes. The card opens with its notes shown. |
| `StickTo(noteId, windowId, caption, app)` | You let a carried note go on another card |
| `Pause(paused)` | `true` as Spread opens or you pick up a window. `false` as Spread closes or the window lands. Errors are ignored. |

Kadunce never waits for these calls while drawing, and asks the bus not to start
Gooseberry.

### Matching notes to cards

- An entry belongs to a card when one of its `windowIds` is the window's UUID,
  with or without braces. `Write`, `Show` and `StickTo` send the UUID with
  braces, the title and the desktop file name.
- Kadunce reads each entry's count, whether its notes are `shown`, and whether
  they are `folded` into a dot.
- It reads each note's id, title and color, the top note first. Gooseberry may
  add its place, `x` and `y` in shares of the window, and its size, `width` and
  `height` in the window's pixels.
- A place that is missing, negative or unreadable leaves the note unplaced.

### Drawing them in Spread

- **A placed note** stands in the same place on the card, scaled with it and
  kept inside. The newest is on top. One that was never resized has Gooseberry's
  starting size. It moves with the card in every frame.
- **Unplaced notes** show as one small note at the card's bottom right, the same
  size on every card. It has the top note's color and first words. With several,
  the next one's edge and their count show too.
- **A folded entry** shows only its dot, at the top note's top right corner, in
  that note's color and with the count. Tapping it opens the top note. Holding
  it carries that note.
- Notes are drawn in full while Gooseberry shows them over the window, and faint
  while they are put away.
- Spread never moves or resizes a window for a note, and the Active card shows
  none drawn by Kadunce.
- Holding a note carries it to another card (`INPUT.md` § Spread).

### Hiding Gooseberry's own notes

While Spread is open, Kadunce doesn't draw the notes that Gooseberry shows over
windows, and holds back KWin's animations for them. It recognizes them as any
layer-shell surface of the program `gooseberry` that takes no keys or covers
less than its display. The quick note covers the display and takes keys, so it
still shows.

When Spread closes onto a card with notes, Kadunce keeps drawing them on the
card until Gooseberry's own stand there, or for at most 800 ms. Nothing then
slides or fades in late.
