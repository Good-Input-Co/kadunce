#!/usr/bin/env bash
# Two Boards on three workspaces, gone between faster than anything settles:
# each is found as it was left (board-workspaces.py).
#
# Needs the tablet fixture, for its two displays.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
kwriteconfig6 --file kaduncerc --group Board --key Always true
effects() { qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects."$@"; }
for attempt in {1..40}; do
    if effects loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
effects loadEffect kwin4_effect_kadunce; sleep .5
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
qdbus6 co.goodinput.UnloadClient /Client hideMain; sleep .5
python3 "$(dirname "${BASH_SOURCE[0]}")/board-workspaces.py"
