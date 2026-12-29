#!/usr/bin/env bash
# Kadunce unloaded while a workspace is not shown: its windows keep the size
# their cards had, as no application out of sight draws a new one. Each stands
# whole at that size too, then and with every display unplugged later.
#
# Needs the tablet fixture, for its two displays.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
effects() { qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects."$@"; }
desk() { qdbus6 org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager."$@"; }
for attempt in {1..40}; do
    if effects loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
kscreen-doctor output.Virtual-0.scale.1.75 "output.Virtual-1.position.$((1280 * 4 / 7)),0" >/dev/null 2>&1; sleep 1
desk createDesktop 1 Other
first=$(desk current)
other=$(qdbus6 --literal org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager.desktops | grep -o '[0-9a-f-]\{36\}' | grep -v "$first" | head -1)
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
qdbus6 co.goodinput.UnloadClient /Client hideMain; sleep .5
python3 "$(dirname "${BASH_SOURCE[0]}")/board-reach-hidden.py" "$first" "$other"
