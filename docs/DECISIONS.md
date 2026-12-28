# Decisions

Why Kadunce works the way it does, and what we tried or turned down. Look here
before you propose a different approach. What Kadunce does is in
[CARD-LIFECYCLE.md](CARD-LIFECYCLE.md), its gestures and keys in
[INPUT.md](INPUT.md) and its code in [ARCHITECTURE.md](ARCHITECTURE.md).

A few words used on this page:

- **Board:** a display's cards in one row, several in view at once. Every
  display has one by default. **Board off** marks a decision about the older
  layouts, which `kaduncerc` `[Board] Always=false` brings back.
- **Pane:** a window that stands in a layout, called Bento. A **card** is any
  other window Kadunce holds.
- **Card stage** and **desktop stage:** the two parts of the code that hold
  cards and panes.
- **Shuffle for Plasma:** the desktop that bundles Kadunce with other parts.
  Tettegouche is its search, Temperance its status bar and Gooseberry its
  notes app.

## Cards and Stacks

### Switching Kadunce on puts the tablet in cards

When you switch Kadunce on, every window becomes a card and the one you were
using stays in use. A display with no card left starts again with the next
window that opens there.

Every card stands in the Active card's place from the start, also one that was
maximized or that its app maximizes at sign-in. The maximized state goes in the
record of where the window came from.

**Why:** a window that still reaches the bottom of the screen keeps panels
opaque if they watch for windows touching them, as Shuffle's do.

**We decided against:**

- Opening Spread first. It costs a tap after every sign-in.
- Making panels ignore the cards behind the Active card.

### A Spread on every display

Every window is a card on every display, and each display has its own Spread,
Active card and Stacks. A card belongs to the display its window stands on.

- A card you move to another display takes its Stack along in one step.
- A display you plug in takes the dock display's cards, so docking moves
  everything.
- The primary display is the one you chose, else the touchscreen, else the
  largest. It takes the cards of a display that goes away.
- Kadunce finds the touchscreen's display by where KWin puts touches, never by
  name. If there are two, the built-in one counts.

**Why:** no card waits on a display that doesn't show it, and each display's
Context Bar, the line that names the card in use, can describe that display.

**We decided against:**

- One Spread with every display's cards. Cards changed home as they moved.
- Cards on a touch display only. `[Spread] OtherDisplays=windows` still gives
  you that in one step.

### A display without cards organizes everything it shows

This applies with `[Spread] OtherDisplays=windows`. A window dragged to an edge
arranges every window on that display. One with no room waits in the dock and
comes back when there is room. It never moves to another display by itself. An
app too big for every place takes the Active card's size, because an app you
just opened has to appear.

**Why:** windows pile up on a monitor under a mouse, and the useful thing is to
arrange the pile in one move. On a tablet you name each window you pair.

**We decided against:**

- Putting the overflow on another desktop, or sending it to the tablet.
- Pairing on the monitor.

### A display shows cards or the desktop, never both

**Board off:** a window you let go at the bottom edge lands on the Plasma
desktop, and the desktop is shown with it. The other cards wait in Spread. On a
Board the window floats over the row instead.

**We decided against:**

- Leaving windows over cards in this mode. The on-screen keys, the dock and
  Spread all assume there are none.
- Letting only the last card leave.

### Spread opens with nothing open

An empty Spread stays open until you close it.

**Why:** some panels show only with Spread, and you can reach them this way.

**We decided against** closing it at once.

### How a pair stands in Spread

On a Board, Spread is the row itself, so two cards that share a view stay beside
each other.

**Board off:** a pair on a Solo display is one entry, drawn as the display shows
it. Any other layout shows each pane as a card, side by side in the layout's
order until you move one. A card's name also lists the panes beside it, or the
cards behind it in its Stack. Choosing one brings the layout back as it was, and
a pane its app moved meanwhile goes back to its place.

**Why:** as two cards, a pair looked like two windows and took two steps to
pass.

**We decided against** two cards with an outline around both. They still take
two steps. For now, a pane that leads a Stack is still drawn as a separate card.

