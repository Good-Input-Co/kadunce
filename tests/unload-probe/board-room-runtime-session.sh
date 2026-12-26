#!/usr/bin/env bash
# REQUESTS.md: an application let go beside a card before it is open. The card
# keeps to its half until the window comes, and takes its whole place again
# when it is waited for no longer, when a press lands where the card seems not
# to be, and when Spread opens.
#
# Needs the tablet fixture. Every check is reported, so a failure does not
# hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: board room: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(board boardState | jq -c '[.[] | {id: .id[0:4], tier, drawn, seen, active}]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
# How much of its place the card shows, in tenths.
shows() { board boardState | jq -r --arg id "$card" 'first(.[] | select(.id == $id)) | .seen[2] / .drawn[2] * 10 | round'; }
# The least and the most of it over a second and a half.
through() { for sample in {1..12}; do shows; sleep .09; done | sort -n | sed -n '1p;$p' | tr '\n' ' '; }
let_go() {
    board carryApplication "$app" '' >/dev/null
    kad aimPlacement 1240 400 >/dev/null; sleep 1.2
    check "$1: held there, the card makes room" is "$(shows)" 5
    check "$1: let go" is "$(kad placeApplication "$app" '' 1240 400 "$1")" true
}
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
probe pointer 600 400 >/dev/null
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep 1
card=$(idOf unload-client)
app=$(kad workspaceContext | jq -r --arg id "$card" 'first(.applications[] | select(.windowId == $id)) | .appId')
check "one card in the whole view" is "$(shows)" 10

let_go dropped
check "nothing comes: it keeps to its half" is "$(through)" "5 5 "
kad cancelPlacement dropped; sleep .8
check "waited for no longer, it is whole" is "$(shows)" 10

let_go pressed
probe down 1 300 400 >/dev/null; sleep .05; probe up 1 >/dev/null; sleep .8
check "a press on the card leaves it so" is "$(shows)" 5
probe down 1 900 400 >/dev/null; sleep .05; probe up 1 >/dev/null; sleep .8
check "a press where it is not seen closes the room" is "$(shows)" 10
kad cancelPlacement pressed; sleep .3

let_go spread
kad showCardLine >/dev/null; sleep 1.2
check "Spread shows it whole" is "$(shows)" 10
probe key 1 0 >/dev/null; sleep 1
kad cancelPlacement spread; sleep .5
check "and it is whole after" is "$(shows)" 10

let_go opens
check "still in its half" is "$(through)" "5 5 "
client titledCompanion Late 240 160
wide=0
for sample in {1..14}; do
    # Its half as long as it is drawn in part, then its new place, half as wide.
    now=$(board boardState | jq -r --arg id "$card" 'first(.[] | select(.id == $id)) | .seen[2] | floor')
    ((now > wide)) && wide=$now
    sleep .06
done
check "as the window comes, the card is never wider again" test "$wide" -lt 700
sleep .6
late=$(idOf Late)
check "it stands beside the card" jq -en --argjson s "$(board boardState)" --arg a "$card" --arg b "$late" \
    '($s[] | select(.id == $a) | .drawn) as $a | ($s[] | select(.id == $b) | .drawn) as $b | $a[2] < 700 and $b[2] < 700 and $b[0] > $a[0] + $a[2] * .9'
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board room: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a card keeps its room open for an application still starting'
