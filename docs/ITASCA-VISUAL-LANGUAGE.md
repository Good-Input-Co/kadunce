# Visual language

Itasca is the visual language of the suite: Kadunce, Tettegouche, Temperance,
Gooseberry, the Shuffle Keyboard, Split Rock, Shuffle, Output and Mail. This
sheet is its one core copy. Every repository that draws anything points here,
and keeps one short local page for its own special parts; a local part is
built from these pieces and never sets its own colour, corner or timing.
§ Kadunce geometry is Kadunce's local page. How each part behaves is set by
its own interaction documents, not here.

Every rule lives in one layer, and each layer answers one question:
Principles (what it should feel like), Colour (which colours, what each
means), Type, Space, Shape (what an outline says it does), Light and depth,
States, Motion, Icons, and Parts (each part named as a pick from every layer).

## Principles

1. Quiet, spatial and made for touch. Shape explains what an object does
   before any words have to.
2. Our own chrome is black and white. Apps, pictures and the person's Look
   bring the colour.
3. No drop shadows. Depth is two hairlines on the object itself.
4. No text on the desktop itself. Words live in a card, a sheet or a panel.
5. Width reveals information, never capability. A narrow screen drops extras
   before it crushes spacing.
6. Motion explains what changed. It never decorates, and never claims
   something finished that didn't.
7. Never leave a person stuck: every screen has a way out.
8. One look on every screen: a 2× tablet and a 1.75× monitor read the same.
9. The weakest layer sets the style. Every rule must draw the same in the
   suite's own surfaces, KDE apps under the Shuffle style, GTK apps, Plasma's
   artwork, the web and Output: flat fills and hairlines. Effects only one
   layer can draw (blurred glow, grain, banding gradients) are out; glass,
   drawn only by the system for walls, is the one exception.

## Colour

Five families: grounds, ink, washes, lines and signals. Values are the dark
scheme; Light lays the same steps in reverse, dark ink over a pale ground.

| Ground | Dark | Light | Used for |
|---|---|---|---|
| Piano | `#141414` | `#F8F8FF` | The suite's own surfaces, app content, cards and sheets |
| Chrome | `#1C1C1C` | `#EEEEF4` | Title bars, toolbars and sidebars: one step above content |
| Raised | `#2A2A2A` | `#FFFFFF` | A filled control at rest |

Ink is always **Ghost White** (`#F8F8FF`) on dark and Piano on light, at a few
strengths: Ghost for main labels and icons; Soft (95%) for large reading
surfaces; Secondary (66%, 75% in Light) for supporting labels; Hint (53%, 62%
in Light) for placeholders and edge invitations; Disabled 55% in Light.

Washes are steps of one white laid over a surface, never new greys: Subtle 8%
separates information cards at rest; Hover 13% (ink at 8% in Light) is the
one hover everywhere, title bars included; Selected 24% marks the current
row, result or option. Lines: Quiet `#333333` for dividers, Strong `#5A5A5A`
for an outline that must be seen, such as keyboard focus.

| Signal | On dark | On light | Means |
|---|---|---|---|
| Highlight | the Look's highlight (Ghost White out of the box) | | Active state, progress, sliders, a switch that is on, the pointer |
| Green | `#3DDC84` | `#137A3E` | Done |
| Yellow | `#F5B83D` | `#9A6700` | Needs a look, nothing broken |
| Red | `#FF6B6B` | `#C21F1F` | Failed, with the fix beside it |

Accent and highlight are one thing: the Look's Highlight. Each signal is one
colour defined once; the ground picks its shade, so changing a signal changes
both modes. Every pairing reads at about 5:1 or better, the bright shades stay
apart for colour-blind eyes, and a signal never works alone: it comes with its
icon or word. Text on the Highlight is whichever of the two inks reads better.

Each Look brings a main colour the greys lean toward and a highlight borrowed
from another Look. Windows always lean. The suite's own surfaces keep plain
greys unless Color Shuffle is on; islands are see-through and take neither.
The highlight reads as text at 4.5:1, body text above 7:1, on every Look.

### Terminal palette