### A Stack is a ring that keeps its room

Stepping sideways from an open card in a Stack goes round that Stack, never on
to the next card in the row. Spread or the dock takes you out of it. Every Stack
keeps the room its fanned cards need, so the row moves only under your finger.

**Why:** you chose to put those cards together.

**We decided against** moving on past the end of a Stack, and centering the row
again after each step.

### A window from the desktop never lands in a Stack

A window you carry in from the Plasma desktop becomes a card, never part of a
Stack. Stacking it is a second move.

**Why:** the window has to become a card first anyway.

### Opened windows join by ticket

An app opened from a card joins that card only when its launch carried the
card's ticket (`REQUESTS.md` § Opened from a card).

**We decided against** guessing from timing.

### A dialog waits with its application

A dialog belongs to the app that opened it. It is never a card or a pane. If its
app isn't in front, the dialog waits, hidden and without focus. The app is marked
as wanting attention until you've seen the dialog.

The mark is Plasma's standard one, so Kadunce and whatever shows it don't depend
on each other. In Shuffle it shows as something still going on, not as a
notification.

**Why:** bringing the app forward would let any app interrupt you. A dialog can
go unnoticed this way, so the app is marked.

### Apps a launcher starts size themselves

Games and Android apps keep the size they choose (`CARD-LIFECYCLE.md` § Apps
that size themselves).

**We decided against:**

- Guessing which apps to leave alone. The guess fights the app.
- Keeping a size the app asks for when it is told to maximize.

### Table is required and uses virtual desktops

Every virtual desktop keeps its own cards and layouts (`TABLE.md`).

**We decided against** KDE's separate desktops for each display. With them, a
window moved to another display changes desktop.

### Table is tabs pulled from the top edge

How far you pull picks a workspace or a card, and sliding sideways picks which
one. You can reach any window in one stroke.

**We decided against:**

- Small Spreads for each workspace
- KDE's Overview with a new look
- A list with submenus
- A diagonal stroke from the edge

## Side by side

### A side snap admits one card; Bento needs two named windows

**Board off:** a window becomes a pane only because a gesture named it: the one
you carry and one partner. If there is no partner, the carried window becomes an
ordinary Active card. There is never a layout of one made this way.

**Why:** one snap used to fill every free place from whatever was open. Kadunce,
not you, chose the windows, and the ones that didn't fit had no proper place.

### Your last card is the partner, and you choose the side

**Board off:** the partner is the card you used just before. The carried window
takes the side you let it go on, and the partner the other. If there is no such
card, Kadunce looks along Spread's row, and goes round at its ends.

One function decides who can be a partner. A pair or a Stack is broken up only
by a partner you named, never by one Kadunce found.

**We decided against:**

- The neighbor in Spread first. Nobody could predict it from the screen.
- Keeping the partner on its side in Spread. A window dragged right could land
  left.

### `Meta+B` acts on the display you are using

`Meta+B` acts on the display in use (`CARD-LIFECYCLE.md` §2). **Board off:** on
a display with cards it names one partner, as a side snap does.

**Why:** it used to act where the pointer was. On a tablet that is wherever you
last left it, perhaps on a display you aren't looking at.

### A display presenting a layout answers every arrival with the layout

A window never shows on top of the panes in view (`CARD-LIFECYCLE.md` §5). It
stays unseen until it has drawn at its new size, for 150 ms at most.

**Board off:** on a Solo display a new window never takes half of a full pair.
It becomes the Active card, and the pair stays one entry in Spread. On other
displays it can take a pane, and the window it replaces waits in Spread. The
layout always steps back into Spread before a new card shows.

**We decided against:**

- Drawing the new window over a full layout.
- Giving it half of the pair. Every app opened from the dock broke a pair chosen
  by hand.

### A new window takes one place, and only the window there leaves

**Board off:** when a full layout gives a place to a new window, only the window
in that place leaves. If the new window fits in either pane it takes the
narrower, so a small tool never replaces the large window. A side you chose by
hand comes first.

What a display holds, and has room for, decides what happens there. Its name
never does.

**We decided against:**

