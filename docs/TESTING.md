# Testing

How to check Kadunce, from the quickest check to trying it by hand on a
touchscreen, and what each result tells you.

Run this first:

- `bash tests/verify-headless.sh` on a computer without Plasma
- `tests/verify.sh` on Arch Linux or CachyOS with the build packages installed

A **scene** is a script that runs one situation in a private KWin, which can't
reach your desktop.

## What each check proves

| Check | Where it runs | Proves | Does not prove |
| --- | --- | --- | --- |
| `bash tests/verify-headless.sh` | Source and build only | Rules that need no KWin. It needs a C++20 compiler and Qt6Core. | Anything that uses KWin. It is never enough for a release. |
| `tests/verify.sh` | Source and build only | Documents, plain text, translated words, source rules, repainting, the package, the tray control and disabling. Run it on every change. | How Kadunce behaves when it runs |
| `bash tests/verify-integrated-carry.sh` | Private compositors | Every scene, and the native tests | The installed system, looks and hardware |
| `bash tests/verify-live-control.sh` | Your desktop, read-only | The tray control is there, active, and has its switch | That it starts with the session, or any gesture |
| Checking by hand | Your desktop | What only real hardware shows: feel, touch, the screen edge, a detachable keyboard, displays and the on-screen keys | What a test already proves |

Installing, switching the effect, sending input, restarting and logging out
change a real session. The person whose session it is installs, restarts and
logs out (`AGENTS.md` § Installation handover), whatever the task says.
Switching the effect or sending input there needs a task that says so in words.
A request to test the source or a private run doesn't.

- Report the build, the scenes, the tray control, the installed build and the
  check by hand separately.
- A source check proves less than a scene, and a scene less than a check by
  hand.
- A check you skipped hasn't passed.

`tests/verify.sh` piped into `grep` or `tail` reports the pipe's exit status.
Send it to a log and read its own status, and never commit in the same command
after a pipe:

```bash
tests/verify.sh >LOG 2>&1; echo "EXIT=$?"
```

### On GitHub

| Workflow | What it does |
| --- | --- |
| `Arch current` | Runs `tests/verify.sh` on every pull request, on `main` and daily, with Arch Linux's current KDE and Qt and stock KWin. A change to `.md` files alone runs only `verify-docs.py` and `verify-public.py`. A pull request merges only once it passes. |
| `Scenes` (`scenes.yml`) | Runs a chosen list of scenes on pull requests, in five parts at once, on a fixed Arch Linux image |
| `Next Plasma` (`kde-unstable.yml`) | Builds and checks against the next Plasma, daily and when the plugin changes |
| `Upstream watch` (`upstream-watch.yml`) | Looks twice a day for new KDE releases, and tests them |
| `Commit credit` (`credit.yml`) | Checks who commits are credited to |

## Private route matrix

This runs every scene, from the root of the repository:

```bash
bash tests/verify-integrated-carry.sh
```

While you work on one change, name only the scenes it touches:

```bash
KADUNCE_GATE_SCENES="output-unplug-runtime desktop-bezel-runtime" bash tests/verify-integrated-carry.sh
```

- Run every scene before you hand a build over.
- `KADUNCE_GATE_JOBS` sets how many private compositors run at once. The default
  is 4.
- Every scene runs even after one fails, and each failure names its log.
- If the full run gets much slower, find out why before you add scenes.

The script copies the source and tests and records their revision and hashes. It
builds the plugin, a version for a virtual tablet, and the test probe once. Then
it runs the native tests and the scenes:

| Group | What the scenes cover |
| --- | --- |
| Board | Placing, sizing, stacking, scrolling, keys, sleeping cards, Spread, upright and wide displays, Settings |
| Sign-in | Windows that come back to their display, workspace and place |
| Displays | Every display with cards, unplugging and plugging in, a closed lid, dragging between displays |
| Connected and Solo | The older layouts, their keys and Stacks |
| Monitors kept as windows | First entry, leaving, canceling, exchanging panes and giving back |
| Spread | Moving cards, Stacks, canceling and interrupted motion |
| Apps | Apps that size themselves, full screen, launches and dialogs |
| On-screen keys | Where they come from and how cards make room |
| Table | Touch, pointer and keys, with separate cards for each workspace |
| Safety | Unloading, giving windows back and the tray control |

