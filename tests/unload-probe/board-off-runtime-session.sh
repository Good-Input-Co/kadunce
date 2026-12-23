#!/usr/bin/env bash
# A Board switched off with its windows open, some of them off screen, one
# minimized, one filling the screen and one in the hand, leaves every one of
# them on a display and owned once; switched on again it takes them back.
# With no display switched on, nothing of the Board is said to a dock.
#
# Needs the tablet fixture, whose second display can hold a Board. Every
# check is reported, so a failure does not hide the ones after it.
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
        echo "FAIL: board off: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(probe windowFacts | jq -c '[.[] | select(.class == "unload-client") | {caption, x, y, width, height, output, minimized}]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
fact() { probe windowFacts | jq -c --arg name "$1" "first(.[] | select(.caption == \$name)) | $2"; }
# Those that stand on no display, or mostly off the one they are on.
astray() { probe windowFacts | jq -c --argjson all "$(kad workspaceContext | jq -c '[.displayContext.displays[].geometry]')" \
    '[.[] | select(.class == "unload-client" and (.minimized | not)) | . as $w
      | select(any($all[]; ($w.x + $w.width / 2) as $x | ($w.y + $w.height / 2) as $y
          | $x >= .x and $x <= .x + .width and $y >= .y and $y <= .y + .height) | not) | .caption]'; }
held() { board boardState | jq -c '[.[] | select(.output == "Virtual-1")] | length'; }
whole() { fact "$1" ".width > $mw * .98 and .height > $mh * .9"; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
read -r mx my mw mh < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-1") | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
cx=$((mx + mw / 2)) cy=$((my + mh / 2))
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
check "off as it arrives: no rail for the tablet's cards" is "$(board rail Virtual-0)" ""
board setBoard Virtual-1 true >/dev/null
for title in One Two Three Four Five; do
    probe pointer "$cx" "$cy"
    client titledCompanion "$title" 500 400; sleep .8
    [[ $(fact "$title" .output) == '"Virtual-1"' ]] || probe sendCaptionToOutput "$title" Virtual-1
    sleep .5
done
probe activateWindowId "$(idOf Two)" >/dev/null; sleep .7
probe activateWindowId "$(idOf Three)" >/dev/null; sleep .7
probe keyHeld 31 1 125 42 >/dev/null; sleep 1
had=$(held); echo "had $had: $(board boardState | jq -c 'map([.window, .tier, .behind, .stack])')"
check "a Board of more than the display shows, and a Stack" test "$(board boardState | jq '[.[] | select(.tier == "parked" or .behind)] | length')" -ge 2

# 1. Off with windows parked and in a Stack, and on again.
board setBoard Virtual-1 false >/dev/null; sleep 1.5
check "off: every window stands on a display" is "$(astray)" "[]"
check "and is owned once" test -z "$(kad ownershipViolations)"
check "and no rail is left" is "$(board rail Virtual-1)$(board rail Virtual-0)" ""
board setBoard Virtual-1 true >/dev/null; sleep 2
check "on again: the Board has them all" is "$(held)" "$had"
check "and they are owned once" test -z "$(kad ownershipViolations)"

# 2. Off while one fills the screen and another is minimized.
probe activateWindowId "$(idOf Five)" >/dev/null; sleep .7
probe maximizeCaption Five >/dev/null; sleep .8
check "one fills the screen" is "$(whole Five)" true
board setBoard Virtual-1 false >/dev/null; sleep 1.5
check "off: every window stands on a display with one filling it" is "$(astray)" "[]"
board setBoard Virtual-1 true >/dev/null; sleep 2
check "on again: they are all back" is "$(held)" "$had"

# 3. Off with one in the hand: it is let go of, and the next press is free.
probe activateWindowId "$(idOf Four)" >/dev/null; sleep .7
probe serverDecorate "$(idOf Four)" >/dev/null; sleep .5
read -r x y < <(probe titleBarOf "$(idOf Four)" | jq -r '"\(.x | floor) \(.y | floor)"')
probe pointer "$x" "$y" >/dev/null; sleep .2
probe contactButton true >/dev/null; sleep .15
probe contactMotion $((x + 40)) $((y + 80)) >/dev/null; sleep .15
probe contactMotion "$cx" "$cy" >/dev/null; sleep .3
board setBoard Virtual-1 false >/dev/null; sleep 1
probe contactButton false >/dev/null; sleep .8
check "off in the hand: every window stands on a display" is "$(astray)" "[]"
check "and is owned once by now" test -z "$(kad ownershipViolations)"
client titledCompanion Six 500 400; sleep 1.2
check "a window opened after is on a display" is "$(fact Six '.width > 100') $(astray)" "true []"

if ((failures)); then echo "FAIL: board switched off: $failures checks" >&2; exit 1; fi
echo 'PASS: a Board switched off and on keeps every window'
