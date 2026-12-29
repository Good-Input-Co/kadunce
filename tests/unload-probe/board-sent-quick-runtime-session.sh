#!/usr/bin/env bash
# A window sent to another display, by KWin's own key or menu, by an
# application that answers at once: it stands there before the display it left
# has let go of it. Its Board looks again at sizes it asked for just before,
# and must not ask that one back. When the look falls is a matter of
# milliseconds, so the window is sent at many moments after the asking.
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
        echo "FAIL: board sent quick: $name: $*" >&2; failures=$((failures + 1))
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
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client hideMain; sleep .5
on() { probe windowFacts | jq -e --arg title "$1" --arg on "$2" 'first(.[] | select(.caption == $title)) | .output == $on' >/dev/null; }
probe pointer $(($(probe displays | jq '."Virtual-1"[0]') + 600)) 400 >/dev/null
client titledCompanion Quick 240 160; sleep 1.5
check "it opens on the larger display" on Quick Virtual-1
gutter=10
for wait in 0 .03 .06 .09 .12 .15 .18 .21 .24 .27 .30 .33 .36; do
    gutter=$((gutter == 14 ? 18 : 14)); set_gutter "$gutter"; sleep "$wait"
    probe sendCaptionToOutput Quick Virtual-0 >/dev/null; sleep 1
    check "sent $wait s after it was asked, it stays there" on Quick Virtual-0
    probe sendCaptionToOutput Quick Virtual-1 >/dev/null; sleep 1
    check "and comes back when sent back" on Quick Virtual-1
done
check "no window has two owners" test -z "$(kad ownershipViolations)"
((failures == 0)) || exit 1
echo 'PASS: a window sent is not asked back as it lands'
