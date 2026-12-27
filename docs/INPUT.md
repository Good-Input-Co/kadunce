# Input

Every gesture and key Kadunce handles. All else goes to applications. A refused gesture
springs back with a note why. `CARD-LIFECYCLE.md` says what each does.

| Task | Touch | Keyboard |
| --- | --- | --- |
| Spread | Swipe up from the bottom edge | `Meta+S` |
| Active card | Tap a card in Spread | `Enter` in Spread |
| Bento | Drag a window to the left or right edge of a card | `Meta+Shift+B` |
| Table | Pull down from the top edge | `Meta+W` |
| Plasma desktop | Switch Cards off in the tray | `Meta+Esc` |

Kadunce's keys sit on `Meta`, resting while a shortcut is recorded. `Ctrl` stays with
applications, `Alt+Tab` with KDE; `Meta+G` and `Meta+E` open Tettegouche's
Apps and Files.

## Spread

| Input | What happens |
| --- | --- |
| Swipe up from the bottom edge | Spread follows your finger; a flick opens it. |
| Three fingers down on a touchscreen, four on a touchpad | Spread opens under your fingers. |
| `Meta+S` | Spread opens or closes; a layout shrinks into the row as its panes' cards. |
| Drag the row sideways | It follows, coasts and springs back at the ends. |
| Wheel over the row | It moves one card. |
| `-`, `=` | Cards shrink or grow. |
| Arrow keys, `Meta+Left`, `Meta+Right` in Spread | The row, or the centred Stack, moves one card. |
| Tap or click empty space, or `Escape` | Back to where Spread opened. |
| Type | Search opens holding what you typed. |
| Flick a card up, by mouse too | Its application closes, or one that asks first comes forward. |
| Pull down on a pane's card | That pane leaves its layout as its own card. |
| Hold a card | It rises to be carried; held off the middle, the row slides under it. |
| Carry a card below the row | The row zooms out till pushed up. |
| Let a held card go in a gap | It lands there as the row regrows to three across. |
| Let a held card go on another card, once it has risen | They become a Stack; on a pane's card, it fills that pane. |
| Let a held card go on another display | It becomes that display's card or pane. |
| Tap or click a card's Gooseberry note, dot or stack | Its card opens, a tapped note ready to type; hold a note or the stack and let go on another card to stick it. |
| Tap or click outside Search and the on-screen keys | Search closes; a card tapped beside it opens. A stroke leaves it open. |
| Plasma's bottom or top touch edge, where no touchscreen drives a display | The bottom opens Spread, the top closes it; three fingers up bring Table. |

A swipe begun on the dock stays with it; while the on-screen keys are up, the
bottom edge is theirs.

### Stacks

| Input | What happens |
| --- | --- |
| A slow sideways stroke begun on the centred Stack | Its cards come forward; a quick one moves the row. |
| Wheel over a Stack | It steps. |
| Tap or click one behind the front | It comes forward. |
| Hold one, then pull or turn the wheel | It goes in where let go. |
| Drag one, or hold and draw aside | Its card comes out; let go on tops, one goes in there. |
| Pull a Stack's card down, or `Meta+Shift+U` | It becomes a card just after it. |
| `Meta+Shift+S` on the centred or Active card | It joins the card used before; again, one deeper. |
| `Meta+Shift+PgDown`, `PgUp` | The front card moves back or forward. |
| `Delete` | The centred or outlined card's app closes. |

## Active card

| Input | What happens |
| --- | --- |
| Tap or click a card in Spread | It grows into the Active card; a pane's card opens its layout there. |
| `Enter` in Spread | The centred card opens. |
| Let a held card go at the top edge | It becomes the Active card. |
| Drag a window by its title bar to the top edge | It becomes the Active card, a pane leaving its layout; first, every window there becomes a card. |
| Drag a window onto a card display | It becomes its card. |
| Pull a tab out by touch or mouse | Its card follows like a title bar drag; let go, it settles as `PulledOutTab` says. |
| Swipe in from a touchscreen's side edge | Sends that edge's key from Settings › Shortcuts › Edge swipes; with none, the window keeps it. |
| Tap, click or swipe inward in the gap beside the Active card, or another display's lone card | The card before (left) or after (right) slides in, round a Stack; panels keep theirs. |
| Wheel in the gap beside the Active card | Up: the card before; down: after. |
| `Meta+Ctrl+Shift+Left`, `Right` | It and its Stack go to the workspace beside; in Spread, the centred card's. |
| `Meta+Ctrl` and the wheel, tilted too, or two fingers | The workspace beside, one a flick, unless KDE's Zoom has them. |
| Control Center or tray keyboard, a tap on the typing line or a terminal | The keys rise; the typed-in window makes room, unless they float. Taps bring none for 10 minutes after keyboard typing. |
| Point in any other gutter | An arrow; nothing resizes there. |

## Bento

Every display's windows stand in one row, its Board: a card fills a view, or
shares it side by side.

