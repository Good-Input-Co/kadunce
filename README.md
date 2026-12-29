<p align="center">
  <img src="assets/readme/banner.webp" alt="Kadunce. Four places in a row of windows: a tall one, one above another, a Stack of three and a slim one." width="100%">
</p>

Kadunce turns your KDE Plasma windows into cards. Flick through them, put them
side by side or stack them, by touch, mouse or keyboard. Switch it off, and your
windows go back to the Plasma desktop.

<p>
  <a href="#install"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/pill-install-dark.png"><img src="assets/readme/pill-install-light.png" alt="Install" width="88"></picture></a>
  <a href="docs/INPUT.md"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/pill-controls-dark.png"><img src="assets/readme/pill-controls-light.png" alt="Controls" width="106"></picture></a>
  <a href="docs/README.md"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/pill-docs-dark.png"><img src="assets/readme/pill-docs-light.png" alt="Docs" width="80"></picture></a>
  <a href="https://shuffleplasma.com"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/pill-shuffle-dark.png"><img src="assets/readme/pill-shuffle-light.png" alt="Shuffle for Plasma" width="189"></picture></a>
</p>

Free and open source, for KDE Plasma 6.7 or newer on Wayland. You don't need a
touchscreen.

## The Board

Your cards stand in one row on each display. That row is the Board. A tablet
shows one card, or two you put side by side. A 28-inch monitor shows two across,
an ultrawide three or four, and one card can stand above another. The rest of
the row waits out of view.

<img src="assets/readme/features/board.webp" alt="A monitor with a magazine on the left, and a photo above a northern lights forecast on the right" width="100%">

| To | Touch or mouse | Keys |
| --- | --- | --- |
| Go to the next card | Swipe in from the side of the screen, or hold `Meta` and turn the wheel | `Meta+Left`, `Right` |
| Trade places with the card beside it | Drag its title bar onto the middle of that card | `Meta+Shift+Left`, `Right` |

## Spread

Spread shows the whole row at once, smaller. Flick along it and pick a card.

<img src="assets/readme/features/spread.webp" alt="Spread on a tablet: a group chat in the middle, with a photo on each side" width="100%">

| To | Touch or mouse | Keys |
| --- | --- | --- |
| Open Spread | Swipe up from the bottom edge, or slide four fingers down on a touchpad | `Meta+S` |
| Open a card | Tap or click it | `Enter` |
| Close a card's app | Flick the card up | `Delete` |

## Side by side

Drag a window by its title bar over another card, and marks show where it can
go. Rest on one and the cards make room. Let go, and it lands there.

<img src="assets/readme/features/side-by-side.webp" alt="A film page being dragged to the right of a calendar, where a highlight shows the place it will take" width="100%">

Where you let go decides what happens:

- **At a side,** the two stand side by side.
- **At the top or bottom,** one stands above the other.
- **In the middle,** they trade places.

| To | Touch or mouse | Keys |
| --- | --- | --- |
| Put two cards side by side | Drag one by its title bar to the side of the other | `Meta+Shift+B`, and again to part them |
| Change their sizes | Drag the line between them | `Meta+[`, `Meta+]` |
| Make them even | | `Meta+B` |
| Give one the whole view, or put it back | | `Meta+Shift+Up`, `Down` |

## Stacks

Keep cards that go together in one pile. A Stack takes the room of one card, and
you step through it one card at a time.

<img src="assets/readme/features/stacks.webp" alt="A Stack of four in Spread: a cabin booking in front, with a shop, Notes and a map behind it" width="100%">

| To | Touch or mouse | Keys |
| --- | --- | --- |
| Make a Stack | Hold a card over the middle of another, then let go | `Meta+Shift+S` |
| Bring another card forward | Tap or click its title bar in Spread | `Meta+Tab` |
| Take a card out | In Spread, pull it down with a finger, or hold its title bar with the mouse and drag it away | `Meta+Shift+U` |

## Table

Table shows your workspaces as tabs along the top, with each one's cards below.
A workspace is a Plasma virtual desktop, and keeps its own cards and Stacks. The
**+** makes a new one.

<img src="assets/readme/features/table.webp" alt="Table: tabs for Home, Trip, Reading and Garden, with the three cards in Home below them" width="100%">

| To | Touch or mouse | Keys |
| --- | --- | --- |
| Open Table | Pull down from the top edge, or push the pointer into the top left corner | `Meta+W` |
| Open a workspace or card | Lift your finger on it, or click it | Arrow keys, then `Enter` |
| Move a card to another workspace | Pull on past the cards to pick one up, or drag it with the mouse, and let go on a tab | `Shift` and the arrow keys |

Those are the main ones. [docs/INPUT.md](docs/INPUT.md) has every gesture and
key.

The pictures show Kadunce on the full Shuffle desktop. The bar along the top and
the dock are other parts of it. Kadunce also works with your own Plasma panels.

## Before you install

- **You rebuild it after each KWin update.** Kadunce is built for the KWin on
  your computer. When an update brings a new one, Kadunce stays off and you have
  the ordinary Plasma desktop until you rebuild.