Each scene has a private display, runtime folder and D-Bus session. The last
step reads the live tray control and changes nothing. The script never installs,
sends input to the real session, switches the effect, restarts Plasma or runs
repair. Keep the folder it names until the change is accepted or dropped.

A new scene goes into the list in `tests/verify-integrated-carry.sh` in the same
change. `tests/verify-source.sh` fails for a scene that isn't listed.

Scenes can't show these. Check them by hand:

- How it looks, and how smoothly it moves
- Leaving full screen, and suspend and resume
- Moving windows between displays at fractional scale
- Real touch and keys
- Carrying a window from another display onto a touchscreen's display

The virtual displays aren't built-in panels and have no touchscreen. Most scenes
let only a touchscreen's display hold cards, so they need the virtual tablet.
These don't: `spread-display`, `connected`, `connected-stacks`, `stacks-stress`
and `connected-sizes`, each with `-runtime`. Most scenes also set `[Board]
Always=false`. A Board scene switches its Board on.

### Running one scene

`tests/unload-probe/` holds the scenes and their helper programs. Each is a
`*-session.sh` script:

```bash
KADUNCE_PROBE_SESSION=start-cards-runtime-session.sh KADUNCE_RUNTIME_BUILD=<build> bash tests/verify-unload-isolated.sh
```

| Variable | What it sets |
| --- | --- |
| `KADUNCE_RUNTIME_BUILD` | The build that a `*-runtime-session.sh` scene loads. The list in `tests/verify-integrated-carry.sh` says which scenes need the virtual tablet, a build changed by `tests/virtual-tablet.patch`. |
| `KADUNCE_TEST_INPUT_METHOD` | The keyboard for the keyboard scenes, normally `shuffle-keyboard`. Putting the keys away needs Shuffle Keyboard 0a8a6ea or later, and sliding keys dca6a09 or later. |
| `KADUNCE_TEST_LAUNCHER` | The launcher for the search scene, normally the installed `tettegouche` |
| `KADUNCE_TEST_SCALE` | Runs the virtual tablet as a 2560x1600 display at that scale, for the scenes below |
| `KADUNCE_TEST_OUTPUT_COUNT` | The number of displays, `1` or `2` |
| `KADUNCE_DAY_SHAPE` | The display size for `board-day`, `board-arrive` and `board-reach` |
| `KADUNCE_TEST_KWIN` | A private KWin (§ Private compositor rules) |

`KADUNCE_TEST_SCALE` works with `spread-fingers`, `spread-bento-top`,
`spread-pair-close`, `spread-pair-drop`, `solo-stack-halves`, `flick-ask`,
`keyboard` and `keyboard-offscreen`, each with `-runtime`. `snap-session.sh`
needs `jq`.

The probe runs the real `WorkspaceInputRouter` against a stand-in for the
effect, and a real Wayland client counts the input it gets. A count of zero
proves nothing unless normal input arrives. The probe sends input and has no
install rules. Never load it into a real desktop.

Table's scenes run with KWin's animations forced on, since software rendering
turns them off; `table-preview-runtime` runs without Kadunce, through the
test-only effect `table-proof.cpp`. `table-runtime` needs Kadunce's own edges on
the tablet fixture, `keyboard-table-runtime` and `keyboard-board-runtime` a real
input method, and `table-pointer-runtime`, `spread-fingers-runtime` and
`board-gutter-runtime` run with global shortcuts, which the corner and `Meta+W`
need. `table-multidisplay-runtime` reads its result from one photograph through
`capture-shares.py`.

## Keeping the pages true

`tests/verify-docs.py` fails when a page falls behind the code:

- Every D-Bus call and settings key in the source, and every key in
  `KadunceKeys.h`, must be named on its page. The script lists the few that are
  Kadunce's own records or belong to KWin.
- A branch that changes `native/src` or `control` must also change a page, in the
  same commit as its last such change or later. If no page needs one, a commit
  message there says why, with a line such as `Docs: none, a crash fix`.

## Before a release

All of these must be true:

1. You know the exact source, and it has no unexpected changes.
2. The build and the native tests pass.
3. `tests/verify.sh` passes.
4. Every scene passes, and no test was made weaker.
5. After installing, the running build is the right one (§ Confirming the
   running build) and `tests/verify-live-control.sh` passes.
6. What changed passes by hand (§ Bounded physical checklist).

Don't release after a failure in the tray control, the source check, giving
windows back, unloading or a scene. If the test setup fails, fix the setup and
run again. Never change Kadunce to work around a setup problem you haven't
explained.

