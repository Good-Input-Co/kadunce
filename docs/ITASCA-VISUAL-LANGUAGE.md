# Visual language

Itasca is the name of the design style that Kadunce, Tettegouche, Temperance,
Gooseberry, the Shuffle Keyboard, Split Rock, Shuffle and Output Browser share.
This page is the one main copy. Each of those projects points here and keeps a
short page for its special parts. A special part is built from the pieces here
and never sets a color, corner or timing of its own. Kadunce's special parts are
in § Kadunce geometry. How a part behaves is on that project's own pages.

## Principles

1. Quiet and made for touch. Shape explains what an object does before any words
   have to.
2. Our own bars and buttons are black and white. Color comes from apps, pictures
   and your Look, the color theme you choose in Shuffle.
3. No drop shadows. Depth is two thin lines on the object.
4. No text on the desktop. Words go in a card, a sheet or a panel.
5. A wider screen shows more information, never more features. A narrow screen
   drops extras before it squeezes the spacing.
6. Motion explains what changed. It never decorates, and never says that
   something finished when it didn't.
7. Never leave a person stuck: every screen has a way out.
8. One look on every screen: a 2× tablet and a 1.75× monitor read the same.
9. Every rule must look the same in our own programs, KDE apps in the Shuffle
   style, GTK apps, Plasma's artwork, the web and Output Browser. Use flat fills
   and thin lines. Leave out effects that only some of them can draw, such as
   blurred glows, grain and gradients. Glass is the one exception, because the
   system draws it.

## Colour

There are five families: grounds, ink, washes, lines and signals. Values are for
the dark scheme. The light scheme uses the same steps in reverse, with dark ink
on a pale ground.

| Ground | Dark | Light | Used for |
|---|---|---|---|
| Piano | `#141414` | `#F8F8FF` | Our own programs, app content, cards and sheets |
| Chrome | `#1C1C1C` | `#EEEEF4` | Title bars, toolbars and sidebars: one step above content |
| Raised | `#2A2A2A` | `#FFFFFF` | A filled control at rest |

Ink is **Ghost White** (`#F8F8FF`) on dark and Piano on light, in these
strengths:

| Ink | Dark | Light | Used for |
|---|---|---|---|
| Ghost | 100% | 100% | Main labels and icons |
| Soft | 95% | 95% | Large areas of reading |
| Secondary | 66% | 75% | Supporting labels |
| Hint | 53% | 62% | Placeholders and invitations at an edge |
| Disabled | | 55% | Controls you can't use |

A wash is a step of white laid over what is there. Never add a new gray.

| Wash or line | Value | Used for |
|---|---|---|
| Subtle | 8% | Separates information cards at rest |
| Hover | 13%, or ink at 8% in Light | The one hover everywhere, title bars too |
| Selected | 24% | The current row, result or option |
| Quiet line | `#333333` | Dividers |
| Strong line | `#5A5A5A` | An outline that must be seen, such as keyboard focus |

| Signal | On dark | On light | Means |
|---|---|---|---|
| Highlight | the Look's highlight (Ghost White out of the box) | | Active state, progress, sliders, a switch that is on, the pointer |
| Green | `#3DDC84` | `#137A3E` | Done |
| Yellow | `#F5B83D` | `#9A6700` | Needs a look, nothing broken |
| Red | `#FF6B6B` | `#C21F1F` | Failed, with the fix beside it |

- The accent and the highlight are the same color: your Look's Highlight.
- Each signal is one color, defined once. The ground picks its shade.
- A signal never works alone. It comes with an icon or a word.
- Every pairing has a contrast of about 5:1 or better, and the bright shades
  stay apart for colorblind eyes.
- Text on the Highlight uses whichever of the two inks reads better.
- Each Look has a main color that the grays lean toward, and a highlight
  borrowed from another Look. Windows always lean. Our own programs keep plain
  grays unless Color Shuffle is on. See-through islands take neither.
- On every Look the highlight reads as text at 4.5:1, and body text above 7:1.

### Terminal palette

For a terminal with the same look. Nothing in Shuffle sets it.

