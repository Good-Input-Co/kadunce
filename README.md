<p align="center">
  <img src="assets/readme/hero-dec.jpg" alt="Spread: every card in one row on a real Shuffle desktop" width="100%">
</p>

<h1><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/name-dark.png"><img src="assets/readme/name-light.png" alt="Kadunce" width="314"></picture></h1>

Your windows as cards you can flip through, pair and arrange by touch, mouse or
keyboard. Switch it off and everything goes back to the Plasma desktop.

<p>
  <a href="#install"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/pill-install-dark.png"><img src="assets/readme/pill-install-light.png" alt="Install" width="88"></picture></a>
  <a href="#controls"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/pill-controls-dark.png"><img src="assets/readme/pill-controls-light.png" alt="Controls" width="106"></picture></a>
  <a href="docs/README.md"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/pill-docs-dark.png"><img src="assets/readme/pill-docs-light.png" alt="Docs" width="80"></picture></a>
  <a href="https://shuffleplasma.com"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/pill-shuffle-dark.png"><img src="assets/readme/pill-shuffle-light.png" alt="Shuffle for Plasma" width="189"></picture></a>
</p>

For KDE Plasma 6.7 or newer on Wayland, tested on Plasma 6.8.3. Free and open source.

## What you get

<table>
  <tr>
    <td width="50%" valign="top"><img src="assets/readme/features/cards-dec.jpg" alt="Cards on a real Shuffle desktop"><br><b>Cards</b><br>Every application window is a card, and opening an application adds one.</td>
    <td width="50%" valign="top"><img src="assets/readme/features/spread-dec.jpg" alt="Spread on a real Shuffle desktop"><br><b>Spread</b><br>Your cards in one ordered row. The one you choose becomes the card you are using.</td>
  </tr>
  <tr>
    <td width="50%" valign="top"><img src="assets/readme/features/stacks-dec.jpg" alt="Stacks on a real Shuffle desktop"><br><b>Stacks</b><br>Related cards kept together. You step through them one at a time, round and round.</td>
    <td width="50%" valign="top"><img src="assets/readme/features/bento-dec.jpg" alt="Bento on a real Shuffle desktop"><br><b>Bento</b><br>Several cards side by side in one layout. Choosing one in Spread brings the layout back.</td>
  </tr>
  <tr>
    <td width="50%" valign="top"><img src="assets/readme/features/table-dec.jpg" alt="Table on a real Shuffle desktop"><br><b>Table</b><br>Your workspaces as tabs along the top. Go to one, or carry a card to another.</td>
    <td width="50%" valign="top"><img src="assets/readme/features/auto-dec.jpg" alt="Auto layout on a real Shuffle desktop"><br><b>Auto layout</b><br>On a big display, cards lay themselves out side by side. Snap one to an edge and the rest fill in.</td>
  </tr>
</table>

## Controls

<table>
  <tr><th>Task</th><th>Touch</th><th>Keyboard</th></tr>
  <tr><td><b>Spread</b></td><td>Swipe up from the bottom edge</td><td><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/key-meta-s-dark.png"><img src="assets/readme/key-meta-s-light.png" alt="Meta+S" width="53" height="22"></picture></td></tr>
  <tr><td><b>Active card</b></td><td>Tap a card in Spread</td><td><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/key-enter-dark.png"><img src="assets/readme/key-enter-light.png" alt="Enter" width="42" height="22"></picture></td></tr>
  <tr><td><b>Bento</b></td><td>Drag a window to the left or right edge</td><td><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/key-meta-b-dark.png"><img src="assets/readme/key-meta-b-light.png" alt="Meta+B" width="53" height="22"></picture></td></tr>
  <tr><td><b>Table</b></td><td>Pull down from the top edge</td><td><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/key-meta-w-dark.png"><img src="assets/readme/key-meta-w-light.png" alt="Meta+W" width="57" height="22"></picture></td></tr>
  <tr><td><b>Plasma desktop</b></td><td>Switch Cards off in the tray</td><td><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/key-meta-esc-dark.png"><img src="assets/readme/key-meta-esc-light.png" alt="Meta+Esc" width="64" height="22"></picture></td></tr>
