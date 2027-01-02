# Placement requests

D-Bus calls for programs that open or arrange apps in Kadunce, such as Core,
the background program of Split Rock, which looks after the computer. A caller
names an app and a place, and Kadunce decides what that place means and moves the
window. The rest of the interface, and who may call it, is in
[TETTEGOUCHE-CONTEXT.md](TETTEGOUCHE-CONTEXT.md).

## Endpoint

```text
service:   org.kde.KWin
path:      /Kadunce
interface: co.goodinput.Kadunce
```

| Call | Result |
| --- | --- |
| `placementProtocolVersion()` | `1` |
| `aimPlacement(x, y)` | `card`, `left`, `right`, `top`, `place`, `display` or `none`. Kadunce outlines the place. |
| `placementAim()` | The outlined place as `x, y, width, height`, or empty |
| `clearPlacementAim()` | Removes the outline |
| `placeApplication(applicationIds, windowId, x, y, requestToken)` | `true` if the request is accepted |
| `cancelPlacement(requestToken)` | Stops waiting for a launch |
| `noteLaunchOrigin(applicationIds, x, y, width, height)` | Names the icon an app is launched from |
| `openBeside(applicationIds)` | `true`. The app's next window opens beside the front card, if both fit. |
| signal `placementSettled(requestToken, windowId, placed)` | How the request ended |
| signal `carryCancelled()` | `Escape` was pressed over the carried icon |

- Points are global logical pixels.
- `applicationIds` names the app, its desktop file first.
- `windowId` is the window's KWin internal id, or empty if the app isn't
  running.

## Where a point leads

| Point | What happens |
| --- | --- |
| The dock's strip at the bottom of any display | `none` |
| A display with a Board | The same as for a window dragged there (`CARD-LIFECYCLE.md` §5). `none` where the app can't fit. |
| **Board off:** a side edge of a display with cards | The app pairs as the Active card would (§5, Pairing at a side edge). |
| **Board off:** anywhere else on a display with cards | The app becomes the Active card. |
| **Board off:** a side edge of a display Kadunce holds no window on yet | The app becomes the Active card. On a Connected display it takes that side alone. |
| A side or top edge of a display kept as windows | The app starts or joins that display's layout (§3, First edge entry, and §5). |
| Anywhere else on a display kept as windows | The app opens there. |

On a Board, call `carryApplication(applicationIds, windowId)` at
`/Kadunce/Board` first, so that Kadunce knows which app is carried.

The caller may show what it carries in a tooltip window titled `Shuffle carried
icon`. Kadunce never makes it a card and draws the outline under it. `Escape`
while it is open clears the outline and sends `carryCancelled`.

## Placing

Kadunce places a request only where it was last aimed. Otherwise it returns
`false`.

- **The app is running:** its window is placed at once.
- **`windowId` is empty:** Kadunce returns `true` and waits up to 10 seconds for
  the app's first window. The caller launches the app. If the wait runs out, is
  canceled or is replaced, `placementSettled` reports `placed` as false.
- **On a Board, while the app starts,** the card that made room keeps to its half,
  for up to 60 seconds. It ends early if the app answers without a new window,
  another window arrives, or you open Spread or press in the open half.
- **A card asked onto another display** goes there as if you had carried it.
- **An ordinary window asked onto a display with cards** becomes a card, and is
  then placed.
- **A pane asked onto another display** is refused with `false`.

## Launch origin

The dock can name the icon you tapped before it launches the app. If the app's
first window opens within 10 seconds as the only card, it grows out of that
icon.

## Bringing apps back

Kadunce remembers where each app stood. After the next sign-in there are two
ways back:

- **Windows that KDE reopens** go back to their display, workspace and place
  without a call.
- **Apps that aren't running** come back when a program calls `bringBack`. That
  program launches them. Kadunce never does. Core asks you first.

| Call | Result |
| --- | --- |
| `workspaceMemoryProtocolVersion()` | `1` |
| `savedSession()` | `available`, with `count`, `apps`, `missing`, `when`, `clean` and `windows` |
| `bringBack(requestToken)` | `accepted`, `launch`, `alreadyOpen` and `count`, or `reason`: `nothing` or `busy` |
| `cancelBringBack(requestToken)` | Apps not back yet count as missed |
| `dismissSavedSession()` | The session is no longer offered |
| `openTogether()` | Each set as `apps`, `count` and `lastSeen` |
| `forgetWorkspaceMemory()` | The record and every count are cleared |
| signal `appBroughtBack(requestToken, appId, windowId, placed)` | One app's first window went to its place, or couldn't |
| signal `bringBackFinished(requestToken, placed, missed)` | Bringing back is over |

- `apps`, `missing`, `launch` and `alreadyOpen` hold desktop file ids.
- `missing` lists the apps that weren't running when you asked.
- `when` and `lastSeen` are Unix seconds.
- `clean` is false after a crash.