| Slot | Normal | Bright | Role |
|---|---|---|---|
| Black | `#141414` | `#5A5A5A` | Piano and the Strong line |
| Red | `#FF6B6B` | `#FFB5A8` | Red signal |
| Green | `#3DDC84` | `#7BE8AA` | Green signal |
| Yellow | `#F5B83D` | `#FFD27A` | Yellow signal |
| Blue | `#7AA7FF` | `#A5C3FF` | A soft blue that reads on black |
| Magenta | `#C49BFF` | `#DCC2FF` | Lavender |
| Cyan | `#5ED8F0` | `#9BE8F7` | Cyan |
| White | `#AFAFAF` | `#F8F8FF` | Secondary ink and Ghost White |

The background is solid Piano. Text and cursor are Ghost White, and a selection
is the Selected wash.

## Type

The typeface is Manrope everywhere. Size, weight and ink strength show what
matters most. Sizes are logical pixels.

| Role | Size | Weight | Ink |
|---|---|---|---|
| Large transition label | 22–26 | DemiBold | Ghost, short words only |
| Card or section title | 18–20 | DemiBold | Ghost |
| Main content | 16–17 | Regular or Medium | Ghost |
| Supporting detail | 13–14 | Regular or Medium | Secondary |
| Tiny state tag | 11 | Bold, lightly spaced | Rare, such as OPEN |
| System text in apps | 10 pt | Regular | Set the first time you set up Shuffle. You can change it. |

| Label in a control | Size |
|---|---|
| Pill | 13 |
| Tile name | 14, or 13 in a tray of groups |
| State line | 12 |
| Group label | 12 DemiBold, Secondary |

Use sentence case for headings, menus, buttons and settings, and lowercase for
the time of day (9:41 a.m.). Use capitals only for a tiny state tag. Names of
people, apps, files and songs keep their own casing.

## Space

Everything sits on a 4 px grid. Space inside a group is always smaller than
space between groups.

| Step | px | Used for |
|---|---|---|
| Hairline | 2 | Small optical nudges |
| Tight | 4 | Inside a cluster, and the least gap between two pills |
| Compact | 8 | Icon to label. Pills outside a cluster take 6–8. |
| Standard | 12 | Card padding and rows |
| Comfortable | 16 | |
| Section | 20 | |
| Surface | 24 | Inside a pop-up |
| Gutter | 10 (0–48) | Between cards, and between a card and the screen edge |

Touch targets are 40–44 px. A mark can be small, but its target can't. The one
exception is the title bar, at 30 px.

When room runs out, do these in order:

1. Measure the real width.
2. Keep the part you can act on, with its spacing.
3. Add the rest in order of importance.
4. Use all the width that is left before you shorten a word.
5. Drop optional information last.

Spare width goes after a finished group, never between its members.

## Shape

| Outline | Means | Corner |
|---|---|---|
| Pill | You press, choose, switch or filter it | Half its height. With only an icon on a square target, it may be a circle. |
| Paper | Something to read: windows, cards, rows, tiles, and keyboard keys | 8 px by default. You can change it. |
| Note | Floats above everything and closes: pop-ups, menus, alerts, the dock sheet | 12 px |

- Nothing but a pill is rounder than what holds it.
- A box may hold pills, and must look separate from them.
- A short label you can't press isn't a pill. A status isn't shaped like a
  button unless all of it can be pressed.
- One family of controls uses one corner. A highlight follows its object's
  outline, never a new corner.
- Controls next to each other share a center line. Previous, play and next form
  one tight cluster.

## Light and depth

How high a thing sits tells you what it does. Light always comes from above.

| Depth | Means | Drawn as |
|---|---|---|
| Raised | You press it: buttons, a chosen pill, a switch's knob | Raised ground, 1 px white 10% on top, 1 px black 35% below. Chosen: `#3A3A3A`. |
| Flat | You read it: cards, sheets, rows, windows | Its ground, nothing else |
| Sunk | You put something in: fields, switch and slider tracks | `#0E0E0E`, 1 px black 50% on top, 1 px white 6% below. In Light, one step below the ground. |
| Glass | A wall over what you can't use right now | Frost, drawn only by the system |