</table>

Kadunce's keys work only while it runs. Every other gesture, tap and key is in
[docs/INPUT.md](docs/INPUT.md).

If anything goes wrong, `Meta+Esc` puts every window back on the Plasma
desktop, and the **Cards** switch in the system tray turns Kadunce off.

## Install

**Quick start** for Arch Linux or CachyOS with Plasma 6.7 or newer, in Konsole:

```bash
sudo pacman -Syu
git clone https://github.com/Good-Input-Co/kadunce.git
cd kadunce && ./install.sh
```

Then sign out and back in. The packages the build needs, and every step
explained, are below.

<details>
<summary>Step by step</summary>

These steps are for Arch Linux or CachyOS running KDE Plasma 6.7 or newer in a
Wayland session, the default on both. Kadunce is built on your computer from
this page's code, so you type a few commands into **Konsole**, Plasma's
terminal. Open it from the application launcher.

### 1. What you need

Check your Plasma version. It must say 6.7 or higher:

```bash
plasmashell --version
```

Bring the computer up to date. If you just did this for another part of the
suite, skip it:

```bash
sudo pacman -Syu
```

Restart the computer only if that update installed a new `kwin`,
`plasma-workspace` or kernel (`linux`, or `linux-cachyos` on CachyOS): Kadunce is built against what is
installed, so that has to be what is running.

Then install what the build needs. Type your password when asked, and answer
`Y`:

```bash
sudo pacman -S --needed base-devel git cmake extra-cmake-modules ripgrep python perl file qt6-base qt6-declarative qt6-tools kwin kdecoration kcoreaddons kconfig ki18n kservice kglobalaccel kstatusnotifieritem libxcb vulkan-headers
```

If pacman says a package **is up to date -- skipping**, or **there is nothing
to do**, that is normal: it is already installed.

### 2. Download

This puts the code in a folder called `kadunce` in your home folder. Use
`git` rather than GitHub's Download ZIP, so a later update is one command:

```bash
cd ~
git clone https://github.com/Good-Input-Co/kadunce.git
cd kadunce
```

### 3. Install

```bash
./install.sh
```

The installer checks the code, builds it and counts its six steps, `[1/6]` to
`[6/6]`. At step 5 a password window asks to put
Kadunce's plugin in place for KWin; type your password there. Don't restart
the computer until it says **All six installation steps completed**.

### 4. Finish

Sign out and back in, so KWin starts with Kadunce loaded.

### 5. Check it worked

- A **Cards** icon is in the system tray. If you don't see it, click the small
  arrow at the tray's end.
- Press `Meta+S`, or swipe up from the bottom edge of a touchscreen. Your open
  windows lay out as cards in a row, Spread. Pick one to use it.
- `Meta+Esc` puts every window back on the Plasma desktop at any time.

### 6. Update

After every system update that brings a new KWin, run the installer again, or
choose **Repair for current KWin…** in the Cards menu. To get a newer Kadunce:

```bash
cd ~/kadunce
git pull
./install.sh
```

If you had Cards switched off, they stay off.

### 7. Turn off or uninstall

To turn Kadunce off without removing it, click the **Cards** switch in the
system tray, or run:

```bash
cd ~/kadunce
./disable.sh
```

Every window goes back to Plasma. The Cards switch turns it on again.

To remove it:

```bash
cd ~/kadunce
./uninstall.sh
```

A password window asks to remove the plugin. Sign out and back in afterwards.
Your settings stay, in `kaduncerc` and in kwinrc's `[Effect-kadunce]`, for a
later install. To delete the download too, run `rm -rf ~/kadunce`. The
packages from step 1 can stay; Plasma uses most of them.

</details>

## Displays

Every window is a card, on every display. A small display shows one card at a
time, or a Bento pair. A big display lays its cards side by side, and a card you
pick joins what is already open.

Each display has its own Spread, with its own cards: a card belongs to the
display it stands on, and its display's context line names it. Carry or send a
card to another display and it goes with its Stack, to be shown there. The
primary display, the one you choose, else your touchscreen, else the largest,
takes the cards of a display you unplug.

