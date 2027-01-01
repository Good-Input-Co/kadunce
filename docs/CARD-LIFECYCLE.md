# Card lifecycle

What happens to a window from the moment it becomes a card until Kadunce gives
it back. [INPUT.md](INPUT.md) lists the touch and key behind each change. Code
and other pages cite these sections by number.

By default every display that holds cards has a **Board**: its cards stand in
one row, and the display shows as many of them side by side as it has room for.

Two older layouts, **Solo** and **Connected**, come back when you set
`kaduncerc` `[Board] Always=false`, on every display without a Board of its own.
Passages marked **Board off** describe them.

## 1. Owners

Each window Kadunce can hold has exactly one owner:

| Owner | Who holds the window |
| --- | --- |
| **Native** | Plasma. Kadunce leaves it alone. |
| **Card** | Kadunce, as a card by itself: in use, in Spread, sleeping, or hidden behind what its display shows. |
| **Pane** | Kadunce, as part of a display's layout. |

- On a Board, every awake window in the row is a pane, also when it is out of
  view or behind the front of a Stack.
- **Board off:** a window is a card, or a pane of the one layout its display
  shows.
- Active, Spread and the other views in §4 are ways of showing a window. They
  don't change its owner.

## 2. Displays and workspaces

Each display has its own cards, Spread, Stacks and layout. A card belongs to the
display its window stands on.

### The Board

How many cards fit side by side depends on the size of the whole display in
logical pixels, not on the room its panels leave:

| Display | Cards side by side |
| --- | --- |
| Taller than wide | 1 |
| Wider than tall | At least 2 |
| Larger | One more each time every card would still be at least 1080 px wide, and at least three quarters as wide as it is high |

- The rest of the row waits out of view. The view turns by one card at a time.
- A place can also hold two cards, one above the other.
- A new window opens in a view of its own, or beside what is in view. You choose
  this for each display in Settings. If you don't, a display with room for more
  than two panes opens them beside, and so does one taller than wide. Changing
  it moves nothing already in place.

### Displays without cards

`kaduncerc` `[Spread] OtherDisplays=windows` keeps cards on the primary display
only, with one Spread that moves with it. The other displays show ordinary
windows, or one layout: a window dragged to an edge there arranges every window
on that display (`DECISIONS.md` § A display without cards organizes everything
it shows). This page calls it the windows setting.

The primary display is the one you chose, while it is attached. Otherwise it is
the touchscreen, or else the largest (never with `WithoutTouchscreen=false`).
The choice is `kaduncerc` `[Spread] Display`, and it follows a display whose
name changes.

### Solo and Connected

**Board off:** each display is sized Solo or Connected.

- **Solo** shows one card at a time, or a pair at most.
- **Connected** puts a card you pick into the display's layout, beside what is
  already there.

A display is Connected when it has room for more than two panes, unless you
choose (`kaduncerc` `[Sizing]`).

### Workspaces

Every virtual desktop has its own cards on every display. They start the first
time you visit it. Nothing you do on one workspace changes another, except
sending a window there (§9).

### Which display acts

A gesture acts on the display it happens on. A key acts on the first of these
that exists:

1. An open Spread, on the display in use first
2. The display with the focused window
3. The display KWin treats as current
4. The primary display

Search and new apps open on the display you last pointed at or touched. While
the on-screen keys are up, Search opens on their display.

## 3. Becoming a card

### Switching on

When you switch Cards on, in the tray or with `Meta+Esc`, every window that can
be a card becomes one, on every display, for the workspace shown. The window in
use stays in use. On a Board the others take places in the row, in the order
they stood. With the windows setting, only the primary display does this.

Kadunce takes all the windows or none: if one can't be prepared safely, every
window stays Native.

When a display holds no card, the next app window that opens or arrives there
becomes its first card.

### First edge entry

**Board off:** on a display with no cards, dragging a window to the top, left or
right edge makes it the Active card. Every other window there that can be a card
becomes one, hidden. On a display kept as windows, the first such drag starts a
layout.

### Eligible windows

Kadunce takes normal application windows on the current display and workspace.
These don't become cards:

- Panels, docks and desktop surfaces
- Tooltips, menus and temporary popups
- Dialogs that belong to another window
- Windows left out of task switching
- Windows on every workspace
- Screenshot captures, desktop portal dialogs and, on a Board, a finished
  screenshot