- Nothing casts a shadow. There is no glow, gradient or grain.
- A row of choices has no tray, track or well behind it. Options sit flat, 4 px
  apart, with more space around the group. The chosen one is a raised key.
- Glass is only for what you can't act on at that moment: the work behind
  Settings, the power question, Table and the end of the session, and the box
  where a carried window will land. Nothing at rest is glass.
- Your Look never changes depth. Color and light do separate jobs.

## States

A state changes as little as it can. A hover never combines a size change, a
strong wash, an outline and a color.

| State | Color | Shape | Motion |
|---|---|---|---|
| Rest | Transparent, or Raised when its edge must show | Its outline | None |
| Hover | The Hover wash, on every part | Same | 100–150 ms ease-out. A lone panel icon may grow to 1.06. |
| Pressed | A slightly stronger wash | Squeezes to 0.96 | 80–120 ms |
| Selected | Pills: a raised key. Rows: the Selected wash. A lasting active state: Highlight. | Same | Glides between options |
| Keyboard focus | Strong line | Follows the outline | 120–160 ms |
| Disabled | Less contrast, never looks selected | Same | None |
| Attention | A small Highlight mark or badge | Same | Purposeful, never looping |
| Success | Green check, only when the source confirms it | Same | Held 700–900 ms, then leaves |
| Error | Red ink and icon, the fix beside it | Same | None |

## Motion

Motion explains a state, a cause, a place or an end. It follows the system's
animation speed.

| Tier | Time | Used for |
|---|---|---|
| Immediate | 80–120 ms | A press, a tiny color change |
| Micro | 120–160 ms | Hover, focus, a switch filling |
| State | 160–200 ms | Showing and hiding, small swaps |
| Spatial | 220–280 ms | Drawers, cards, sheets, size and place |
| Confirmation hold | 700–900 ms | How long a success stays |

| Curve | Used for |
|---|---|
| Ease-out cubic | Arrivals, and anything settling under your hand |
| Ease-in-out cubic | Changes that can go back |
| Linear | Steady progress only |
| Springs | Physical movement only, never hover or text |

- Things leave a little quicker than they arrive.
- Move the container before its details. Keep a cluster together while it moves,
  and keep staggers under 60 ms.
- Every motion can be interrupted or reversed from where it is. Your hand always
  wins.
- Only the program that does the work says it is done. Never invent progress,
  success or failure.
- Reduced motion keeps the final position and a short fade, and drops travel,
  overshoot and stagger. Motion carried on from your hand keeps your hand's
  pace.
- Motion is never the only sign of a state.

## Icons

There are three families, each with one job. Never mix them in a cluster.

- **The Shuffle window set** is for window and card actions. Its marks are in
  Shuffle's `appearance/window-set/`, copied under the same `shuffle-*` names.
  Directions are single chevrons. An action on a thing is one lit piece over a
  faint one.
- **Lucide** is for every other action in our own bars and buttons. The version
  is Static 1.46.0, under the ISC license with its inherited Feather MIT notice.
  Marks are one color, rounded and tested at the size they are used, 14 px in
  title bars. Never use Unicode symbols as icons. Each repository keeps a fixed
  subset under the same names and loads no other repository's files.
- **The source's own icon** is for apps, files, weather and anything else that
  comes from somewhere else. It keeps its colors and look.

These marks stay exactly as drawn, and are never replaced with Lucide:

- Tettegouche's dot
- Temperance's animated bell, which is Lucide's bell redrawn for its clapper and
  slash, and its weather mark
- Kadunce's pearl card, which is also on the dock's Spread button

## Parts

Each part combines the sections above.