For a terminal that wants the same look; nothing in the suite changes a
terminal's colours. Each slot comes from a role above.

| Slot | Normal | Bright | Role |
|---|---|---|---|
| Black | `#141414` | `#5A5A5A` | Piano; strong line |
| Red | `#FF6B6B` | `#FFB5A8` | Red signal |
| Green | `#3DDC84` | `#7BE8AA` | Green signal |
| Yellow | `#F5B83D` | `#FFD27A` | Yellow signal |
| Blue | `#7AA7FF` | `#A5C3FF` | A soft blue that reads on black |
| Magenta | `#C49BFF` | `#DCC2FF` | Lavender |
| Cyan | `#5ED8F0` | `#9BE8F7` | Cyan |
| White | `#AFAFAF` | `#F8F8FF` | Secondary ink; Ghost White |

The background is Piano and solid; text and cursor are Ghost White over Piano;
a selection is the Selected wash under Ghost White.

## Type

One family, Manrope, everywhere; hierarchy comes from size, weight and ink
strength. Sizes are logical pixels.

| Role | Size | Weight | Ink |
|---|---|---|---|
| Large transition label | 22–26 | DemiBold | Ghost, short words only |
| Card or section title | 18–20 | DemiBold | Ghost |
| Main content | 16–17 | Regular or Medium | Ghost |
| Supporting detail | 13–14 | Regular or Medium | Secondary |
| Tiny state tag | 11 | Bold, lightly spaced | Rare, such as OPEN |
| System text in apps | 10 pt | Regular | Set at first Set up; the person can change it |

Labels inside controls stay a step below content: pill labels 13, tile names
14 (13 in a tray of groups), state lines 12, group labels 12 DemiBold in
Secondary. Sentence case for headings, menus, buttons and settings; lowercase
for the day period (9:41 a.m.); capitals only for a tiny state tag. Names of
people, apps, files and songs keep their own casing.

## Space

Everything sits on a 4 px rhythm, and space inside a group is always smaller
than space between groups: Hairline 2 (optical nudges), Tight 4 (inside one
cluster; the least gap between two pills), Compact 8 (icon to label; pills not
in one cluster take 6–8), Standard 12 (card padding, rows), Comfortable 16,
Section 20, Surface 24 (inside a pop-up). The Gutter between cards, and
between a card and the screen edge, is 10 (0–48).

Touch targets are 40–44 px; a glyph can be small, its target can't. The title
bar's 30 px is the one written exception. When room runs out: measure the real
width, keep the actionable core and its spacing, add context in order of
importance, use the exact remaining width before shortening a word, and only
then drop optional information. Spare width goes after a finished group, never
between its members.

## Shape

| Outline | Means | Corner |
|---|---|---|
| Pill | You press, choose, switch or filter it | Half its height; icon-only on a square target may be a circle |
| Paper | Something to read, laid on or in a surface: windows, cards, rows, tiles, keyboard keys | 8 px by default; the person sets it |
| Note | Floats above everything and closes: pop-ups, menus, alerts, the dock sheet | 12 px |

- Nothing but a pill is rounder than the surface holding it.
- A box may hold pills, and stays visibly separate from them. A short passive
  label is not a pill; status is not button-shaped unless the whole thing acts.
- One family of controls uses one corner. A highlight follows its object's
  outline, never a new corner.
- Neighbouring controls share a centreline. A transport (previous, play, next)
  is one tight cluster.

## Light and depth

How high a thing sits tells you what it does. Light comes from one fixed
direction, above, on every screen.

| Depth | Means | Drawn as |
|---|---|---|
| Raised | You press it: buttons, a chosen pill, a switch's knob | Raised ground, 1 px white 10% on top, 1 px black 35% below; chosen `#3A3A3A` |
| Flat | You read it: cards, sheets, rows, windows | Its ground, nothing else |
| Sunk | You put something in: fields, switch and slider tracks | `#0E0E0E`, 1 px black 50% on top, 1 px white 6% below; in Light one step below the ground |
| Glass | A wall you can't use right now | Frost, drawn only by the system |