- Windows that keep their own size and float in the center
- Ownerless KDialog messages, centered in front until answered

Shuffle's start page, Settings and wallpaper window are cards like any app's.

A dialog follows its application's card:

- In front of that card or pane it floats at its own size.
- When the card is behind, the dialog waits hidden with it. In Spread it shows on
  the card.
- A dialog that opens out of sight marks its application as wanting attention. One
  you've already seen doesn't.
- While you use a dialog, its application is the one in use. The keys that move a
  card move it from its dialog too.
- Minimizing the application hides its dialog. Both come back together.
- Carried with its card, it lands in the same place on it, or in the middle if
  it is wider, and stays fully on the display.
- A dialog that names its application late, as Electron's do, follows it from
  then on.
- Switching Cards off gives waiting dialogs back.

## 4. What you see

### Active

The Active card is the card in use.

- On a Board it stands in view with the cards that share its view.
- **Board off:** one card fills the work area, and the display's other cards are
  hidden. A new window, once it has drawn, becomes Active over the previous
  card.
- Apps reopened at sign-in wait unseen until each is on its workspace and
  display. The one used last then shows.

When a panel takes room or gives it back, a Board or a layout is laid out again.

**Board off:** the Active card moves with the panel, as one picture, and its app
is asked for the new size once. When a hidden panel peeks in, the card moves at
its own size, and gives it room after six seconds. When the panel goes, the card
waits a moment before it grows.

### On-screen keys

The window you type into, or whose dialog you type into, ends above docked keys,
also when it fills the screen. It has its height back once they have gone. Other
cards don't change, and floating keys move nothing.

### Layout

The panes in view are shown. Nothing is shown on top of them, except a window
you gave back to the desktop (§7) or one that fills the screen. **Board off:**
the display's other cards are hidden.

### Spread

Spread shows every card and Stack on a display. A Stack's cards show their tops
inside its place.

On a Board, Spread is the row itself, drawn smaller. Every card keeps its place,
shape and neighbors. Tapping a card opens it. A new window closes Spread and is
the one in use. Leaving without a choice goes back to where you were.

With no card at all, Spread still opens, empty. A press off the panels closes
it.

**Board off:** Spread's entries are cards, Stacks and the display's layout.

- A Solo pair is one entry, drawn as the display shows it, when `kaduncerc`
  `[Spread] PairsAsOne` is true. It is true unless set while any display has a
  Board. Dropping one of its panes in a gap parts the pair.
- Otherwise each pane is an entry of its own, side by side in the layout's
  order, until you move one.
- Picking a card makes it Active. Picking a pane brings its layout back with
  that pane in use. A Stack that holds a pane's card fills the pane with its
  front card.
- A new window becomes the selected entry, and Spread stays open.

### Sleeping

A minimized window sleeps. It isn't shown on the display, and its place in the
row closes up. Spread draws it dimmed in that place, or at full strength while a
context line says it sleeps (`TETTEGOUCHE-CONTEXT.md` § Context-line claims).
`SleepingDimmed` overrides both. Selecting it wakes it (§7).

When you minimize the window in use on a Board, a card in view is in use next,
unless you had gone to another display's desktop.

### Desktop

On a Board, a window you give back to the Plasma desktop floats over the row,
which stays where it is. A window that fills the screen stands over the row
until you use another.

**Board off:** the display shows the desktop with only the window given back or
maximized. A full-screen card stays Active. The cards and panes are held aside
until you open Spread, choose a card or open an app. Asking for the window you
gave back shows the desktop again.

### Apps that size themselves

RuneLite, and the games and apps that Steam, Lutris, Heroic, Prism Launcher,
Bolt or Waydroid start, keep the size they choose. The launchers' own windows
are ordinary cards.

- Such a card stands at its own size in the middle of its place. It fills a
  place that is smaller.
- Maximized, it fills the work area. Restored, it goes back to its own size.
- Spread marks these cards.
- `kaduncerc` `[SizesItself]` sets this per app or per launcher. Search can set
  it for a window (`TETTEGOUCHE-CONTEXT.md`).

## 5. Laying cards out

### On a Board

