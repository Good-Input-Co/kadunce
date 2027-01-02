# Input

Every gesture and key Kadunce handles. Everything else goes to your apps. If
Kadunce can't do what you asked, the card springs back and a note says why.

| Task | Touch | Keyboard |
| --- | --- | --- |
| Spread | Swipe up from the bottom edge | `Meta+S` |
| Active card | Tap a card in Spread | `Enter` in Spread |
| Side by side | Drag a window to the left or right edge of a card | `Meta+Shift+B` |
| Table | Pull down from the top edge | `Meta+W` |
| Plasma desktop | Switch Cards off in the tray | `Meta+Esc` |

- Kadunce's shortcuts use `Meta` and pause while you record a shortcut in System
  Settings. `Ctrl` stays with apps and `Alt+Tab` with KDE. `Meta+G` and `Meta+E`
  open Apps and Files in Tettegouche, the search app.
- A **Stack** is a pile of cards in one place.
- [CARD-LIFECYCLE.md](CARD-LIFECYCLE.md) says what each change does to a window,
  and what differs with the Board, the row of cards, switched off.

## Spread

| Input | What happens |
| --- | --- |
| Swipe up from the bottom edge | Spread follows your finger. A flick opens it. |
| Three fingers down on a touchscreen, four on a touchpad | Spread opens under your fingers. |
| `Meta+S` | Spread opens or closes. |
| Drag the row sideways | It follows, slides on and springs back at the ends. |
| Wheel over the row | It moves one card. |
| `-`, `=` | The cards shrink or grow. |
| Arrow keys, `Meta+Left`, `Meta+Right` | The card beside is chosen. |
| Tap or click empty space, or `Escape` | You go back to where Spread opened. |
| Type | Search opens with what you typed. |
| Flick a card up, by mouse too | Its app closes, or comes forward if it has a question. |
| Pull down one of two cards side by side, by finger | It becomes a card by itself. |
| Hold a card | It lifts so you can carry it. Hold it near a side and the row slides, faster the further out you go. |
| Carry a card below the row | The row zooms out, and stays out while you pick a place. Push the card above the small row to zoom in. |
| Let a held card go in a gap, or on another display | It lands there. |
| Let a held card go on another card, once it has risen | They become a Stack. |
| Tap or click a Gooseberry note on a card | The card opens with the note ready to type in. |
| Hold a note and let go on another card | The note sticks to that card. |
| Tap or click outside Search and the on-screen keys | Search closes, and a card you tapped opens. A swipe leaves Search open. |
| Plasma's bottom or top touch edge, if no touchscreen drives a display | The bottom opens Spread and the top closes it. |

The dock keeps a swipe that starts on it, and the on-screen keys keep the bottom
edge while they're up.

### Stacks

| Input | What happens |
| --- | --- |
| Slow sideways stroke on the middle Stack, or the wheel over any | It steps through its cards. A quick stroke moves the row. |
| Tap or click the top of a card behind the front | That card comes forward. |
| Hold a card's top, then pull or turn the wheel | It moves within the Stack and goes in where you let go. |
| Drag a card's top aside | The card comes out. Let it go on the tops of a Stack to put it in there. |
| Pull a Stack's card down by finger, or `Meta+Shift+U` | It becomes a card just after the Stack. |
| `Meta+Shift+S` | The card in use, or the middle one, joins the card used before it. Again, it goes one deeper. |
| `Meta+Shift+PgDown`, `PgUp` | The front card moves back or forward. |
| `Delete` | The chosen card's app closes. |

## Active card

| Input | What happens |
| --- | --- |
| Tap or click a card in Spread | It opens, with the cards that share its view. |
| `Enter` in Spread | The chosen card opens. |
| Drag a window by its title bar to the top edge | It fills the screen. |
| Drag a window onto a display that holds cards | It becomes a card there. |
| Pull a tab out by touch or mouse | Its new card follows your hand. `PulledOutTab` sets where it lands. |
| Swipe in from a touchscreen's side edge | Sends the key set for that edge in Settings › Shortcuts › Edge swipes. With none set, the app gets the swipe. |
| Tap, click or swipe in from the screen's edge, beside a card | The card before or after slides in. Panels keep their own taps. |
| Wheel there | Up brings the card before, down the one after. |
| `Meta+Ctrl+Shift+Left`, `Right` | The card and its Stack go to the next workspace. In Spread, the middle card goes. |
| `Meta+Ctrl` and the wheel, tilted too, or two fingers | The workspace beside, one a flick, unless KDE's Zoom has them. |
| Control Center or tray keyboard, a tap on the typing line or a terminal | The keys rise. The window makes room unless they float. Taps bring none for 10 minutes after keyboard typing. Opened by mouse, they stay. |
| Point in any other gutter | An arrow; nothing resizes there. |

## Side by side