## Refactoring

A refactor must not change behavior. Keep one owner for each piece of changing
state, typed calls between the controllers, prepared changes, and drawing that
only reads. You may rename and move code freely within the limits in
`ARCHITECTURE.md`, as long as this stays true:

| Behavior | What tests it | What still needs a tablet |
| --- | --- | --- |
| The gap around the Active card follows the display and stays in its limits (`ITASCA-VISUAL-LANGUAGE.md` § Kadunce geometry) | Layout, window handling | Real apps' minimum sizes |
| Giving a window back restores its desktop state, maximized and full screen too | Window handling, giving back | Repainting, focus, first size |
| Spread's card sizes (`ITASCA-VISUAL-LANGUAGE.md` § Kadunce geometry) | Layout, model | Smooth motion, clipping |
| Stacks keep their cards, order and front card | Model, adding, stepping, canceling | Windows opening and closing |
| Cards beside the Active one never show on another display | Paint route, source checks | Clipping at fractional scale |
| KWin's moves and panel input stay with KWin and panels | Panel and input routes | The order of KWin and touch |
| A tap outside a guest closes it, and a swipe doesn't count as a tap | Guest input | Real closing, swiping away |
| A new app takes the guest's place before it is Active | Arrival, launch identity | Splash screen, main window, focus |
| A companion guest holds the middle only in Spread, and a second one closes the first | Companion guest | A real companion's card and keys |
| Focus given back as a guest closes keeps Spread | Companion focus, with the real Gooseberry | The dock and Search in turn |
| Every card stands in the Active card's place, none touching the bottom edge, and each goes back | Adopt reach | Shuffle's bottom bar clearing at switch-on |
| A card maximized behind the Active one goes back to its place, and is given back maximized | Late maximize | The bottom bar clearing at sign-in |
| A maximized Active card goes to the desktop, and calling it later shows it there | Fill return | A real app's maximize button |
| Cards held aside while the desktop shows stay in the dock, also X11 apps | Fill return, X11 fill return | An X11 app such as Spotify |
| An app launched over the Active card takes its place without showing Spread | Active launch | A window grown over the card |
| The switch works without the effect | Control, live control, repair | Switching by hand |

## Reading a probe run

- **Don't edit or build while a scene runs.** `tests/verify-unload-isolated.sh`
  builds the probe from your working tree and loads the build you name. A change
  midway gives an empty or cut-off log that looks like a pass.
  `tests/verify-integrated-carry.sh` copies the source first, but its last
  checks read your working tree.
- **Look for the `PASS:` line.** A scene that fails when run alone stops without
  one. Read `session.log` in the folder named on the first line. The full run
  prints the log of each scene that fails.
- **A scene must be listed** in `tests/verify-unload-isolated.sh`. Any other is
  refused before it starts. Leave out a scene that can't run yet.
- **Displays are 1280x800** unless that script gives a scene another size. It
  uses 2560x1440, 2560x1600, 1920x1080, 2195x1463, 3440x1440 and 1440x2560. At
  1280x800 a display holds at most two panes, and the wider of two is about 780
  px. A test that expects more will fail there.
- **The test may be wrong, not the code.** Find which part of the check is
  false, with temporary log lines and one scene. Run the same scene on `main`
  before you change Kadunce.
- **Qt logs to the journal.** A Qt program prints to stderr only with
  `QT_FORCE_STDERR_LOGGING=1`. The effect's log lines never reach `session.log`.
  Read state with `qdbus6 org.kde.KWin /Kadunce workspaceContext`,
  `nativeCarryState`, `nativeMoveTrace`, `outputStageState` or `tableState`, and
  check that `ownershipViolations` and `cardBookMismatches` are empty.
- **Wait for a state, not a time.** Poll with a limit, and never use a fixed
  sleep. Scenes run slower side by side.

## Failure classification

If a test can't reach D-Bus, the display or a socket, fix the test setup. It
doesn't mean that Kadunce is broken or the switch is missing.

| First failure | What to do |
| --- | --- |
| Can't open the bus or display | Fix permissions or the connection. Don't change Kadunce. |
| Build, link or missing package | Install what is missing |
| The program never starts, or the log is empty | Check the build, script, launcher and permissions |
| Unknown scene | Use a listed one. Don't work around the list. |
| KWin or the plugin won't load | Check the KWin version, the path and the file's hash |
| It stops after some progress | Look at the last step that finished |
| A check fails after a good start | Look at Kadunce's behavior, or the probe (§ Reading a probe run) |
| A portal, FUSE or PipeWire warning | Find out whether what the test needs really failed |

