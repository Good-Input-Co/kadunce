#!/usr/bin/env bash
# Every window can be reached whatever is plugged in, with Kadunce loaded and
# without it (board-reach.py): KADUNCE_DAY_SEED and KADUNCE_DAY_STEPS choose
# the order it is loaded, unloaded, unplugged and plugged in.
#
# Needs the tablet fixture, for its two displays: the first is made a tablet
# half as large as the monitor beside it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
effects() { qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects."$@"; }
for attempt in {1..40}; do
    if effects loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
kscreen-doctor output.Virtual-0.scale.1.75 "output.Virtual-1.position.$((${KADUNCE_DAY_SHAPE%x*} * 4 / 7)),0" >/dev/null 2>&1; sleep 1
qdbus6 org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager.createDesktop 1 Other
first=$(qdbus6 org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager.current)
other=$(qdbus6 --literal org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager.desktops | grep -o '[0-9a-f-]\{36\}' | grep -v "$first" | head -1)
effects loadEffect kwin4_effect_kadunce; sleep .5
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
qdbus6 co.goodinput.UnloadClient /Client hideMain; sleep .5
python3 "$(dirname "${BASH_SOURCE[0]}")/board-reach.py" "${KADUNCE_DAY_SEED:-1}" "${KADUNCE_DAY_STEPS:-30}" "$other"