- Nothing casts a shadow onto anything else: no glow, gradient or grain.
- A set of options is not a container. No tray, track or well behind a row of
  choices: options sit flat, 4 px apart, set off from their neighbours by
  larger space, and the chosen one is a raised key.
- Glass is only for a surface you cannot act on at that moment: the work
  behind Settings, the power question, Table, session end, and the box where a
  carried window will land. Nothing at rest is glass.
- The Look stays out of depth; colour and light do separate jobs.

## States

A state changes as few layers as it can; a hover never stacks a size change,
a strong wash, an outline and a colour at once.

| State | Colour | Shape | Motion |
|---|---|---|---|
| Rest | Transparent, or Raised when its edge must show | Its outline | None |
| Hover | The Hover wash, on every part | Same | 100–150 ms ease-out; a lone panel icon may grow to 1.06 |
| Pressed | A slightly stronger wash | Squeezes to 0.96 | 80–120 ms |
| Selected | Pills: a raised key. Rows: the Selected wash. A lasting active state: Highlight | Same | Glides between options |
| Keyboard focus | Strong line | Follows the outline | 120–160 ms |
| Disabled | Less contrast, never looks selected | Same | None |
| Attention | A small Highlight mark or badge | Same | Purposeful, never looping |
| Success | Green check, only when the source confirms it | Same | Held 700–900 ms, then leaves |
| Error | Red ink and icon, the fix beside it | Same | None |

## Motion

Motion explains state, cause, place or completion, and follows the system's
animation speed. Tiers: Immediate 80–120 ms (press, tiny colour change);
Micro 120–160 ms (hover, focus, a switch filling); State 160–200 ms (show and
hide, small swaps); Spatial 220–280 ms (drawers, cards, sheets, geometry);
Confirmation hold 700–900 ms.

- Ease-out cubic for arrivals and anything settling under the hand;
  ease-in-out cubic for changes that can reverse; exits a little quicker than
  entrances; linear only for steady progress; springs only for physical
  movement, never for hover or text.
- Move the container before its details; keep a cluster together while it
  moves; staggers stay under 60 ms.
- Every motion can be interrupted or reversed from where it is, and the hand
  always wins over a settling animation. Only the owner of a state says it is
  done: no invented progress, success or failure.
- Reduced motion keeps the state change as a short fade and the final
  position, and drops travel, overshoot and stagger. Motion carried on from
  the hand keeps the hand's pace. Motion is never the only sign of a state.

## Icons

Three families, each with one job, never mixed inside one control cluster.

- **The Shuffle window set** for window and card actions: the marks in
  Shuffle's `appearance/window-set/`, copied under the same `shuffle-*` names.
  Directions are single chevrons; an action on a thing is one lit piece over a
  faint one.
- **Lucide** (Static 1.46.0, ISC, with its inherited Feather MIT notice) for
  every other action in the suite's chrome: one colour, rounded, tested at real
  panel size, 14 px in title bars, no Unicode symbols as icons. Each repository
  vendors a pinned subset under the same names and loads no other's assets.
- **The source's own** for apps, files, weather and anything another source
  owns, in its own colour and look.

Protected marks stay exactly as drawn, never redrawn with Lucide: the Tette
Dot; Temperance's animated Bell (Lucide's bell, redrawn for its clapper and
slash) and Weather glyph; Kadunce's pearl-card mark, shared with the dock's
Spread button.

## Parts

Each part is a pick from the layers, nothing of its own.

| Part | Shape | Colour | Type | Size | Depth |
|---|---|---|---|---|---|
| Main button ("do this") | Pill | Ghost with Piano text; inverted in Light; on every Look | Medium | 40–44 tall | Raised, bottom hairline only |
| Second button (Later, Cancel) | Pill | Raised | Medium | 40–44 tall | Raised |
| Title-bar button | A bare mark in a 32 × 30 target | Nothing at rest; the Hover wash as a 24 px circle, close included | 14 px Lucide | 30 px bar | Flat |
| Mode pills | Pill | Chosen = raised key | Medium; DemiBold when chosen | 34 tall | Raised |
| Search field | Pill | Sunk | Main content | About 40 tall | Sunk |
| Switch, slider | Pill track | Highlight when on, or as the fill | | | Sunk track, raised knob |
| List row | Paper | Subtle at rest, Selected when chosen | Main + supporting | Standard padding | Flat |
| Card, sheet, window | Paper | Piano; app chrome on Chrome | Title 18–20 | Gutter 10 | Flat |
| Pop-up, menu, alert | Note | Piano | Title 18–20 | Surface 24 | Flat |
| Where a window will land | Paper | Glass, no ring | | | Glass |