A carried window's place depends on where you let it go:

| Where | What happens |
| --- | --- |
| The left or right of a card | It stands beside it and shares the view, if both fit. Otherwise it gets a view of its own on that side. |
| The top or bottom of a card | It stands above or below in the same place, if both fit. Otherwise it goes beside. |
| The middle of a card | The two trade places. Held there first, it joins that card's Stack. |
| The display's left or right edge | It stands beside the outermost card in view. Held there, the view turns. |
| The display's top edge | It fills the screen, and keeps its place in the row. |
| The display's bottom edge | It goes back to the Plasma desktop. |

- In Spread a held card can go to the same places, except the display's edges. In
  a gap, or let go while the row slides, it gets a view of its own.
- An app too large for a display is offered no place there.
- On a monitor, a card alone in its view can have any size. Let go at a side it
  takes that half, and near a corner that quarter. The next app takes the half
  left empty.
- On a display that holds three or more, a card alone stands in the middle, two
  places wide, until you size it.

The keys do the same (`INPUT.md` § Side by side). `Meta+B` never takes a layout
apart. With `Meta+Shift+Left` or `Right`, a lone card on a monitor first steps
through its places. At the end of the row, a card goes to the display beyond
(§8).

### Pairing at a side edge

**Board off:** on a display with cards and no layout, dragging a window to the
left or right edge pairs exactly two windows, the one you carry and a partner:

- You carry a window from the Plasma desktop: the partner is the Active card.
- You carry the Active card: the partner is the card that was Active just before
  it, or else the nearest one in Spread's order that can be a partner.
- In Spread, you carry a card or Stack onto the side third of the middle card:
  the two pair there. Dropped on its middle, they stack.

The carried window takes the side you let it go on, and its partner the other.
The partner doesn't change while you hold the window at the edge. With no
partner, the carried window becomes or stays the Active card. A pane carried
across its own pair keeps the split.

### Who can be a partner

**Board off:** a partner is an awake card on the same display and workspace, but
never one from the carried window's own Stack, a pane or a native window. An
Active card that leads a Stack brings the Stack (§6).

### Standing alone

**Board off:** the top edge, or `Meta+Shift+Up` on a pane, makes a window the
one card that fills its display, with its Stack. On Connected, the layout it
left waits in Spread.

### Meta+B

**Board off:** `Meta+B` lays out the display in use, or with the windows setting
the largest display without cards, else the primary.

- On Solo it pairs the Active card with a partner and keeps it on the left.
- On Connected every card gets a pane.
- On a display without cards it arranges every window there.
- If the display already shows a layout, it ends it. The windows stay cards.

### Layout rules

- A layout holds only windows it can show. On a Board, the whole row is the
  layout, and the view shows part of it.
- Each app's minimum size counts. A shape that can't satisfy them is skipped.
- A pane whose app is a little smaller than its place, such as a terminal,
  stays.

**Board off:** one limit applies to every way of adding a pane: two on Solo, and
on Connected as many as minimum sizes allow. The layout follows the work area's
proportions, and four panes make quarters. A window that doesn't fit leaves and
waits behind the layout, never over it.

### Arrivals at a live layout

On a Board, a new window opens right after the cards in view. Nothing already in
place moves or changes width for it.

**Board off:** the layout handles every arrival: a new window, a card you call
forward or one sent there. A new window shows once it has drawn.

- If the layout can grow, the arrival becomes a pane.
- A full Solo pair stays whole. The arrival becomes the Active card, and the
  pair waits as one entry in Spread.
- Any other full layout gives up one pane, the smallest place the arrival fits.
  That pane's window becomes a card. The other panes don't move.
- If no place fits, the arrival becomes the Active card and the layout waits in
  Spread.
- A card you let go at a side edge takes that side. While you drag, Kadunce
  shows which pane will leave.

### Making room while dragging

Hold a carried window still over a place, and the cards there move to show the
result. Nothing is placed until you let go.

### On Connected

**Board off:**

| Change | Solo | Connected |
| --- | --- | --- |
| You pick a card, or a window opens | It becomes Active. | One card fills the display, two stand as halves, and a third goes under the half that holds fewest. |
| You drop a window at a side | It takes its half. Without a partner, the open half offers your other cards. | A side's middle gives it full height. The lower or upper quarter puts it under or over that column. |
| The layout is full | See Arrivals above. | The pane used longest ago leaves, never the one you just placed. |