- **It turns some Plasma features off while it runs:** Overview, tiling at the
  screen edges, separate virtual desktops for each display, and the pop-up when
  you change desktop. They come back when you switch Kadunce off.
- **We test on Arch Linux and CachyOS.**

[Known limits](docs/LIMITATIONS.md) has the rest.

## Install

These steps are for Arch Linux and CachyOS. Kadunce is built on your computer
from the code on this page. Type the commands into Konsole, Plasma's terminal.

1. Check your Plasma version. It must say 6.7 or higher.

   ```bash
   plasmashell --version
   ```

2. Update your computer, install what the build needs, and download Kadunce.
   Type your password when asked, and answer `Y`.

   ```bash
   sudo pacman -Syu --needed base-devel git cmake extra-cmake-modules ripgrep python perl file qt6-base qt6-declarative qt6-tools kwin kdecoration kcoreaddons kconfig ki18n kservice kglobalaccel kstatusnotifieritem libxcb vulkan-headers
   cd ~ && git clone https://github.com/Good-Input-Co/kadunce.git
   ```

   If that updated Plasma or the kernel, restart the computer now.

3. Install it. A window asks for your password at step 5 of 6. Wait until it
   says **All six installation steps completed**.

   ```bash
   cd ~/kadunce && ./install.sh
   ```

4. Sign out and back in, then press `Meta+S`. Your windows show as cards in a
   row.

<details>
<summary>Update or remove it</summary>

After an update brings a new KWin, run `./install.sh` in `~/kadunce` again. To
get a newer Kadunce:

```bash
cd ~/kadunce && git pull && ./install.sh
```

To remove it, run this, then sign out and back in. Your settings stay, in case
you install it again.

```bash
cd ~/kadunce && ./uninstall.sh
```

</details>

## Turn it off and on

Press `Meta+Esc`, or click the **Cards** icon in the system tray. Every window
goes back to the Plasma desktop. Do it again to turn Kadunce back on.

The icon's menu also has:

- **Repair for current KWin…**, which rebuilds Kadunce after a KWin update.
- **Settings…**, for the space between cards, from 0 to 48 px.

## For developers

<details>
<summary>Folders and checks</summary>

Read `AGENTS.md` before working in this repository. The documentation index is in `docs/README.md`.

```text
native/                 KWin effect, window controllers, and native tests
control/                system tray control
tests/                  source, package, control, and session checks
docs/                   behavior contracts and architecture
install.sh              verified installation
disable.sh              safe release and temporary disable
uninstall.sh            installed component removal
```

Run the repository checks before proposing a change:

```bash
tests/verify.sh
```

It runs the documentation, source, package and control checks. `install.sh`
runs the source, package and control checks itself before it builds. Where the
Plasma development stack is missing, `bash tests/verify-headless.sh` is a fast
pre-check: it runs the native domain tests that don't link KWin and needs only
a C++20 compiler and Qt6Core.

Changes to the compositor also need the private route matrix, a fresh login
session and physical testing. `docs/TESTING.md` describes each check and what it
proves.

</details>

## Part of Shuffle

Kadunce works on its own. In [Shuffle for Plasma](https://shuffleplasma.com), a
touch-first desktop, it is called Cards and is already set up with these:

<p align="center">
<a href="https://github.com/Good-Input-Co/kadunce"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-kadunce-dark.png"><img src="assets/readme/dock-kadunce-light.png" alt="Kadunce" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/tettegouche"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-tettegouche-dark.png"><img src="assets/readme/dock-tettegouche-light.png" alt="Tettegouche" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/temperance"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-temperance-dark.png"><img src="assets/readme/dock-temperance-light.png" alt="Temperance" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/gooseberry"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-gooseberry-dark.png"><img src="assets/readme/dock-gooseberry-light.png" alt="Gooseberry" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/split-rock"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-split-rock-dark.png"><img src="assets/readme/dock-split-rock-light.png" alt="Split Rock" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/shuffle-keyboard"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-shuffle-keyboard-dark.png"><img src="assets/readme/dock-shuffle-keyboard-light.png" alt="Shuffle Keyboard" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/output-browser"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-output-dark.png"><img src="assets/readme/dock-output-light.png" alt="Output Browser" width="112"></picture></a>
</p>

## Help and bugs

Report a bug in this repository's [Issues](../../issues).

## License

Kadunce is licensed under GPL-2.0-or-later. See `LICENSE`.

The project names and marks are not covered by that license. See
[docs/TRADEMARKS.md](docs/TRADEMARKS.md).

## Photo credits

The websites in the pictures are made up. Harbor Lights photo by
[John Christian Fjellestad](https://commons.wikimedia.org/wiki/File:Christmas_lighthouse_(13246605954).jpg)
and Palisade Head photo by
[Max Goldberg](https://commons.wikimedia.org/wiki/File:Sunrise_Over_the_North_Shore_(48645022187).jpg),
both cropped, [CC BY 2.0](https://creativecommons.org/licenses/by/2.0/).

<p align="center"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/good-input-white.png"><img src="assets/readme/good-input-ink.png" alt="Good Input" width="140"></picture><br><i>Good software starts with good input.</i></p>