## Kadunce geometry

Kadunce's local page: its own parts, each built from the layers above.

- Kadunce cuts every application window and dialog to the paper corner, 8 px
  unless set, with no outline, whether it is a card, a pane or loose on the desktop, and
  whether it has a title bar or draws its own. A window that casts its own
  shadow, or is maximized or full screen, keeps its corners, and Kadunce trims
  nothing while the separately installed Rounded Corners effect runs. A window
  that has just left maximized or full screen keeps square corners, and no
  keyboard outline, for the 300 ms KDE's own animation of that change runs,
  then is cut from its new picture.
- The Active card's gutter is output-relative, 10 px by default and bounded to
  0–48 px, the same on every edge. Bento's panes stand that far apart and that
  far in from the screen's edges too, on every display, so they stand 10 px
  apart by default. At 0 the card and the panes meet the
  screen's edges: nothing is kept for the tap or swipe beside it, or for a
  hidden panel's strip, which then lies over the card's edge.
- kwinrc `[Effect-kadunce]` tunes the cards, each key read as it changes and
  listed in the installed `kadunce/settings-keys`: `ActiveCardGutter`;
  `CardCornerRadius`, the paper corner at 0–30 px; `SleepingDimmed`, true to
  dim every sleeping card in Spread and false to draw each at full strength;
  `StackPauseMs`, 100–2000 ms (450 unset), how long a carried pane rests on
  another before they stack;
  `StackBehind`, `hairline` or `none`, whether Spread shows the cards behind a
  Stack's front; `SpreadPeek`, 0–1 (0.5 unset), how far Spread's neighbours
  show, narrowing the space between its cards from 12% of the work area to 2%; `CardShadow`, 0–1 (0, none, unset), how
  deep a soft shadow every window Kadunce trims casts below itself, outside
  Spread and Table; and `PulledOutTab`, `pane` (unset), `stack` or `none`:
  a pulled-out tab pairs with its window, stacks on it, or opens plainly.
- Spread with two entries draws its centre card at 64% of the work area and the
  shoulders at 54%; with three or more, every card is 54%.
- The chosen card in Spread wears a ring on its edge: 2 px of the line ink at
  55%, meeting the window as it is drawn with no seam between them, a Stack's
  front turned with it, so it shows on a light window and a dark one alike.
  Search hosted in the row wears none.
- Opening Spread from the Active card or a Bento layout shrinks it from the
  screen it filled into its place in the row, a layout's panes as their own
  cards side by side, while the cards beside it slide in.
- Where a carried window or a placed application would land shows as a
  box of frosted glass with the paper corner and no ring: what lies under it
  blurred about as far as 24 px, under a mid grey veil at 24%, so it reads by
  texture on a light wallpaper and a dark one alike. It lies under the window
  in hand. Without the blur it is a filled box at the hover fill.
- While Shuffle Settings stands over the work on a display, everything under
  that display's panels is frosted with the same glass, so it has no edge of
  its own: the panels and their fades stand over it as they are, a fade
  that lies under the windows, as the Context Panel's tail does, included. It fades in
  over 140 ms, and dissolves over 300 ms once Settings has gone. The
  question before a restart, shut down or sign out is frosted behind alike,
  and KDE's own blur across its whole display is held off so the panels and
  the glass show as they do behind Settings. Settings asks for it with `frostBehind` on Kadunce's bus
  object, and any layer surface of the asking program frosts while it shows,
  until the program asks no more or leaves the bus. The keyboard sheet does
  not ask, and frosts nothing. Table frosts its display alike while it is
  open, whichever workspace it shows, except over Spread, and clears while it
  previews a card; a finger pulling it down frosts as far as it has come.
