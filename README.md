<p align="center">
  <img src="assets/readme/hero-1226.jpg" alt="Spread: Harbor Lights in the middle of a row of cards, with the next card on each side, over a night sky" width="100%">
</p>

<h1><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/name-dark.png"><img src="assets/readme/name-light.png" alt="Kadunce" width="314"></picture></h1>

Kadunce turns your KDE Plasma windows into cards. Flip through them, put two
side by side or stack them, by touch, mouse or keyboard. Switch it off at any
time and your windows go back to the Plasma desktop.

<p>
  <a href="#install"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/pill-install-dark.png"><img src="assets/readme/pill-install-light.png" alt="Install" width="88"></picture></a>
  <a href="#controls"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/pill-controls-dark.png"><img src="assets/readme/pill-controls-light.png" alt="Controls" width="106"></picture></a>
  <a href="docs/README.md"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/pill-docs-dark.png"><img src="assets/readme/pill-docs-light.png" alt="Docs" width="80"></picture></a>
  <a href="https://shuffleplasma.com"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/pill-shuffle-dark.png"><img src="assets/readme/pill-shuffle-light.png" alt="Shuffle for Plasma" width="189"></picture></a>
</p>

Free and open source, for KDE Plasma 6.7 or newer on Wayland. Tested on every
Plasma release since 6.7. Works on its own; part of Shuffle for Plasma.

## What you get

<table>
  <tr>
    <td width="50%" valign="top"><img src="assets/readme/features/cards-1226.jpg" alt="One card, a magazine page, filling the desktop above the dock"><br><b>Cards</b><br>Each app window becomes a card. Open another app and you get another card.</td>
    <td width="50%" valign="top"><img src="assets/readme/features/spread-1226.jpg" alt="Spread with a cabin page in the middle and a card on each side"><br><b>Spread</b><br>All your cards in one row. Swipe through them and tap the one you want.</td>
  </tr>
  <tr>
    <td width="50%" valign="top"><img src="assets/readme/features/stacks-1226.jpg" alt="A Stack: the Palisade Head page in front, with the tops of the cards behind it showing"><br><b>Stacks</b><br>Keep cards that go together in one pile, and step through them.</td>
    <td width="50%" valign="top"><img src="assets/readme/features/bento-1226.jpg" alt="Two cards side by side, a cabin booking and a photo guide"><br><b>Bento</b><br>Put two cards side by side and drag the line between them.</td>
  </tr>
  <tr>
    <td width="50%" valign="top"><img src="assets/readme/features/table-dec.jpg" alt="Table: workspaces as tabs along the top, with the card in the fifth one listed below it"><br><b>Table</b><br>Your workspaces as tabs along the top. Open one, or drag a card onto it.</td>
    <td width="50%" valign="top"><img src="assets/readme/features/board-dec.jpg" alt="A photo and a trip plan side by side on a monitor"><br><b>The Board</b><br>Your cards stand in one row. A bigger display shows more of them at once.</td>
  </tr>
</table>

These pictures show Kadunce on the full Shuffle desktop. The bars and the dock
are separate parts. Kadunce works with your own Plasma panels.

## Before you install

- **You rebuild it after each KWin update.** Kadunce is built for the KWin on
  your computer. After an update brings a new one, Cards stay off and you have
  the ordinary Plasma desktop until you run the installer again.
- **It turns some Plasma features off while it runs:** KDE's Overview with its
  gestures and keys, tiling at the screen edges, separate desktops for each
  display, and the pop-up when you change desktop. The top left corner opens
  Table, unless you gave it another job. Everything comes back when you switch
  Kadunce off.
- **You don't need a touchscreen.** It works with a mouse and keyboard too.
- **We test only on Arch Linux and CachyOS.** It doesn't run on X11.