### Before you change code

1. Write down the command, the revision, the build folder and where the check
   runs.
2. Check that the programs, libraries, scripts and plugin paths exist.
3. For a private compositor, check that every runtime and socket path is private
   to the test.
4. For a live read-only check, use the session you are in. Never make up D-Bus
   or display addresses.
5. Save and report the first line that fails, the exit code and where the check
   ran.

Never make an ordinary test pass by weakening a sandbox, changing owners or
modes on `/run/user`, opening D-Bus over TCP or using administrator rights.

### Live D-Bus diagnostics

Treat a missing bus address, `EPERM`, `EACCES`, a refused connection or a missing
display as a setup problem. It can be Kadunce's fault only when the bus works and
its service is missing, a call fails, or the installed plugin differs from the
source. Run `tests/verify-live-control.sh` only in the real graphical session.

### Private compositor rules

Use the scripts here and their listed scenes. Keep all of this private to the
test:

- `XDG_RUNTIME_DIR`, and the folders for config, cache, data and state
- The display sockets and the D-Bus session
- The KWin program and plugin being tested, and the logs

Then:

- Stop only the processes your test started. Never stop every `kwin_wayland`,
  `dbus-daemon`, Xwayland or Plasma process by name. If you aren't sure whose a
  process is, stop there.
- Never run a test script against the live session. Outside a private
  compositor, never start `plasmashell`, script panels, or kill by `$PPID`. This
  once froze a whole computer. If you can't measure something privately, hand it
  over as you would an installation.
- Keep `TMPDIR` at `/tmp`. A Wayland socket path must fit in 108 bytes, so a
  private KWin under a longer one won't start.
- `tests/verify-unload-isolated.sh` takes a private KWin, a build folder and a
  listed scene for one command. Never export them or point them at the live
  session. Exit code 124 means it ran out of time, not why.

### Trying again

- Save one small failure, fix the setup, then try once more.
- Rebuild only after the source or a package changes.

## Confirming the running build

Before you trust a check by hand, make sure the build you mean is the one
running.

- `qdbus6 org.kde.KWin /Kadunce loadedPluginProvenance` returns the inode of the
  plugin that KWin has loaded. Compare it with `stat -c %i` on the installed
  file. KWin keeps the old plugin in memory even after the effect is reloaded.
  Only restarting KWin replaces it.
- Kadunce writes to your journal. Give a full date, because a relative one fails
  and looks empty: `journalctl --user -b --since "YYYY-MM-DD HH:MM" | grep
  Kadunce`. It names windows by app and the start of their id, never by title.
- The log never says which key was typed or where a finger, the pointer or the
  text cursor was, and nothing of typing on the lock screen. On the on-screen
  keys a run of places is what was typed. To log places in a test, set
  `QT_LOGGING_RULES=kadunce.places.info=true`.
- Set `QT_LOGGING_RULES=kadunce.pointer.info=true` for KWin to log what the
  pointer is over near a display's top edge.
- With a detachable keyboard attached, KWin is in laptop mode and the on-screen
  keys don't come up. Detach the keyboard for any check of them. To see the
  mode, run `qdbus6 org.kde.KWin /org/kde/KWin
  org.kde.KWin.TabletModeManager.tabletMode`.

## Bounded physical checklist

Check by hand only what your change touches and no test proves. Write PASS, FAIL
or NOT RUN for each, with the running build (§ Confirming the running build).

1. Open and leave Active and Spread with ordinary, maximized and full-screen
   windows. Check focus, use and restored sizes.
2. In Spread, move along the row, add and remove cards, step a Stack, lift and
   cancel, and take a card out. The selected card stays selected.
3. With a guest open, tap outside, swipe away, open it again and launch an app
   in its place.
4. Panel controls and apps get their own input, and the screen edges still work.
5. Carry a card to another display and back with `Escape`. Check layouts, room
   for the dock, scale, and that nothing shows on the wrong display.
6. Run the live control check always. Switch Cards off and on by hand, with
   every window back, only if the change touches minimizing (`CARD-LIFECYCLE.md`
   §7), giving back (§11) or the control.

Don't run a live repair for this list. The full run covers it with
`tests/verify-repair.sh`, which can't install anything.