Cards that share one view.

| Input | What happens |
| --- | --- |
| Drag a window by its title bar to the left or right edge of a card | It stands beside that card, if both fit. Marks show each place, and the one you aim at fills. |
| Drag it to a card's top or bottom | One stands above the other. |
| Let it go over a card's middle | The two trade places. |
| Hold it over a card's middle | They become a Stack. |
| Hold it at the display's left or right edge | The view turns, one stop at a time. |
| Let it go at the top edge | It fills the screen. |
| Let it go at the bottom edge | It goes back to the Plasma desktop. |
| Turn the wheel while holding it | It gets narrower or wider, over either display. |
| `Escape` or another finger while dragging | The drag is canceled. |
| `Meta+Shift+B` | The card parts from the one beside it, or a neighbor joins it. |
| `Meta` and an arrow, or `Meta` and the wheel | You go to the card beside, then to the next display. |
| Quick spin of the wheel | Three notches move a quarter of the row each, and six reach the end. |
| `Meta+Shift+Left`, `Right` | The card trades places, or goes to the next display. |
| `Meta+Shift+Up`, `Down` | A shared card becomes a full card, and goes back. |
| `Meta+Tab`, `Meta+Shift+Tab` | The card's Stack steps in place. |
| `Meta+Shift+S`, `U`, `PgDown`, `PgUp` | As in § Stacks. |
| Hold a title bar, then drag up or turn the wheel | Its Stack's title bars show, and the card goes in where you let go. |
| Right-click a title bar, tap its icon, hold it and let go, or `Alt+F3` | The window's menu opens. Holding works only when a shell draws the menu. |
| Drag the line between two cards, or `Meta+[`, `Meta+]` | Both resize, down to what each app needs. |
| `Meta+B` | The cards in view get even shares. |
| Minimize a card | The row closes up. Tap the card in Spread to bring it back to its place. |

In Spread, `Meta+B`, `Meta+Shift+Up` and `Down` do nothing.

### A card alone in its view

| Input | What happens |
| --- | --- |
| `Meta+Shift+Up`, `Down` on a built-in display | It fills the screen, and goes back. |
| `Meta+Shift` and an arrow on a monitor | It steps through half, quarter and full view. |
| Drop it at a side of a monitor | It takes that half, or near a corner that quarter. A new app takes the empty half. |
| Drag its edge or corner on a monitor | It resizes, and pauses at halves, thirds and quarters. |

## Table

| Input | What happens |
| --- | --- |
| Pull down from the top edge | Table comes down, with a tab for each workspace. Slide to preview them. |
| Pull past the tabs, then slide sideways | That tab's cards hang below it, each with a preview. |
| Lift on a tab or card | It opens. |
| Pull past the cards | The card under your finger lifts. |
| Let it go on a tab | It moves to that workspace. |
| Let it go on `+` | A new workspace takes it. |
| Let it go on its own place | It opens. |
| Rest on a Stack | Its cards hang below. Lift on one to open it, or pull it out. |
| Hold a lifted card on another card | They stack, with the lifted one in front. |
| Push back to the edge and lift | Table closes. |
| Flick down | The tabs stay open as a menu bar. |
| In the menu bar, tap a tab twice, or a card or the preview once | It opens. |
| In the menu bar, drag a card | It moves like a lifted card. |
| Tap or lift on `+` | You choose an empty workspace or a saved Layout. With no Layouts, a new workspace opens. |
| Clear a workspace's name | Table offers to remove the workspace. |
| `Meta+W` | Table opens as a menu bar on the pointer's display, or closes. |
| Point into a display's top-left corner | The menu bar opens there. |
| Hover over or click a tab or card | It previews, or opens. |
| Wheel | Steps through the tabs, or the chosen tab's cards. |
| Arrow keys | Choose a tab or card. Down goes into a tab's cards or a Stack's, and up goes back. |
| `Meta+Shift+S` in a Stack | The chosen card comes out. |
| `Enter` or `Space` | The chosen tab or card opens. |
| `Escape` | Table closes. A carried card or a name you were typing goes back. |
| `F2`, or in the menu bar hold or right-click a tab | You can type its name. `Enter` keeps it. |
| `Shift` and the arrows on a chosen card | It moves along the tabs and `+`, and lands where you let go. Down aims at a card to stack on. |
| Three fingers up on a touchscreen, four on a touchpad | Past halfway, the menu bar opens. Again, it closes. |

## Plasma desktop

| Input | What happens |
| --- | --- |
| Switch Cards off in the tray, or `Meta+Esc` | Every window goes back to the desktop. |
| Switch Cards on in the tray, or `Meta+Esc` again | Every display's windows become cards. |
| Drag a card to the bottom edge, or `Meta+Shift+Backspace` | It goes back to the Plasma desktop. Drag its title bar anywhere else to make it a card again. |