[What it doesn't do yet](docs/LIMITATIONS.md) has the rest.

## Controls

<table>
  <tr><th>Task</th><th>Touch</th><th>Keyboard</th></tr>
  <tr><td><b>Spread</b></td><td>Swipe up from the bottom edge</td><td><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/key-meta-s-dark.png"><img src="assets/readme/key-meta-s-light.png" alt="Meta+S" width="53" height="22"></picture></td></tr>
  <tr><td><b>Active card</b></td><td>Tap a card in Spread</td><td><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/key-enter-dark.png"><img src="assets/readme/key-enter-light.png" alt="Enter" width="42" height="22"></picture></td></tr>
  <tr><td><b>Bento</b></td><td>Drag a window to the left or right edge of a card</td><td><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/key-meta-shift-b-dark.png"><img src="assets/readme/key-meta-shift-b-light.png" alt="Meta+Shift+B" width="83" height="22"></picture></td></tr>
  <tr><td><b>Table</b></td><td>Pull down from the top edge</td><td><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/key-meta-w-dark.png"><img src="assets/readme/key-meta-w-light.png" alt="Meta+W" width="57" height="22"></picture></td></tr>
  <tr><td><b>Plasma desktop</b></td><td>Switch Cards off in the tray</td><td><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/key-meta-esc-dark.png"><img src="assets/readme/key-meta-esc-light.png" alt="Meta+Esc" width="64" height="22"></picture></td></tr>
</table>

`Meta+Esc` puts every window back on the Plasma desktop. Press it again, or use
the **Cards** switch in the system tray, to turn Kadunce back on.

Every other gesture and key is in [docs/INPUT.md](docs/INPUT.md).

## The Board

Each display's cards stand in one row. We call that row the Board. When two or
more cards share the screen, that's Bento.

A tablet shows one card, or two side by side. A 28-inch monitor shows two, and
an ultrawide three or four. The rest wait just out of view. A window you open
stands right after the card you are using.

### Move and arrange cards

Drag a window by its title bar. A mark shows where it will land:

| Drop it on | What happens |
| --- | --- |
| The left or right side of a card | They stand side by side |
| The top or bottom of a card | One stands above the other |
| The middle of a card | They trade places |
| The middle of a card, after holding | They become a Stack |
| The left or right edge of the display, holding | The row moves that way |
| The top edge | It becomes a full card |
| The bottom edge | It goes back to the Plasma desktop |

| Keys | What happens |
| --- | --- |
| `Meta+Left`, `Right`, or `Meta` and the wheel | Go to the card beside, then to the next display |
| `Meta+Shift+Left`, `Right` | Move the card along the row |
| `Meta+Shift+B` | Put the card beside its neighbor, or take them apart |
| `Meta+Shift+Up`, `Down` | Make a shared card a full card, and put it back |
| `Meta+B` | Give the cards in view the same width |
| `Meta+Ctrl` and the wheel | Go to the next workspace |

Plasma's Zoom uses some of the same keys. To free them, change Zoom's shortcuts
in System Settings › Accessibility.

On a monitor, drop a lone card at a side for half the screen or near a corner
for a quarter, or drag its edges.

<details>
<summary>More about displays, cards and Table</summary>

- Each display has its own Spread. A card you carry to another display stays
  there, with its Stack.
- Unplug a display and its cards move to another. Plug it back in and they
  return.
- Minimized windows stay in Spread, dimmed. Tap one to bring it back where it
  was.
- Each workspace in Table keeps its own cards. An empty one goes away unless you
  named it.

</details>

## Install

**Quick start** for Arch Linux or CachyOS with Plasma 6.7 or newer. Paste this
into Konsole, Plasma's terminal:

```bash
sudo pacman -Syu --needed base-devel git cmake extra-cmake-modules ripgrep python perl file qt6-base qt6-declarative qt6-tools kwin kdecoration kcoreaddons kconfig ki18n kservice kglobalaccel kstatusnotifieritem libxcb vulkan-headers
cd ~ && git clone https://github.com/Good-Input-Co/kadunce.git
```

If the first line updated Plasma or the kernel, restart the computer first. Then
run this, and sign out and back in when it finishes:

```bash
cd ~/kadunce && ./install.sh
```

<details>
<summary>Step by step</summary>

Kadunce is built on your computer from the code on this page, so you type a few
commands into **Konsole**, Plasma's terminal. Open it from the application
launcher.

### 1. What you need

Check your Plasma version. It must say 6.7 or higher:

```bash
plasmashell --version
```

Bring the computer up to date. If you just did this for another Good Input app,
skip it:

```bash
sudo pacman -Syu
```

Restart if that updated `kwin`, `plasma-workspace` or the kernel (`linux`, or
`linux-cachyos` on CachyOS). Kadunce is built for the versions you have
installed, so those need to be the ones that are running.

Then install what the build needs. Type your password when asked, and answer
`Y`:

```bash
sudo pacman -S --needed base-devel git cmake extra-cmake-modules ripgrep python perl file qt6-base qt6-declarative qt6-tools kwin kdecoration kcoreaddons kconfig ki18n kservice kglobalaccel kstatusnotifieritem libxcb vulkan-headers
```

If pacman says a package **is up to date -- skipping**, or **there is nothing to
do**, that is normal: it is already installed.

### 2. Download

This puts the code in a folder called `kadunce` in your home folder. Use `git`,
not GitHub's Download ZIP, so that a later update is one command.

```bash
cd ~
git clone https://github.com/Good-Input-Co/kadunce.git
cd kadunce
```

### 3. Install

```bash
./install.sh
```

The installer checks the code, builds it and counts its steps from `[1/6]` to
`[6/6]`. At step 5 a window asks for your password, to put the plugin in place
for KWin. Don't restart the computer until it says **All six installation steps
completed**.

### 4. Finish

Sign out and back in, so KWin starts with Kadunce.

### 5. Check it worked

1. Look for the **Cards** icon in the system tray. If you don't see it, click
   the small arrow at the end of the tray.
2. Press `Meta+S`, or swipe up from the bottom edge of a touchscreen. Your
   windows show as cards in a row. Pick one.

### 6. Update

After a system update that brings a new KWin, run `./install.sh` again, or
choose **Repair for current KWin…** in the Cards menu. To get a newer Kadunce:

```bash
cd ~/kadunce
git pull
./install.sh
```

If you had Cards switched off, they stay off.

### 7. Turn off or uninstall

To turn Kadunce off and keep it, use the **Cards** switch in the system tray, or
run `./disable.sh` in `~/kadunce`. Your windows go back to Plasma.

To remove it:

```bash
cd ~/kadunce
./uninstall.sh
```

It asks for your password. Sign out and back in afterwards. Your settings stay,
in case you install it again. To delete the download too, run `rm -rf
~/kadunce`. Plasma uses most of the packages from step 1, so they can stay.

</details>

The Cards menu in the system tray has the on and off switch, **Repair for
current KWin…** and **Settings…**. In Settings you set the space between and
around cards, from 0 to 48 px. The menu is in English, German, French, Spanish
and Brazilian Portuguese.

## For developers

<details>
<summary>Working in this repository</summary>

Start with [AGENTS.md](AGENTS.md), the rules for working here.
[docs/README.md](docs/README.md) lists every other page, and
[docs/TERMINOLOGY.md](docs/TERMINOLOGY.md) explains the words. Run
`tests/verify.sh` before you propose a change.

| Path | What it is |
| --- | --- |
| `native/` | The KWin effect and its tests |
| `control/` | The Cards switch and menu in the system tray |
| `tests/` | The checks |
| `docs/` | How Kadunce behaves and how it is built |
| `install.sh` | Checks, builds and installs Kadunce |
| `disable.sh` | Turns it off and gives your windows back |
| `uninstall.sh` | Removes it |

`tests/verify.sh` checks the documents, words, source, package, tray control and
switching off. Without Plasma's development packages, run `bash
tests/verify-headless.sh`.

A change to the effect also needs the full run in private desktops
(`tests/verify-integrated-carry.sh`), a new login and a check by hand.
[docs/TESTING.md](docs/TESTING.md) describes each check.

</details>

## Part of Shuffle

Kadunce works on any Plasma desktop. [Shuffle for
Plasma](https://shuffleplasma.com) is a desktop for any PC, especially tablets,
with all the parts set up to work together. It calls Kadunce **Cards**.

<p align="center">
<a href="https://github.com/Good-Input-Co/kadunce"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-kadunce-dark.png"><img src="assets/readme/dock-kadunce-light.png" alt="Kadunce" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/tettegouche"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-tettegouche-dark.png"><img src="assets/readme/dock-tettegouche-light.png" alt="Tettegouche" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/temperance"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-temperance-dark.png"><img src="assets/readme/dock-temperance-light.png" alt="Temperance" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/gooseberry"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-gooseberry-dark.png"><img src="assets/readme/dock-gooseberry-light.png" alt="Gooseberry" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/split-rock"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-split-rock-dark.png"><img src="assets/readme/dock-split-rock-light.png" alt="Split Rock" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/shuffle-keyboard"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-shuffle-keyboard-dark.png"><img src="assets/readme/dock-shuffle-keyboard-light.png" alt="Shuffle Keyboard" width="112"></picture></a> <a href="https://github.com/Good-Input-Co/output-browser"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/dock-output-dark.png"><img src="assets/readme/dock-output-light.png" alt="Output Browser" width="112"></picture></a>
</p>

## Help and bugs

Report a bug in this repository's [Issues](../../issues). Say what you did, what
happened, and your Plasma version (`plasmashell --version`).

## License

Kadunce is licensed under GPL-2.0-or-later. See [LICENSE](LICENSE).

The project names and marks are not covered by that license. See
[docs/TRADEMARKS.md](docs/TRADEMARKS.md).

<p align="center"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/good-input-white.png"><img src="assets/readme/good-input-ink.png" alt="Good Input" width="140"></picture><br><i>Good software starts with good input.</i></p>