| Input | What happens |
| --- | --- |
| Drag a window by its title bar, from a Stack only the front one, to the left or right edge of a card | It stands beside it, sharing its view where both fit; at the top or bottom, one above the other, unless too low. Marks show its places; the one aimed at fills first. |
| Let it go over another card's middle | They trade places; held there first, they become a Stack. |
| Hold it at the display's left or right edge | The view turns, stop by stop; in Spread its place stays open. |
| Hold it at the top or bottom edge | It fills the screen; it returns to the Plasma desktop. |
| `Meta`'s arrows, a swipe or wheel in the gap beside the cards, `Meta` and the wheel anywhere | The card or view beside, then the display beyond. In Spread `Meta`'s arrows choose a card. One notch is one book; a quick spin of three goes a quarter of it a notch, six the end. |
| `Meta+Shift+Left`, `Right` | The card trades places with the one there, or goes to that display. |
| `Meta+Shift+Up`, `Down` | A full card, or back to its share; alone, the screen, on a monitor half, quarter, whole view. In Spread they rest. |
| `Meta+Tab`, `Meta+Shift+Tab`, or a touchscreen's bottom swipe | Its Stack steps in place. |
| `Meta+Shift+S`, `U`, `PgDown`, `PgUp` | As in Spread (§ Stacks). |
| Hold a title bar, then drag up or turn the wheel | Its Stack's title bars show; its card goes in where let go. |
| Right-click a title bar, tap its icon, hold it and let go, or `Alt+F3` | The window's menu: the shell's own where one draws it, else KWin's, which holding doesn't open. |
| Drag the line between two cards, or `Meta+[`, `Meta+]` | Both resize, down to what each app needs. |
| On a monitor, drag a lone card's edge or corner | It resizes, pausing at halves, thirds and quarters. |
| Drop it at a side, or `Meta+Shift+arrows` | That half; near a corner, that quarter. A new app takes the empty half. |
| Turn the wheel while holding a card | It narrows or widens. |
| `Meta+Shift+B` | The card parts from the one beside it, or a neighbour joins it. |
| `Meta+B` | Evens out the cards in view; rests in Spread. |
| Minimize a card | The row closes up; it sleeps in Spread, where a tap wakes it in its place. |
| Drag a window from another display | The row there parts where it would stand. |
| `Escape` or another finger while dragging | The drag cancels. |

## Table

| Input | What happens |
| --- | --- |
| Pull down from the top edge: above the Active card, else anywhere along it | Table comes down, a tab per workspace; sliding previews each. Panels keep their taps. |
| Pull past the tabs, slide sideways | That tab's cards hang, each previewed. |
| Lift on a tab or card | It opens: a workspace as left, a card as Active. |
| Pull on past the cards | The card under your finger lifts. |
| Let a lifted card go on a tab | Its window moves to that workspace. |
| Let a lifted card go on `+` | A new workspace takes it. |
| Let a lifted card go on its own place | It opens. |
| Rest on a Stack | Its cards hang, front one dotted; lift one to open it, or pull it out. |
| Hold a lifted card on another card | They stack, it in front, in any workspace. |
| Push back to the edge and lift | Table closes, unchanged. |
| Flick down | The tabs stay as a menu bar. |
| In the menu bar: tap a tab twice, a card or the preview once | It enters, or opens. |
| In the menu bar: drag a card | It is carried like a lifted card. |
| Tap or lift on `+` | Empty workspace and saved Layouts hang under it; with none, New joins the tabs. |
| Clear a workspace's name | Table offers to remove it (`TABLE.md`). |
| `Meta+W` | Table opens as a menu bar on the pointer's display, or closes. |
| Point into a display's top-left corner | The menu bar opens there; the rest of the edge stays the windows'. |
| Hover or click a tab or card | It previews, or opens. |
| Wheel | Steps across tabs or the chosen tab's cards. |
| Arrow keys | The tab or card beside is chosen; down enters a tab's cards or a Stack's, up returns; `Meta+Shift+S` takes one out. |
| `Enter` or `Space` | The chosen tab or card opens. |
| `Escape` | Table closes; a carried card or typed name goes back. |
| `F2`, or in the menu bar hold or right-click a tab | Its name can be typed; `Enter` keeps it. |
| `Shift`+arrows on a chosen card, then let go | It rides the tabs and `+`, moving where let go; down aims at a card to stack on. |
| Three fingers up on a touchscreen, four on a touchpad | Past halfway, the menu bar comes down there; again closes it. |

## Plasma desktop

| Input | What happens |
| --- | --- |
| Switch Cards off in the tray, or `Meta+Esc` | Every window returns to the desktop, then Kadunce unloads. |
| Drag the Active card or a pane to the bottom edge, or `Meta+Shift+Backspace` | It returns to the Plasma desktop; other cards wait in Spread. On a Board, dragged elsewhere, it goes back. |
| Switch Cards on in the tray | Every display's windows become cards, the one in use Active. |
