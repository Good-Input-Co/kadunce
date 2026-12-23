#!/usr/bin/env bash
# A day's ordinary use of two Boards (board-day.py): KADUNCE_DAY_SEED and
# KADUNCE_DAY_STEPS choose the day, so one that went wrong can be had again;
# KADUNCE_DAY_SHAPE is the size of its displays.
#
# Needs the tablet fixture, for its two displays.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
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
for on in Virtual-0 Virtual-1; do qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board.setBoard "$on" true >/dev/null; done; sleep .4
# Where the pointer rests, so a finger is told from it.
qdbus6 org.kde.KWin /UnloadProbe pointer $((${KADUNCE_DAY_SHAPE%x*} * 3 / 2)) 400 >/dev/null
python3 "$(dirname "${BASH_SOURCE[0]}")/board-day.py" "${KADUNCE_DAY_SEED:-1}" "${KADUNCE_DAY_STEPS:-60}"