- Arranging the whole layout again. It moved two windows when you asked for one.
- Doing this on external displays only, by guessing from the display's name.

### A big display adds cards to its layout

**Board off:** a display with room for more than two panes is Connected. It
shows one card, then halves, then a third under one half. When it is full, the
pane used longest ago leaves.

**We decided against** three strips side by side.

### A window that doesn't fit becomes a card

A window that Kadunce holds and can't show right now is a card. There is no
fourth place for it. If no place fits it, it moves to a display that holds
cards, where you find it in Spread.

**Why:** a list of leftover windows used to belong to a layout, and no part of
the code was responsible for them.

**We decided against:**

- Keeping the list and teaching every change to update it.
- Giving the window back to Plasma. An ordinary window would then stand inside a
  display that Kadunce lays out.

### A layout that can't fit every window refuses

If a layout can't fit every awake window it holds, it refuses. The caller then
makes one window a card and tries again. The layout code only reports. It never
drops a window or decides which side gives way.

A window that leaves this way does so while the layout still holds it. Its card
keeps the record of where it stood before the layout, not of its pane.

**We decided against** laying out what fits and reporting the rest. That is the
leftover list under another name.

### A layout ends into card ownership, never into Plasma

**Board off:** when one pane remains on a Solo display, it becomes a card
(`CARD-LIFECYCLE.md` §7). Where no display can hold a card, the layout keeps its
one pane.

**Why:** a window returns to the Plasma desktop only when you give it back or
switch Kadunce off (`CARD-LIFECYCLE.md` §12).

### The top edge does the same for panes and cards

Letting any window go at the top edge makes it a full card (`CARD-LIFECYCLE.md`
§5).

**We decided against** separate rules for panes and cards.

### A layout holds only the panes you see

**Board off:** a layout holds only the panes you can see. A pane that is
minimized leaves as a sleeping card. The layout keeps it only where no display
can hold a card, because its record would otherwise be lost. No pane can be
picked as a partner, so a new pair never takes a window from the layout in view.

On a Board the layout is the whole row, so it holds the cards out of view too.

**Why:** you look elsewhere for a window you can't see.

### Two panes on a display 1280 px wide

**Board off:** code for placing a third pane by finger is switched off by
`BentoContactGrammarPaneCap`. Before raising it, decide which window takes which
place, also on an upright display, and bring back the tests of the removed
`column-runtime` scene.

## Displays

### Each display has its own layout

Each display has its own layout (`ARCHITECTURE.md` invariant 6). Changing one
never disturbs another you are still reading.

**We decided against** one layout across all displays. Every gesture on the
tablet would then move windows on the monitors.

### A display coming or going keeps Spread's cards on its display

KWin moves windows when a display is plugged in, unplugged or moved. Kadunce
waits until KWin has finished:

- A card KWin moved away from its display goes back.
- A window KWin moved onto a display with cards becomes a card. The one you used
  last is in use, and the others wait behind it.
- An app that responds late can move its window again, so Kadunce checks once
  more.

**We decided against** accepting KWin's move and letting the card go.

### A placement that does not settle sheds; it does not go back to Plasma

A layout asks each window for its place once, then reads where it stands. If a
window moved itself meanwhile, the layout asks once more. A window that still
doesn't fit becomes a card, and the other panes stay. A window smaller than its
place covers nothing, so it stays.

**We decided against** giving the whole layout back to the desktop.

## Input

### Spread gives every move one meaning

In Spread, each direction does one thing: sideways moves the row, up closes,
down takes a card out, holding picks it up and tapping opens it.

- A pair drawn as one entry never closes with a flick, because it can hold up to
  eight apps.
- Spread has no window menu.
- On the middle Stack, a slow stroke steps through its cards and a quick one
  moves the row.

**We decided against:**

- A long sweep to change the order, and turning pages by waiting at the edge.
- A shorter sweep. Two moves told apart by distance need a gap your hand can
  feel. This passed every automated test and failed by hand.

### A swipe from the bottom edge opens Spread, not the keys