| Part | Shape | Color | Type | Size | Depth |
|---|---|---|---|---|---|
| Main button ("do this") | Pill | Ghost with Piano text, inverted in Light, on every Look | Medium | 40–44 tall | Raised, bottom hairline only |
| Second button (Later, Cancel) | Pill | Raised | Medium | 40–44 tall | Raised |
| Title-bar button | A bare mark in a 32 × 30 target | Nothing at rest. The Hover wash as a 24 px circle, on close too. | 14 px Lucide | 30 px bar | Flat |
| Mode pills | Pill | Chosen = raised key | Medium, or DemiBold when chosen | 34 tall | Raised |
| Search field | Pill | Sunk | Main content | About 40 tall | Sunk |
| Switch, slider | Pill track | Highlight when on, or as the fill | | | Sunk track, raised knob |
| List row | Paper | Subtle at rest, Selected when chosen | Main + supporting | Standard padding | Flat |
| Card, sheet, window | Paper | Piano, with bars on Chrome | Title 18–20 | Gutter 10 | Flat |
| Pop-up, menu, alert | Note | Piano | Title 18–20 | Surface 24 | Flat |
| Tooltip | Paper, always 8 px | Chrome, Quiet line | 12 DemiBold, detail Regular Secondary | 24 tall, 16 a further line, 8 at the sides | Flat |
| Where a window will land | Paper | Glass, no ring | | | Glass |

## Kadunce geometry

Kadunce's special parts, built from the sections above.

### Corners

Kadunce cuts every app window and dialog to the paper corner, without an
outline. That is 8 px unless you change it. It does this for cards, panes and
windows on the desktop, with any title bar. These keep their own corners:

- A window that casts its own shadow
- A maximized or full-screen window
- Every window, while the separate Rounded Corners effect runs

A window that leaves maximized or full screen stays square, without a keyboard
outline, for the 300 ms of KDE's animation.

### Gaps

The gap around the Active card is 10 px by default, from 0 to 48 px, the same on
every edge and display. Panes stand that far apart and that far from the
screen's edges. At 0, cards meet the screen's edges. There is no room left to
tap or swipe beside a card, and a hidden panel's strip lies over its edge.

### Settings

These keys are in kwinrc `[Effect-kadunce]`. Kadunce reads each one as it
changes, and the installed `kadunce/settings-keys` lists them:

| Key | Values | What it sets |
|---|---|---|
| `ActiveCardGutter` | 0–48 px, 10 unset | The gap around cards |
| `CardCornerRadius` | 0–30 px, 8 unset | The paper corner |
| `SleepingDimmed` | `true`, `false` | Whether every sleeping card in Spread is dimmed |
| `StackPauseMs` | 100–2000 ms, 250 unset | How long you hold a card to pick it up |
| `HoldPlaceMs`, `HoldStackMs`, `HoldEdgeMs` | 100–4000 ms. Unset, `StackPauseMs` for a place, and twice that for the others. | How long you wait over a place, a Stack or an edge |
| `CardShadow` | 0–1, 0 unset | The shadow windows cast outside Spread and Table |
| `EdgeSwipeLeft`, `EdgeSwipeRight` | A key combination, or `none` | What a swipe in from that side of a touchscreen presses |
| `PulledOutTab` | `pane` (unset), `stack`, `none` | A pulled-out tab stands beside its window, joins it in a Stack, or opens as usual |

With the Board off it also reads two that Settings doesn't offer. `StackBehind`
set to `none` hides the cards behind a Stack's front card in Spread.
`SpreadPeek`, from 0 to 1, is how far the cards beside the middle one show.

In `kaduncerc` `[Windows]`, `KeyboardOutline` shows the keyboard outline below.
It is `true` unless set. `KeyboardOutlineStyle` is `Soft` or `Accent`.

### Spread

- On a Board, the row of cards each display has by default, Spread draws the
  whole row, at 72% of its real size at most. If that would make it smaller than
  38%, it opens at 60% and slides. You can zoom from 22% to 90%.
- With the Board off, two entries show the middle card at 64% of the work area
  and the other at 54%. With three or more, every card is 54%.
- The chosen card has a ring on its edge: 2 px of the line ink at 55%. It meets
  the window without a seam, and turns with the front card of a Stack. It shows
  on light and dark windows. Search in the row has no ring.
- Opening Spread shrinks what is on the screen into its place in the row, panes
  side by side, while the other cards slide in.

### Where a window will land