`Meta+Shift+Left` and `Right` swap a pane with its neighbor, else move it into
open room, else send it to the next display (§8). A full Active card on
Connected takes the half on that side first.

## 6. Stacks

A Stack is a pile of cards in one place of the row, with one card in front.
Stepping through it goes round and round and moves nothing else. When only one
card is left, it is an ordinary card again.

### Making a Stack

A window carried in from the Plasma desktop always becomes a card first. These
make a Stack or add to one:

- Drop a held card on another in Spread, once it has risen. On a Board, hold it
  over the middle first.
- `Meta+Shift+S` puts the card in use in front of the card used just before it,
  or of that card's Stack. Pressed again, it goes one place deeper.
- **Board off:** `Meta+Shift+S` on a pane joins the pane used before it. If the
  pane has a Stack, its title bars show and the card goes in where you let go of
  `Meta`.
- Table, from any workspace (`TABLE.md`).
- An app opened from a card, if you chose that (`REQUESTS.md` § Opened from a
  card).

### Ordering

Drag a card within its Stack, or use `Meta+Shift+PgDown` and `PgUp`, which keep
moving the same card.

### In a pane

Step a Stack, or close its front card, and the next card takes the same place.
Calling one of its cards brings that card forward. Hold a card over a pane, over
half of a pair in Spread or over the only card on a display, and it joins that
Stack in front.

### Leaving a Stack

Pull a card down in Spread, or press `Meta+Shift+U`, and it becomes a card just
after the Stack. The Stack keeps its place, and its next card comes to the
front.

**Board off:** on Solo, the card let go stays shown and the Stack waits in
Spread. On Connected, the two are laid out side by side. A pane's card gets a
pane of its own if there is room, or waits in Spread.

A Stack sent to another display or workspace goes whole (§8, §9).

## 7. Leaving and coming back

| It leaves by | It becomes | It comes back by |
| --- | --- | --- |
| Minimizing | A sleeping card | Waking it: into its old place |
| `Meta+Shift+Up` | A full card | `Meta+Shift+Down` or `Meta+Shift+B` |
| A pull down in Spread or `Meta+Shift+U` | A card of its own | Carrying it back |
| `Meta+Shift+Left` or `Right` past the end of the row | A card on the next display | The same keys back |
| `Meta+Ctrl+Shift+Left` or `Right`, or Table | A card on that workspace | The same keys, or Table |
| The bottom edge or `Meta+Shift+Backspace` | A window on the Plasma desktop | Dragging its title bar anywhere else |
| **Board off:** an arrival taking its place | A card in Spread | Itself, when the arrival leaves and you haven't used it, or when you call it outside Spread |
| Closing | Nothing | It doesn't (§10) |

### A pane leaving its layout

**Board off:** a pane that is taken out, minimized or displaced, or that no
longer fits, becomes a card and waits hidden in the Active card's place. Kadunce
keeps the record of where the window first stood, so switching off still returns
it there. If no display can hold a card, the layout keeps its panes.

### One remaining pane

**Board off:** when a Solo layout is down to one pane, that pane becomes the
Active card. On Connected, and on a display kept as windows, it keeps its place.

### Waking

A minimized window never wakes by itself. On a Board it goes back to its old
side and width, or beside its nearest old neighbor if that part of the row has
changed.

**Board off:** waking a pane from the dock or the task switcher puts it back in
its layout, if the layout still stands. With the same panes awake, the layout
returns as it was. Otherwise the window goes beside the pane it slept next to,
on the same side. If that pane is gone, §5 decides. A Solo pair ends when one
pane sleeps, so that pane wakes as the Active card. Picked in Spread, a sleeping
card wakes as Active, or joins the layout shown.

### Standing whole

A card made full with `Meta+Shift+Up` goes back to the side it left with
`Meta+Shift+Down`, even if the row has changed, while both cards stand alone.

### To the desktop

A window given back to the Plasma desktop leaves its Stack or layout. The key
does nothing in Spread. On a Board, minimizing the window and waking it also
makes it a card again. **Board off:** drag it to the top or a side edge.

### Cancel