One finger up from the bottom edge opens Spread, and it follows the finger.
Three fingers down open Spread too, and three up open Table. Pulling from the
top edge is still the main way into Table, because three fingers are easy to put
down by accident while scrolling.

The on-screen keys come from a text field, or from the keyboard's entry in the
tray. That entry goes through Kadunce, so that it counts as your request.

**We decided against:**

- Bringing the keys with a swipe from the bottom edge. That opens Spread.
- Keys that follow the finger. The keyboard would have to talk to Kadunce for
  every frame.
- Starting the swipe over the dock.

### Kadunce's keys sit on Meta and are never written

Kadunce reads its keys ahead of KDE's shortcuts, only while it runs, and never
saves them in KDE's settings. It takes the arrow keys only while cards or a
layout show.

`Meta+Shift+S` stacks, as in the COSMIC desktop. `Meta+Esc` belongs to the tray
program and is registered with KDE, so it works while Kadunce is off.

**We decided against** registering the other keys with KDE, and `Ctrl`, which
belongs to apps.

### KDE's Overview is set aside while Kadunce runs

Kadunce unloads KDE's Overview while it runs, with its three-finger gestures,
`Meta+W`, `Meta+G` and the corner. It loads Overview again when it stops, unless
you had turned it off. Swiping sideways with three fingers to change desktop is
part of KWin and still works.

**We decided against:**

- Sharing the gestures. KWin runs everything registered for a swipe.
- Taking Overview's gestures one at a time. KWin has no way to do that.

### One gutter on every edge

The Active card and a layout keep the same gap on all four sides. The on-screen
keys never change it.

**We decided against** a double gap at the bottom. The dock already reserves its
room.

### The pointer shows what a gap does

The pointer's shape shows what a press in the gap will do. A touch lets the
pointer go, because KWin finds no window under a finger while Kadunce holds it.

**We decided against** an arrow everywhere. It hid the gap that turns to the
next card.

### Edge swipes type on Kadunce's own keyboard

A swipe from a side edge presses its key on a virtual keyboard that Kadunce adds
to KWin's input.

**We decided against** a separate helper program that fakes input.

### The Active card makes room for the keys

The on-screen keys reserve no room for other windows. The Active card you type
into gets shorter and ends one gap above them.

- While the keys move, the card is drawn above them in every frame. Its app is
  asked to resize once.
- Only visible keys that type into the card or one of its dialogs make room.
- Cards keep the room they had when the keys came, until the dock is back.
- Kadunce switches off KWin's `OverlayVirtualKeyboardOnWindows` while it runs.
  KWin's way of lifting the window would fight with this one.
- KWin moves only windows that touch an edge that moved, so Kadunce places the
  Active card again after a panel changes its room.

**We decided against** sliding the card up to the text cursor. It left the text
box covered.

### The keyboard comes up for the text, not for focus

The keys come up only when you ask: tap a text field, or tap Keyboard in Control
Center or the tray. If an app focuses a field without your tap, Kadunce puts the
keys away again and the dock stays.

- The tap that opens a card in Spread doesn't count as a tap in its text.
- A tap that dismisses the keys counts from the moment they start to go.
- After you type on an attached keyboard, taps bring no keys for 10 minutes, or
  until it is removed or the tablet leaves its cover.

**We decided against:**

- A time limit after the tap. It failed with slow apps.
- Never showing keys while any keyboard is connected. The receiver of a wireless
  mouse counts as one.

### The dock steps aside for the keys

The dock gives up its room while the keys are on the screen, not as soon as they
are asked for.

**Why:** KWin puts the keys at the bottom of the room that panels leave.

## Drawing

### Corners come in three tiers

Windows and cards have 8 px corners by default, notes 12 px, and buttons are
pills. The rule is in `ITASCA-VISUAL-LANGUAGE.md` § Shape.

**We decided against** 10 px for windows and cards.

### Depth is a flat fill and two hairlines

Every program can draw this the same way. The rule is in
`ITASCA-VISUAL-LANGUAGE.md` § Light and depth.

**We decided against** glows, gradients, grain and cast shadows.

### Kadunce trims window corners itself