### Auto layout on a big display

Drag a window to the middle of a side edge and it takes a full-height column
on that side. The bottom quarter of the edge puts it under whatever is already
on that side, and the top quarter puts it on top. A filled box shows where it
will land. With one card open, the next window you open pairs with it. New windows
fill the open room, or join the shortest column, or start a new one, whichever
keeps every window larger. Once the screen is full, Kadunce lays everything out
evenly and keeps your snapped card on its side. If even that cannot fit, the
window you used longest ago steps back into Spread. Drag a divider to fine-tune.

### Prefer your own layout?

If auto layout isn't your thing, keep a display as ordinary windows (below),
draw zones for it with `Meta+T` and switch to them with `Meta+Shift+B`.

<details>
<summary>More about displays</summary>

- A window you carry to another display belongs to that display from then on.
- Unplug the display holding Spread and its cards move to the next one; plug it
  back in and they return. Unplug another display and its cards stay in Spread.
- Search floats on any display, and joins Spread once Spread is open.
- The swipe up to Spread and the pull down to Table work on any display a
  touchscreen drives.
- You can keep other displays as ordinary windows instead, with
  `kaduncerc` `[Spread] OtherDisplays=windows`. There an edge snap arranges
  every window into one Bento layout, or into your zones.

</details>

<details>
<summary>More about cards, Bento and Table</summary>

- A Bento pane's card in Spread sits beside its partners in the layout's order
  until you move it. A window that leaves a layout becomes its own card. Each
  display has one Bento layout at a time.
- Each workspace in Table keeps its own cards and Bento layouts. An empty one
  goes away unless you named it.

</details>

## The Cards menu

Click the **Cards** icon in the system tray to turn Kadunce on or off.

<details>
<summary>What the menu holds</summary>

- **Cards on**, the same switch.
- Which KWin Kadunce was built for, and **Repair for current KWin…**, which
  rebuilds it after a KWin update.
- **Monitors use my zones (Meta+T)**, which switches a display kept as ordinary
  windows between filling itself and your zones, like `Meta+Shift+B`.
- **Settings…**, where you set the gutter around the Active card, 0 to 48 px,
  10 px by default. Bento's panes stand that far apart too.

Every word the menu shows can be translated, and comes in German, French, Spanish and Brazilian Portuguese as well as English.

</details>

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

Kadunce works on its own. Shuffle calls it Cards.
[Shuffle for Plasma](https://shuffleplasma.com) is a touch-first desktop with
the parts already set up to work together.

<p align="center">
<a href="https://github.com/Good-Input-Co/kadunce"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-kadunce-dark.png"><img src="assets/readme/dock-kadunce-light.png" alt="Kadunce" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/tettegouche"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-tettegouche-dark.png"><img src="assets/readme/dock-tettegouche-light.png" alt="Tettegouche" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/temperance"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-temperance-dark.png"><img src="assets/readme/dock-temperance-light.png" alt="Temperance" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/gooseberry"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-gooseberry-dark.png"><img src="assets/readme/dock-gooseberry-light.png" alt="Gooseberry" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/split-rock"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-split-rock-dark.png"><img src="assets/readme/dock-split-rock-light.png" alt="Split Rock" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/shuffle-keyboard"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-shuffle-keyboard-dark.png"><img src="assets/readme/dock-shuffle-keyboard-light.png" alt="Shuffle Keyboard" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/output-browser"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-output-dark.png"><img src="assets/readme/dock-output-light.png" alt="Output Browser" width="112"></picture></a>
</p>

## Help and bugs

Report a bug in this repository's [Issues](../../issues).

## License

Kadunce is licensed under GPL-2.0-or-later. See `LICENSE`.

The project names and marks are not covered by that licence. See
[docs/TRADEMARKS.md](docs/TRADEMARKS.md).

<p align="center"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/good-input-white.png"><img src="assets/readme/good-input-ink.png" alt="Good Input" width="140"></picture><br><i>Good software starts with good input.</i></p>