- The place is a box of glass with the paper corner and no ring, under the
  window in your hand. What lies under it is blurred about 24 px, under a medium
  gray at 24%. Without blur it is filled with the Hover wash.
- On a monitor, turning the wheel changes the box's width at once, with no
  motion.
- Over a Stack there is no box. The window shrinks to 80% around the pointer and
  tilts 1.5 degrees in 150 ms, and straightens when it leaves. A card held in
  its own Stack in Spread marks its place with the filled box.
- A half left open offers the display's other cards, in Spread's order, once the
  first card is in place. Each picture is 240 px wide, at most 150 px tall and
  24 px apart, with its name below. The one under the pointer has a 24% ring. A
  line below says how to choose.
- A carried window never jumps. Canceled or refused, it glides home from your
  hand. Let go at the top edge or a side, it glides into its place.
- A pane that joins or leaves a layout glides too, and one that gives up its
  place fades there.

### Glass over a display

These frost everything under a display's panels, with the same glass and no
edge:

| What | How it behaves |
|---|---|
| Shuffle Settings | Fades in over 140 ms, and out over 300 ms once it has gone |
| The question before a restart, shutdown or sign-out | The same. KDE's own blur is held off, so the panels look the same as behind Settings. |
| Table | Frosts as far as your finger has pulled. Clears while it previews a card. Frosts nothing over Spread. |

Panels stand over the glass with their fades, also a fade that lies under the
windows. Settings asks for the glass with `frostBehind` on Kadunce's D-Bus
object. It lasts until the program stops asking or leaves the bus. The sheet for
the on-screen keyboard frosts nothing.

### The end of the session

Once you answer that question, the glass covers every display and its panels
while windows are given back and close. It darkens to black over a second, or in
150 ms with instant motion, so you never see the power go off.

A window that opens then, such as one asking to save, clears the glass until it
goes. The glass also goes, and windows become cards again, if:

- The sign-out is canceled.
- A window's question is left open.
- Nothing closes for four seconds.

Kadunce never takes Plasma stopping the session as a sign to go on
(`SessionEndHold.h`).

### The keyboard outline

When another window shows beside it on its display, the window you type into has
an outline just inside its edge. It follows the window's corner and fades in
over 140 ms.

- **Soft** is 1.5 px of the scheme's text at 26%, a little brighter than a
  window's edge in Dark and a little darker in Light.
- **Accent** is 2 px of the accent, or of the scheme's text if the accent is too
  close to its ground.

A lone window, Spread and a window in your hand have no outline.

### Search in Spread

Search settles into the row over 220 ms, which changes no final sizes. Dragging
shows only the first 18% of its way. The card beside it lifts 16 px and leans
less than a degree, then falls flat into the middle. The card on the other side
stays still.

### Stuck notes

These are Gooseberry's notes on a window, drawn on its card.

| Note | How it is drawn |
|---|---|
| Placed | In the same place on the card, scaled with it and never smaller than 64 by 44 px. Never resized, it starts 30% of the window wide, from 140 to 220 px, and 88 px tall. Corners shrink to 6 px, margins to 5 px and words to 9 px. |
| Put away | The same, at 60% |
| Never placed | One small note of 64 by 44 px on every card, 12 px inside the bottom right corner. It has the top note's color, a 6 px corner, a soft shadow and its first words in two lines of 9 px DemiBold. |
| Several, never placed | The next note's edge also shows 4 px above, a shade deeper. The count is 8 px at 65%, at the bottom right. |
| Carried | 136 by 88 px |
| Folded | A dot of 18 px in the top note's color, with a 1 px soft edge and the notes' shadow. The count is 11 px DemiBold, "9+" past nine. Its target is 44 px, at the top note's top right corner. It scales its place with the card, not its size. |

Notes are drawn on the window's picture in every frame, so they move with the
card.

## Review checklist

1. Does shape alone tell a control from information, and depth what it does?
2. Does every color come from a role, and every signal come with a word or icon?
3. Could every program draw it the same?
4. Does spacing show what belongs together, using the width before cutting?
5. Are hover, selection, focus and attention visibly different?
6. Can every motion be interrupted without jumping?
