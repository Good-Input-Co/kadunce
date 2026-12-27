#!/usr/bin/env bash
# A window sent to another display, by KWin's own key or menu, while its
# application is slow to answer the size its Board just asked for: the Board
# asks for that again meanwhile, but not of one on its way, which arrives.
#
# Needs the tablet fixture, for its two displays, the first made smaller.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
source "$(dirname "$0")/carry-waits.bash"
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: board sent slow: $name: $*" >&2; failures=$((failures + 1))
        echo "stand $(probe windowFacts | jq -c '[.[] | select(.normal) | [.caption, .output, .x, .y, .width, .height, .asked]]')"
    fi
}
kwriteconfig6 --file kaduncerc --group Board --key Always true
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
kscreen-doctor output.Virtual-0.scale.2 >/dev/null 2>&1; sleep 1.5
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce; sleep .5
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill -CONT ${slow_pid:-} 2>/dev/null; kill "$client_pid" ${slow_pid:-} 2>/dev/null || true' EXIT
sleep 1
client hideMain; sleep .5
on() { probe windowFacts | jq -e --arg title "$1" --arg on "$2" 'first(.[] | select(.caption == $title)) | .output == $on' >/dev/null; }
large=$(($(probe displays | jq '."Virtual-1"[0]') + 600))
for turn in 1 2 3; do
    probe pointer "$large" 400 >/dev/null
    "${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" --opened slow.app Slow &
    slow_pid=$!; sleep 1.8
    check "$turn: it opens on the larger display" on Slow Virtual-1
    # Asked for a new size by a wider gap, with its application stopped.
    kill -STOP "$slow_pid"; set_gutter $((10 + turn * 4))
    probe sendCaptionToOutput Slow Virtual-0 >/dev/null
    # Its Board is laid out again meanwhile, for one more window.
    client titledCompanion Near 240 160; sleep 1.2; kill -CONT "$slow_pid"; sleep 1.6
    check "$turn: sent meanwhile, it arrives" on Slow Virtual-0
    check "$turn: and is held there alone" test -z "$(kad ownershipViolations)"
    check "$turn: whole on that display" jq -e --argjson d "$(probe displays)" \
        'first(.[] | select(.caption == "Slow")) | .width <= $d."Virtual-0"[2] + 1 and .height <= $d."Virtual-0"[3] + 1' <<<"$(probe windowFacts)"
    client closeCompanion Near >/dev/null
    kill "$slow_pid"; wait "$slow_pid" 2>/dev/null; slow_pid=; sleep .8
done
((failures == 0)) || exit 1
echo 'PASS: a window sent while its application is slow arrives'
