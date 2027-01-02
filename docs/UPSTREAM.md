# KDE bugs we could report or fix

Problems in KDE's software that we found or worked around while building Kadunce
and the programs that work with it. Only the first has been sent, as KDE bug
526861. Check any other against KDE's current code before you send it.

How sure we are: **measured** on a running system, **source** for read in KDE's
code, or **inferred**.

## Ready or nearly ready to send

| What goes wrong | Where | How sure | Send as |
| --- | --- | --- | --- |
| After a drag is cut short with the finger down, the next touch drag moves no window, and a tap can be lost. Kadunce avoids it when it cancels a drag. `Escape` during a touch drag in KWin still causes it. | KWin move filter | measured, scene `touch-after-carry-runtime` | sent: KDE bug 526861, closed |
| The on-screen keys come up whenever an app enables a field soon after any touch, such as a new tab or window. | KWin input method | source, and by hand | report, or a patch showing keys only for a touch on the field |
| Turning automatic keys off also stops explicit requests for them. | KWin input method | source | report |
| A request to show the keys does nothing until you have touched a field once in the session. | KWin input method | measured | report |
| When the space below the keys grows, they stay where they were, floating. | KWin input panel | measured | report or small patch |
| An overlay opened after the keys covers them. | KWin stacking | measured | report |
| A task list hiding hidden windows loses every minimized one on Wayland. | libtaskmanager | measured | report. It may be deliberate. |
| Key sounds can't be switched on. The build option is `PLASMA_KEYBOARD_SOUNDS_ENABLED`, but the code reads `PLASMA_KEYBOARD_SOUND_ENABLED`. | Plasma Keyboard | source | one-line patch |
| After you reinstall an effect it is reported as loaded, but the old build runs until you log out. | KWin effect loading | measured | report |
| When a monitor is made primary, the tablet's desktop goes black, also without Kadunce. | plasma-workspace | measured once | report, once we can repeat it |
| The first time you open Recent, it can leave out the file after one that no longer exists. Tettegouche reads it twice. | kio-extras Recent | measured, 3 of 8 test runs | report |
| Switching back to an account that signed in automatically starts a second copy of its desktop. It never finishes loading, and the screen stays gray. Only sessions with the logind Service `plasmalogin` are reused, not `plasmalogin-autologin`. SDDM fixed the same check by accepting `sddm-autologin`. | Plasma Login Manager | measured and source, still in KDE's main branch | report, or one-line patch |

## Missing features

These could be feature requests or small patches:

- A dock that isn't KDE's can use the task manager's menu, icon placement and
  badges.
- Any task applet can use `Meta` and a number.
- A program can know when a window touches a panel.
- An effect can learn which display a touchscreen drives, and whether a window
  is a layer surface.
- An effect that watches input is told when a touch is canceled.
- Edge tiling can be off for one move.
- From the Shuffle Keyboard: shortcuts, showing the keys without a text field,
  and a height you can set.

## Seen, but not explained

- A window maximized and minimized in one call can keep too short a frame.
- A window without a title appears at the bottom of the tablet.
- The keyboard's handle stops working after a monitor is unplugged.
- A layer surface can keep the wrong width.
