# Table

Table shows your KDE virtual desktops as tabs that you pull down from the top of
the screen. A **workspace** is one of those desktops, with its cards. Table's
gestures and keys are in `INPUT.md` § Table.

KWin adds, removes, switches and saves the desktops. Table draws them and
handles your input.

## Workspaces

- Each workspace keeps its own cards, Stacks and layouts. When you come back,
  you see its cards or layout, even if you left Spread open there.
- A workspace covers every display, and its tab lists the windows of all of
  them. Each pane of a layout is listed as a card. Table leaves out windows that
  are kept out of the taskbar, the pager or the task switcher.
- While it runs, Kadunce switches off KDE's separate desktops for each display
  and its desktop-name pop-up. Your settings don't change, and both come back
  when you switch it off.
- KDE's three-finger sideways swipe still changes workspace. The dock lists the
  apps of the current one.

### Moving cards

Moving a card to another workspace moves its window there. A Stack moves whole,
with the same card in front. A pane leaves its layout. On a Board, the row of
cards a display has by default, cards that share a view move together.

### Names

- A new workspace is named after the app of the card that made it.
- An empty one made with `+` is called New until its first app names it. Table
  stays open on its tab and says how to name it: hold the tab by finger, or
  right-click it.
- The label is the name and KDE's desktop number. A new install's first
  workspace is Home.
- Kadunce remembers across restarts which names you typed. If you clear one,
  Table offers to remove the workspace. KDE then moves its windows to the next
  workspace, or from the last one to the one before.

If you have saved Layouts, `+` offers an empty workspace and each Layout as a
card, with a picture of it. A Layout opens through Split Rock, in a new
workspace with its name. If it can't open, the new workspace is removed.

### When a workspace goes away

A workspace without cards goes away once you leave it, also one you made in
KDE's settings. The context line says so while you are in it. These stay:

- A workspace you named, in Table or in KDE's settings
- One made elsewhere while Kadunce runs, until you have been in it and left
- One that apps may still come back to after a sign-in (`REQUESTS.md` § Bringing
  apps back)

A window shown on every desktop doesn't keep a workspace. Signing out never
removes one.

## Presentation

- **Preview.** You see the workspace at full size on every display, before you
  switch. If Spread is open, it stays in view until you pull down to a
  tab's cards or tap a tab in the menu bar.
- **Where it opens.** On the touchscreen for a finger, otherwise under the
  pointer. Only one Table is open at a time.
- **Behind the rows.** A dark band hangs from the top edge and gets darker as
  you pull. Below it the display is frosted with the same glass as behind
  Settings (`ITASCA-VISUAL-LANGUAGE.md` § Kadunce geometry), with panels on top.
  The glass clears while you preview a card. Over Spread there is none.
- **Tabs** are pills with the desktop's number, its name and the colors of its
  first few apps. The one you are in is the brightest. When there isn't room,
  the colors go first, then part of the names, until only numbers in circles are
  left. `+` is a circle.
- **Cards** show the app's icon, its name and the window's title, without
  repeating the name. A Stack is one card with edges behind it, and its cards
  hang below when you rest on it. When there isn't room, titles get shorter,
  then only icons show, then the row slides to the chosen card.
- **Over it.** The tour's bar and system questions keep their own presses.
- **Under your finger,** a tab or card is larger and lighter, without a shadow.
  Cards rise toward a finger that comes near. The card in your hand is the card
  itself. Held on another card, it shows a ring that fills.
- **Distances.** The lines where a pull goes deeper or lifts a card are 25 px
  below the row above them. That is 5 mm on a tablet at a scale of 1.75.
- **Color.** The accent marks only the place where a card will land.
- **Screen readers** hear a tab as its workspace's number and name, and `+` as
  New workspace. They hear a card's app and title, whether it is a Stack, its
  place in one, and when you move it.

## Rules that always hold

- Which window is on which desktop comes only from KWin. Kadunce keeps no copy.
- Workspaces and displays don't depend on each other.
- Everything else in Kadunce, and KDE's own desktop switching, works the same
  with Table.
- A move that is refused or interrupted leaves the workspace and its cards as
  they were.

Table isn't a grid of desktops, small Spreads or KDE's Overview with a new look.
It replaces neither KDE's virtual desktops nor Activities.
