# Terminology

The words Kadunce uses, so that documents, on-screen text and code comments say
the same thing.

## Terms

| Term | Meaning |
| --- | --- |
| Card | An app window Kadunce holds on a display |
| Active card | The card in use |
| Board | The row a display's cards stand in. Its view shows one card or several. |
| Side by side | Two or more windows in one view, a layout in code |
| Pane, divider | A window in such a layout, and the line you drag between two |
| Spread | The view of all a display's cards and Stacks in a row |
| Stack | Cards you put together in one place. You step through them in a ring. |
| Sleeping card | A minimized card, dimmed in Spread |
| Saved layout | A named set of apps and where they stand on a workspace, saved by a program such as Shuffle. |
| Primary display | The display you chose, else the touchscreen, else the largest. It takes an unplugged display's cards, and the keys when no window is in use. |
| Plasma desktop | The ordinary KDE desktop, without cards |
| Workspace | One KDE virtual desktop with its cards and windows, on every display |
| Named workspace | A workspace you named. It stays when it is empty. |
| Table | Every workspace as tabs you pull down from the top edge |
| Tab | A workspace's pill in Table |
| `+` | The tab that makes a new workspace |
| Menu bar | Table left open, by a flick, `Meta+W` or the corner |
| Cards | Kadunce's name in the system tray, and its on and off switch. Shuffle uses the same name. |
| Search | The launcher of Tettegouche, which can hold the middle of Spread |
| Stuck notes | Gooseberry's notes attached to a window, drawn on its card in Spread |

## Naming rules

- **What people read,** such as the README, on-screen words and app entries,
  uses these terms exactly.
- **Names in code** that nobody sees, such as `DesktopStageController`, can
  stay. `Bento` in one means a layout.
- **Installed names** are reverse-DNS ids, D-Bus names, plugin and desktop entry
  ids, and D-Bus calls. Change them only in a versioned release together with
  the programs that use them. Any other change breaks installed copies.
  Kadunce's are under `co.goodinput.Kadunce`.
- **Display sizing** is a word for the code. A display is sized **Solo**, for
  one card at a time or a pair, or **Connected**, for more than two panes
  (`CARD-LIFECYCLE.md` §2). None of these three words appear on the screen.

## Enforcement

`tests/verify-source.sh` and `tests/verify-docs.py` fail when an old word comes
back, such as the earlier names of Spread and Solo. Two installed uses of
Spread's earlier name are allowed, because Tettegouche reads them
(`TETTEGOUCHE-CONTEXT.md`): the `showCardLine` call and the `cardLine` value.
They change together in a later versioned release.