### What is remembered

Kadunce writes `$XDG_DATA_HOME/kadunce/workspace-memory.json` every minute and
as the session ends. For each window of an app with a desktop file it keeps:

- The app's desktop file id
- The display's name and the workspace's id
- Whether it was a card or a pane
- Its side or its place in the row, its size class and its share of the width
- Whether it was in use, and whether it was minimized

It keeps no title, document or workspace name. The record of the previous
sign-in is the one offered, until it is brought back or dismissed.

### Coming back

The caller calls `bringBack`, then launches each id in `launch`. Kadunce waits
up to 60 seconds for each app's first window:

- **On the workspace shown,** the window is placed on its display as a placement
  request would be: as a card, or as a pane on its side once its partner has
  come too. If the partner never comes, it is a card. At the end, the card that
  was in use is in use again.
- **On another workspace,** the window goes there and onto its display. It
  becomes a card when you next open that workspace.
- **If the display is gone,** the window goes to the display in use. If the
  workspace is gone, it goes to the one shown.
- **If the app is already running,** it stays where it is. Its later windows
  open as any window does.

Workspaces with apps that are offered or on their way are kept (`TABLE.md`).

### Opened together

Apps you open by hand within five minutes of the first window after sign-in form
a set. Kadunce counts each set in `$XDG_DATA_HOME/kadunce/open-together.json`
and keeps the 32 seen last. A set needs two apps. Apps brought back don't count,
and nothing is counted if Kadunce is switched on with windows already open.

## Opened from a card

When a card opens a window in another app, you can choose where it lands: in
front of that card's Stack, beside the card, or as a card of its own. Kadunce
does this only if you set it. The choice is kept in `kaduncerc` `[Stacks]` as
`Opened` and `Pairs`.

| Call | Result |
| --- | --- |
| `openedWindows()` | `follows`: `off`, `pairs` or `every`, and `pairs`, the pairs kept |
| `setOpenedWindows(follows, pairs)` | Saves both, from the next window on. A pair that can't be read is dropped. |
| `stacksOpenedWindows()` | Whether any window is placed this way |
| `setStacksOpenedWindows(stacks)` | Sets `every` or `off`, and keeps the pairs |

A pair is text in the form `from>to=place`:

- `from` is the desktop file id of the card's app.
- `to` is the app of the window it opens, or `*` for any.
- `place` is `front`, `beside` or `alone`.

`org.kde.dolphin>org.gnome.Loupe=front` puts Loupe in front of Dolphin. A pair
that names both apps wins over one with `*`. With `pairs`, an app in no pair
opens as any window does. With `every`, such an app opens in front.

| Place | What happens |
| --- | --- |
| `front` | The window joins the card's Stack in front and is in use. The card waits behind it. |
| `beside` | The two share the view, with the new window on the right and in use. |
| `alone` | The window opens as a card of its own, in a view of its own on a Board, even beside a half left empty. |

**Board off:** beside a pane, the layout takes the window as it takes any other
(`CARD-LIFECYCLE.md` §5, Arrivals at a live layout). Opened `alone` from a pane,
it opens as any window does.

### How Kadunce knows

An app that opens another asks KWin for a launch ticket, an xdg-activation
token. KWin gives one only for your latest press, tap or key. The window that
opens presents it. Kadunce follows the window if KWin gave the ticket and your
press landed on a card.

The press is read when the ticket is given, if KWin announces that, and
otherwise when the window opens. If Kadunce had already seen a newer ticket
before that press, the window's ticket belongs to an earlier press and isn't
followed. Kadunce never goes by how soon a window opens or which process started
it.

A window isn't placed this way when:

- It has no ticket, or KWin refused it one, as with a command typed in a
  terminal.
- The press landed on a panel, the dock, Search or the desktop, or was a key
  that one of the desktop's shortcuts took.
- A program asked for it: a placement request, a launch from Search, a saved
  layout or bringing back.
- It belongs to the same app as the card.
- It opened on another display than the card.
- It doesn't fit the card's place, or you are carrying a window.

A ticket may come up to a second after its window. If you take the window out of
the Stack, nothing puts it back.

**Board off:** a window in front of the Active card becomes the Active card,
also on a Connected display. In front of a pane on a Connected display, it takes
that pane and no other pane moves. Closing it brings the card back. From a pane
of any other layout it opens as any window does.

## Saved layouts

A saved layout is a set of apps and where they stand on one workspace. Kadunce
reads the workspace shown, and arranges one from a list. It never launches an
app. Core keeps the layouts and launches what isn't running.