- Session end: once that question is answered, the glass stays over every
  display, panels included, while the cards are given back and the
  windows close. A window that opens then, such as one asking whether to
  save, or KDE's word that something did not close, clears the glass until
  it goes. Meanwhile the glass darkens to black over a second (instant
  motion: 150 ms), so power-off is never seen.
  If the session goes on instead, the glass dissolves and the windows go
  back into cards: the sign-out is cancelled, a window's question is left
  standing, or four seconds pass with nothing closing. Plasma stopping the
  session is never read as going on (`SessionEndHold.h`).
- While another window shows beside it on its display, the window the
  keyboard types into is outlined just inside its edge, following the corner
  it has, the paper corner or the application's own, and fading in over
  140 ms. The outline is a soft neutral rim, 1.5 px of the scheme's text at
  26%, a little brighter than a window's edge in Dark and a little darker in
  Light. Settings can make it 2 px of the accent instead, where the scheme's
  text stands in for an accent too close to its ground, or switch it off. A
  lone window, Spread and a window in hand show none.
- A wheel turned while a window is held on a monitor changes
  that box's width notch by notch, with no motion of its own, so the
  box always shows exactly where the window will land.
- Room a side snap leaves open has no box behind it; once the snapped card
  stands in its place, across the gutter, the room offers the display's other
  cards as pictures 240 px wide, at most 150 px tall, 24 px apart, each named
  beneath as in Spread, in Spread's order; the one under the pointer takes a
  24% ring. A line under them says how to choose and how not to.
- A Stack a carried window would join shows no box: rested there, the window
  shrinks to 80% about the pointer and tilts 1.5 degrees over 150 ms, as a
  card joining a deck, and straightens off it. A card held in its own Stack in
  Spread marks its place with the filled box.
- A carried window never jumps. Cancelled, refused or interrupted, it glides
  home from where it was under the hand; let go at the top edge it glides into
  the Active card's place, and at a side it grows into its pane from where it
  was let go. A pane leaving its layout or arriving in one glides there, the
  last pane of a layout grows into the Active card's place from where it stood,
  and a pane that gives way to an arrival fades where it stood.
- A search launcher hosted in Spread arrives over a 220 ms settle that changes
  no final geometry. Dragging previews only the first 18% of its travel: the
  shoulder lifts 16 px and leans by less than a degree, then falls flat into the
  centre while the opposite neighbour stays still.
- A stuck note placed on its window stands on the card in the same place, as
  big as there, both scaled with the card and never smaller than 64 by 44 px;
  one never resized starts 30% of the window wide, from 140 to 220 px, and
  88 px tall. Its corners, margin and words shrink with it to 6 px, 5 px and
  9 px. While the notes are put away it shows at 60%. It is drawn on the
  window's picture as the card draws it each frame, so it moves with the card.
- A card's stuck notes never placed show as one 64 by 44 px mini note, 12 px
  inside the card's bottom-right corner: the top note in its colour with a 6 px
  corner, a soft shadow and its first words in two lines of 9 px demibold. When
  there are several, the next note's edge peeks 4 px above it a shade deeper,
  and the count sits in 8 px at 65% in the mini note's bottom-right corner.
  It keeps its size on every card, and a note carried is 136 by 88 px.
- Notes folded on their window show as Gooseberry's dot there: an 18 px disc
  in the top note's colour with a 1 px soft edge and the notes' shadow, the
  count in 11 px demibold, "9+" past nine, in a 44 px target hung from the top
  note's top-right corner. On a card it stands in the same place, scaled with
  the card, but keeps its size on every card.

## Review checklist

1. Does shape alone tell a control from information, and depth what it does?
2. Does every colour come from a role, and every signal come with a word or icon?
3. Could the weakest layer draw it the same?
4. Does spacing show what belongs together, using the width before cutting?
5. Are hover, selection, focus and attention visibly different?
6. Can every motion be interrupted without jumping or lying?
