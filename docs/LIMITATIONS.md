# Known limits

What Kadunce doesn't do yet, or won't do.

## Things you may notice

- **You have to rebuild it after every KWin update.** The plugin is built for
  your KWin, which loads it only for that exact version.
  Until then you have plain Plasma. Run `./install.sh` again,
  then sign out and back in.
- **Bringing apps back returns one window for each app.** This is about apps
  that Shuffle or another program starts again. Two cards side by side on
  a workspace that isn't shown come back as separate cards, in the order their
  windows open. Windows that KDE reopens at sign-in all go back to their places.
- **Some windows don't join the card that opened them** (`REQUESTS.md` § Opened
  from a card). It works only if the app passes on a launch ticket. X11 apps
  don't, nor do some apps that open a file in another.
- **A few dialogs could become cards.** A Wayland dialog that doesn't name its
  parent window looks like an ordinary window. We know of none.
- **It speaks English, German, French, Spanish and Brazilian Portuguese.** No
  native speaker has checked these yet.
- **One case of switching off is untested:** whether windows return to the
  right place after you rearrange your displays in Plasma's settings.

## Technical detail

- Kadunce learns of a change of displays after KWin has moved the windows. If
  KWin moves a window to another display another way, such as with its own
  shortcut, Kadunce treats it as one that opened there. On a display kept as
  windows, an Active card moved that way stops being a card and stays outside
  that display's layout. With the Board off, Kadunce ignores a pane moved that
  way.
- With the Board off, a saved layout forms a Stack led by a pane only around
  that pane, never around one led by a card. On a display without cards, it only
  brings the windows there.
- With the Board off, a window opened from a pane joins it only on a Connected
  display. A pair set to open by itself does so from a card. From a pane, the
  layout takes the window as it takes any other.
- Guided repair, in the Cards menu, rebuilds the source kept at installation,
  runs its tests and asks for your password to replace one plugin file. It uses
  Shuffle's root-owned helper if that is installed, and otherwise
  `/usr/bin/install`. It works offline, so the build packages must already be
  installed.
- Repair writes its log to `$XDG_STATE_HOME/kadunce/repair.log`, normally
  `~/.local/state/kadunce/repair.log`. Its checksums catch accidental changes,
  but can't stop someone who already controls your account.