The effect that cuts cards also cuts windows (`ITASCA-VISUAL-LANGUAGE.md` §
Kadunce geometry).

**We decided against** a second effect for this. KWin updates break it.

## Inside the code

### Cards and panes are held side by side

The card stage holds cards and the desktop stage holds panes, on the same
display at the same time. Neither lets go of the other's windows.

**We decided against** one of them holding the whole display in turn. Starting a
layout then gave every card back to Plasma.

### The Active card is remembered while Spread is open

**Board off:** the Active card stays remembered while Spread is open. It is the
partner when you carry another window, and the place the search for a partner
starts when you carry the Active card. The record is one window's identity, and
ends when that window stops being a card.

### One check sees all three owners

A window belongs to Plasma, the card stage or the desktop stage.
`CardOwnership.h` reads both stages and checks in one place that each window has
one owner. It reports a fault and never repairs it, because the fault is in the
code that caused it.

### A window can change owner in six ways

Three owners allow six moves between them. `CardOwnershipLedger` accepts only
those, and refuses a move to the owner a window already has. A caller that
forgot to update a stage therefore shows up. The ledger reports and never
repairs.

### Not every prepared change moves a window to a new owner

Kadunce prepares five kinds of change ahead of time. Only two, adding a card and
removing one, change a window's owner. Putting a card into a Stack changes
grouping, a prepared drop holds a place, and a carry's source only says where a
window came from.

### A ticket holds the change, not a copy

Before a change, Kadunce tries it on a copy and keeps only the difference,
called a ticket. Carrying out the ticket applies that difference to the live
state. A ticket that names a partner names a window, so it can't act on a
different one after you move along the row.

**We decided against** keeping the copy in the ticket. It would undo whatever
you selected or scrolled meanwhile.

### Two revisions, because a ticket and a preview fear different changes

`revision()` counts every change. `ownershipRevision()` counts only changes to
which cards there are, their order and their Stacks. Adding and removing a card
use the second, so browsing doesn't cancel them. Putting a card into a Stack
uses the first, because it names a card you see. This is safe only because a
ticket holds no view.

### A pane pushed out arrives as a hidden card

A window you carry in becomes the Active card. A pane pushed out of a layout
becomes a hidden card and is not selected, because the layout is still showing.
`admitDisplacedPaneAsHiddenCard` does only that.

If the display has no cards yet, a pushed-out pane opens Spread there. A new
window that a layout refused becomes the Active card.

**Why:** the first way made the window grow over the layout.

### A minimized pane arrives asleep

A minimized pane becomes a sleeping card. It isn't woken, selected or placed.
`isCardWindow` says what Kadunce can show, so this path asks instead what it can
hold.

The window's record is read before it leaves, because the desktop stage refuses
to read it for a minimized window. Without it, switching off would minimize a
window you had woken.

### The destination accepts before the source lets go

A move between owners starts at the destination (`ARCHITECTURE.md` § Transfer
transaction). Only the destination knows its display, minimum sizes and state.

**We decided against** starting at the source. It would have to undo its work
after a refusal, and that isn't reliable once windows have been resized.

### Planning is not a workspace change, and a transaction reads before it claims

A carry remembers a counter in the desktop stage and is stale when the counter
moves. Trying a plan on a copy doesn't move it. A change reads the carry first
and takes its turn after.

**Why:** a pane leaving a layout once refused the very carry it belonged to. A
test that replaces such a check doesn't cover it, so prepare a real carry.

### One file fixes the order of a handoff

`OwnershipHandoff.h` fixes the order of steps that must not be swapped:

- State is published before a window is placed.
- The record is taken after the move to a display and before Kadunce sets a
  size.
- The drawn copy goes before a layout comes back.

Tests check the order you can observe, never where a call stands in a file.

## Installing and safety

### The tray control is mandatory

The switch that turns Cards off lives in a separate program (`ARCHITECTURE.md` §
Safety and teardown). Every build that is tested or shipped must have it. It may
leave the screen with the dock while the keys are up.