A canceled drag returns the window as it was.

## 8. Between displays

A card moved to another display takes its Stack along in one step
(`ARCHITECTURE.md` § Transfer transaction). If the move fails, or the other
display can't take one of the Stack's cards, neither display changes.

On a Board, a carried card lands where you drop it, and one sent by key takes a
place in the row. A card that comes home gets its old side and width back,
unless you give it another place. The next two paragraphs are **Board off**:

Sent there, it shows in a layout there, else as its Active card. Sent
by `Meta+Shift+Left` or `Right`, it also pairs with a lone card there: the
Active card, or a single half standing beside the desktop. When that card fills
the display, the arrival takes the side facing the display it came from. A pane
the keys carried off remembers its side, and carried home takes it back, with
whichever card is then in front of its Stack.

Sized Solo, a display shows one card: one carried or sent there is that card,
Stack and all; carrying it off brings back the one before. It stays though its
application stops short (§5). Sized Connected, it plays cards into its layout.

### Unplugging a display

When you unplug a display, its cards join the row of a display that is left.
Cards that shared a view still share one, and Stacks stay whole. An app too
large for that display keeps its own size, from the top left corner.

When you plug the display in again, its cards go back to it, in the views they
had. These stay where they are:

- The other display's own cards
- A card you have moved to another display since
- A card you put into one of the returning Stacks

A new monitor starts empty. If another is missing, and at most one other display
is on, the new one takes the missing one's cards. When that one returns, it gets
back those you haven't used.

**Board off:** an unplugged display's cards wait in the Spread of the display
KWin moves them to, else the primary's. A display you plug in takes the cards
and panes of the display with the dock, and shows the one in use. It takes only
its own when it comes back within ten seconds, as the lid opens, or late at
sign-in.

## 9. Between workspaces

`Meta+Ctrl+Shift+Left` and `Right` send the card in use, or the middle card in
Spread, to the next workspace with its Stack. A card that shares its view goes
without the other one. You stay where you are, and the keys go to what is now in
front, or to the desktop. Only a window on the workspace shown can be sent.

Table moves cards and Stacks too (`TABLE.md`). On a Board, cards that share a
view move together in Table and share a view again there.

The other workspace takes the card at once, at the size it will show, and places
it as it would a new window.

## 10. Closing

Closing a window removes its card. The next card of its Stack takes the place.
Without a Stack, the row closes up or the layout fills the room.

**Board off:** closing the Active card opens Spread while cards remain.

After a display's last card closes, the next window to open there starts its
cards again (§3).

## 11. Giving everything back

Switching Cards off, in the tray or with `Meta+Esc`, does this for every window
Kadunce holds, on every workspace, exactly once:

- Restores its size and place, clear of room a panel has taken since. A window
  given back maximized keeps a normal size to restore to.
- Restores its display and workspace.
- Restores tiled, maximized, full-screen and minimized states. A window you
  minimized meanwhile stays minimized.

Giving one window back (§7) affects only that window. If KWin moves a card to
another display, that display takes it if it holds cards (§8). Otherwise only
that card is let go. **Board off:** a card is also let go when its app fills the
screen by itself.

### What is kept

Kadunce saves each Board for its display and workspace: the row, its widths, its
Stacks and which cards sleep. When Cards comes on again, or after a sign-in,
each window that comes back takes its old place. Places still empty are
forgotten 20 seconds after the last one was taken, or once you rearrange the
row. No window title is saved, only a two-character mark made from it.

**Board off:** cards, Stacks and layouts end when Cards is switched off. After a
sign-in, windows go back as in `REQUESTS.md` § Bringing apps back.

## 12. Rules that always hold

- One window has one owner.
- One display has at most one layout.
- Selecting a card never releases its neighbors.
- A gesture or key decides which side a window takes, never Spread's order.
- A change in how windows are shown never uses up or overwrites the record of
  where a window came from.
- Moves between owners follow `ARCHITECTURE.md` § Transfer transaction.
- A change that fails or is canceled leaves everything exactly as it was.
- A window reaches another display or workspace only when you, Table or KWin
  move it.
- A window returns to the Plasma desktop only when you give it back, when KWin
  lets it go (§11), or when Cards is switched off.
- Every way out of a place has a way back (§7).