| Call | Result |
| --- | --- |
| `layoutProtocolVersion()` | `1` |
| `currentLayout()` | `workspace`, `groups`, `everywhere` and `displays` |
| `arrangeLayout(requestToken, groups)` | `accepted`, `launch`, `newWindow` and `alreadyOpen`, or `reason`: `busy` or `empty` |
| `cancelLayout(requestToken)` | Apps that haven't come yet count as missed |
| signal `layoutAppPlaced(requestToken, appId, placed)` | One app's window went to its place, or couldn't |
| signal `layoutFinished(requestToken, placed, missed)` | The arrangement is over |
| `layoutBroughtOver()` | `token`, `count` and `names` of the windows that came over, or empty |
| `putBackBroughtOver(token)` | How many went back |
| signal `layoutBroughtOverChanged()` | Call `layoutBroughtOver` again |

`groups` is an array of dictionaries (`aa{sv}`), one for each card or Stack:

| Field | Meaning |
| --- | --- |
| `apps` | Desktop file ids, a Stack's front first |
| `stack` | `true` when two or more apps share a Stack |
| `display` | The display's name |
| `pane` | `true` for a pane |
| `x`, `y`, `width`, `height` | A pane's place, in shares of the room its display gives panes. Out of view on a Board, it lies past the display's edge. |
| `run` | On a Board, which group of neighboring cards it is in |
| `pictureX`, `pictureY`, `pictureWidth`, `pictureHeight` | Where its front window was drawn, in shares of the display |
| `shown` | `true` for a pane or window in view, and for the card in use |

### Reading the desk

`currentLayout` reads one display after another. For each it lists the cards
from left to right, then the panes, then other windows from the front. Each
Stack starts with its front card, and a pane comes with the cards waiting behind
it as one Stack.

- `groups` covers the display in use.
- `everywhere` covers every display, the one in use first.
- `displays` gives each one's `name`, `x`, `y`, `width`, `height` and `inUse`.

An app without a desktop file is left out. An app is listed once for each of its
windows.

### Arranging

1. **Read the list.** Blank ids are dropped, and so is everything after 64 apps.
   An app named twice stands for two windows. A group that isn't a Stack puts
   each app by itself.
2. **Find a window for each app.** An app on this workspace uses its front
   window, before any minimized one, and the next for each further time it is
   named. Every other app goes in `launch`.
3. **Ask for new windows.** An app that is open only on another workspace, or
   needs one more window here, goes in `newWindow`, so the caller uses its New
   window action. A window on another workspace comes over if it is called
   forward instead, or if no new one opens within a few seconds.
4. **Move each window** to this workspace and its group's display, or the
   display in use if that one isn't connected. It becomes a card there.
5. **Form the Stacks** in the listed order as the apps come. A Stack that can't
   form yet, as while Search is closing, is tried again for six seconds.
6. **Put the row in order** once every app has come, or after 60 seconds. The
   listed groups lead, and the `shown` card is in use, or else the first. Other
   cards keep their order. The display in use is done last.

A Board takes its windows as they come, with the runs, widths and Stacks saved,
and ends with the saved view.

**Board off:** where a layout is already showing, a Stack's first pane stays in
front, its other panes join in order, and its cards wait behind them. A display
with two or more of the listed panes is then laid out as saved. A pane the list
doesn't name waits in Spread. If that can't be done whole, the panes stay as
they are.

A window that isn't in place within 5 seconds is reported as not placed. Apps
that a layout opens don't count as opened by hand.

### Brought over

For a minute, windows brought from another workspace or display can go back to
their workspace, display, place and Stack. One closed or taken elsewhere since no
longer counts.

One arrangement runs at a time, and never while apps are being brought back. The
other call returns `busy`.

## A window held beside the cards

A shell can keep an app's own live window as a popup of its own, such as a
terminal behind a button. Folded, the window is only out of sight, and what runs
in it goes on.

```text
path:      /Kadunce/Held
interface: co.goodinput.Kadunce.Held
```

| Call | Result |
| --- | --- |
| `hold(process, x, y, width, height)` | An id. Takes the next window of that process, or of one it starts, within 20 seconds. Call it before the window opens. |
| `show(id)` | Brings it up in use, on the workspace shown |
| `place(id, x, y, width, height)` | Moves and sizes it |
| `fold(id)` | Puts it out of sight |
| `follow(id, along)` | `true`: it goes along to every workspace. `false`: it stays on this one. |
| `close(id)` | Asks its app to close it |
| `release(id)` | Makes it an ordinary window, which becomes a card |
| `windows()` | Every held window, as a JSON array, for a shell that restarts |
| signal `changed(window)` | One of them as a JSON object: `id`, `process`, `open`, `windowId`, `title`, `folded`, `along`, `here` |
| signal `gone(id)` | It closed, was released, or never came |

While held, it stands over the cards without a title bar. It is no card or pane,
and isn't in the task list or `Alt+Tab`. Docked keys that type into it give it
all the room above them until they go. Turning Kadunce off releases every held
window and closes none.