**Why:** you need it most when the effect won't load. The effect can't rescue
itself, and no test of the effect can replace a test of the switch.

### Kadunce remembers where apps stood, not its cards

Kadunce forgets its cards, Stacks and layouts when it stops. Across a sign-out
it keeps only where each app stood. Core, Split Rock's background program, can
ask for those places and start the apps, and each app's first window goes back
(`REQUESTS.md` § Bringing apps back).

**We decided against:**

- A service that keeps the cards.
- KDE's session restore alone. It knows nothing of cards, pairs and displays.
- Starting apps from inside KWin.
- Keeping window titles.

### Only its sister programs control Kadunce

Calls that act on windows are accepted only from Kadunce's sister programs
(`TETTEGOUCHE-CONTEXT.md` § Who may call).

**We decided against:**

- Accepting any caller. Any program could then take the focus.
- A secret token. Any program could read it.

### Checks guard the names other programs read

`tests/verify-source.sh` rejects old names and allows two that installed copies
depend on. That stops an old name from coming back, but not a rename of a value
other programs read. So the check also makes sure that every value a test
expects is one the source can report.

**Why:** a cleanup once renamed `cardLine` inside three tests, which then waited
for a value Kadunce never sends.

### A packaged install gets a working plugin from the package manager

KWin's plugin interface changes between releases, so a Plasma update can stop
Kadunce loading. That is safe: KWin skips the plugin, and the tray switch and
desktop still work. The everyday install is therefore meant to be a package from
a pacman repository of ours, built for each KWin release, so the fix comes with
your system updates.

**We decided against** relying on the guided repair every time. It needs a full
set of build tools on every computer.

## Shuffle's other parts

Choices in Shuffle that Kadunce depends on.

### The platform's answer wins where it has one

If Plasma already has a way to do something, Shuffle uses it. New gestures are
only for cards, Spread, Bento and Table. The Shuffle Dock does everything
Plasma's Icons-only Task Manager does, with the same right-click menu, also by a
long press. A feature it lacks is a bug. One dock lists every display's windows
on the current desktop, and a pinned app opens on that desktop.

**We decided against** holding an icon to pin it, and a dock on every display.

### The Shuffle Keyboard uses the system's input method

The Shuffle Keyboard handles its layout, size, editing gestures and trackpad.
KDE, KWin or another established input system handles languages, key maps and
typing into apps. We write an input engine only as a last resort.

### The latched trackpad is the pointer

The keyboard's trackpad is a latch at the end of the space bar, which keeps the
keys up.

**We decided against** sliding on the space bar. Its clicks put the keys away.

### The Hide key puts the keys away

The keys go with the Hide key in their layout. Neither the keys nor the dock
have a handle, and the keys' height is fixed.

**We decided against** a handle that puts the keys away, and a strip that sets
their height.

### The install leaves a person's own applications alone

Shuffle styles what Plasma draws and the settings KDE and GTK share. It doesn't
change your terminal or browser.

**We decided against** installing a palette for the Ghostty terminal. It is a
reference in `ITASCA-VISUAL-LANGUAGE.md` § Terminal palette.

### Title bars and toolbars are one step lighter

Title bars, toolbars and sidebars are one step lighter than the content, as one
frame around it. The rule is in Shuffle's `docs/APPEARANCE.md`.

**We decided against** a black title bar over lighter toolbars.

### Ghost White is the highlight out of the box

Shuffle highlights in Ghost White until you set an accent color. The rule is in
Shuffle's `docs/APPEARANCE.md`.

**We decided against** teal.

### Files is the file manager

With Shuffle installed, its Files app opens every folder, also from Plasma's
drive pop-up and "Show in folder". Dolphin opens what Files can't browse. The
rule is in Tettegouche's `docs/FILES-CONTRACT.md` § Answering as the file
manager, and Shuffle's `install-file-manager.sh` switches it on.

**We decided against** Dolphin for this. It opens a folder window beside your
work.

### Shuffle Lock shows nothing from the session

The lock screen shows only the time, the password field and the keyboard's
handle. The rule is in Shuffle's `docs/LOCK-CONTRACT.md`.
