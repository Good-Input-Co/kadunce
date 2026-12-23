#!/usr/bin/env bash
# INPUT.md: a window carried to a display's top edge has the whole screen. On a
# Board it fills the screen over the others, which keep their places, until
# another is used or it is carried off again; an application carried there by
# another program, and one from the other display, do the same.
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
        echo "FAIL: board top: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(board boardState | jq -c '[.[] | {id: .id[0:4], tier, frame, drawn, active}]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
fact() { probe windowFacts | jq -c --arg name "$1" "first(.[] | select(.caption == \$name)) | $2"; }
whole() { fact "$1" ".width > $mw * .98 and .height > $mh * .9"; }
active() { kad workspaceContext | jq -r --arg id "$(idOf "$1")" 'first(.applications[] | select(.windowId == $id)) | .focused'; }
places() { board boardState | jq -c '[.[] | select(.output == "Virtual-1")] | map({(.id): (.drawn | map(round))}) | add'; }
own() { board boardState | jq -c --arg id "$(idOf "$1")" 'first(.[] | select(.id == $id)) | .drawn | map(round)'; }
use() { probe activateWindowId "$(idOf "$1")" >/dev/null; sleep .9; }
# Takes a window by its title bar, over the points given, and lets go.
take() {
    local x y
    read -r x y < <(probe titleBarOf "$(idOf "$1")" | jq -r '"\(.x | floor) \(.y | floor)"'); shift
    probe pointer "$x" "$y" >/dev/null; sleep .2
    probe contactButton true >/dev/null; sleep .15
    probe contactMotion $((x + 40)) $((y + 60)) >/dev/null; sleep .15
    while (($#)); do probe contactMotion "$1" "$2" >/dev/null; sleep .3; shift 2; done
}
let_go() { probe contactButton false >/dev/null; sleep 1.2; }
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
client titledCompanion 'Tab A' 240 160; sleep .5
board setBoard Virtual-1 true >/dev/null
for title in 'Mon A' 'Mon B'; do
    probe pointer "$cx" "$cy"
    client titledCompanion "$title" 240 160; sleep .8
    [[ $(fact "$title" .output) == '"Virtual-1"' ]] || probe sendCaptionToOutput "$title" Virtual-1
    sleep .7
    probe serverDecorate "$(idOf "$title")" >/dev/null; sleep .4
done
stood=$(places); echo "stood $stood"
check "two places side by side" is "$(jq length <<<"$stood")" 2

# A pointer left resting on the line between them keeps no touch from either.
rest() { probe pointer "$((cx - 300))" "$cy"; sleep .3; probe pointer "$cx" "$cy"; sleep .5; }
rest
probe down 7 "$((cx - 300))" "$cy" >/dev/null; sleep .1; probe up 7 >/dev/null; sleep .5
check "a tap in one brings it into use" is "$(active 'Mon A')" true
rest
read -r x y <<<"$(probe titleBarOf "$(idOf 'Mon B')" | jq -r '[.x, .y] | map(floor) | @tsv')"
probe down 7 "$x" 30 >/dev/null; sleep .1
for step in 1 2 3 4 5 6; do probe motion 7 "$x" $((30 + step * 60)) >/dev/null; sleep .05; done
probe motion 7 "$cx" $((my + 1)) >/dev/null; sleep .6; probe up 7 >/dev/null; sleep 1.2
check "and a finger takes the other by its title bar" is "$(whole 'Mon B')" true
use 'Mon A'
check "both stand where they stood" is "$(places)" "$stood"

# 1. To the top edge: the whole screen, over places that stay as they were.
take 'Mon B' "$cx" $((my + 1)); let_go
echo "top $(fact 'Mon B' .)"
check "let go at the top edge it has the whole screen" is "$(whole 'Mon B') $(active 'Mon B')" "true true"
use 'Mon A'
check "another used, both stand where they stood" is "$(places) $(whole 'Mon B')" "$stood false"

# 2. Carried off again, onto its own place and onto another's side.
use 'Mon B'
take 'Mon B' "$cx" $((my + 1)); let_go
check "and again" is "$(whole 'Mon B')" true
take 'Mon B' "$cx" $((my + 1)) "$cx" "$cy"
probe key 1 0 >/dev/null; sleep .1; let_go
check "Escape leaves it filling the screen" is "$(whole 'Mon B')" true
# By finger the same: Escape while it is held, and then the finger lifts.
read -r x y <<<"$(probe titleBarOf "$(idOf 'Mon B')" | jq -r '[.x, .y] | map(floor) | @tsv')"
y=30 # below the band Table is pulled down from
probe down 8 "$x" "$y" >/dev/null; sleep .4
for step in 1 2 3 4 5 6; do probe motion 8 "$x" $((y + step * (cy - y) / 6)) >/dev/null; sleep .05; done
sleep .3; probe key 1 0 >/dev/null; sleep .3
check "Escape under a finger leaves it filling the screen" is "$(whole 'Mon B')" true
probe up 8 >/dev/null; sleep 1.2
check "and so does the finger's lift" is "$(whole 'Mon B')" true
read -r x y < <(jq -r '"\(.[0] + .[2] * .5 | floor) \(.[1] + .[3] * .5 | floor)"' <<<"$(jq -c --arg id "$(idOf 'Mon B')" '.[$id]' <<<"$stood")")
take 'Mon B' "$x" "$y"; let_go
check "let go over its own place it is back in it" is "$(places) $(whole 'Mon B')" "$stood false"
take 'Mon B' "$cx" $((my + 1)); let_go
read -r x y < <(jq -r '"\(.[0] + .[2] * .5 | floor) \(.[1] + .[3] * .95 | floor)"' <<<"$(jq -c --arg id "$(idOf 'Mon A')" '.[$id]' <<<"$stood")")
take 'Mon B' "$x" "$y"; let_go
check "let go under the other, it stands there" jq -en --argjson a "$(own 'Mon A')" --argjson b "$(own 'Mon B')" \
    '($a[0] - $b[0] | fabs) < 3 and $b[1] > $a[1] + $a[3] * .9'
check "and fills the screen no more" is "$(whole 'Mon B')" false

# 3. An application of a fixed size cannot fill it, and is not offered to.
client fixedCompanion 'Fixed' 2c7a50 460 320; sleep 1.2
probe serverDecorate "$(idOf Fixed)" >/dev/null; sleep .5
size=$(fact Fixed '[.width, .height]')
take Fixed "$cx" $((my + 1)); let_go
check "one of a fixed size keeps it" is "$(fact Fixed '[.width, .height]')" "$size"

# 4. Carried there by another program, as a dock does: open on the other
# display, and not open yet.
app=$(kad workspaceContext | jq -r --arg id "$(idOf 'Mon A')" 'first(.applications[] | select(.windowId == $id)) | .appId')
board carryApplication "$app" "$(idOf 'Tab A')" >/dev/null
check "asked for, the top edge is a place" is "$(kad aimPlacement "$cx" $((my + 1)))" place
kad placeApplication "$app" "$(idOf 'Tab A')" "$cx" $((my + 1)) drop-1 >/dev/null; sleep 1.8
check "from the other display it fills this one" is "$(whole 'Tab A') $(fact 'Tab A' .output)" 'true "Virtual-1"'
use 'Mon A'
check "and has a place on the Board" is "$(places | jq --arg id "$(idOf 'Tab A')" 'has($id)') $(whole 'Tab A')" "true false"
board carryApplication "$app" '' >/dev/null
kad aimPlacement "$cx" $((my + 1)) >/dev/null
kad placeApplication "$app" '' "$cx" $((my + 1)) drop-2 >/dev/null
client titledCompanion 'New' 240 160; sleep 1.8
check "one just started opens filling the screen" is "$(whole New) $(active New)" "true true"
# One slow to answer the move between displays is not asked for its place
# again meanwhile, which would take the whole screen from it.
use 'Mon A'
probe pointer $((mx - 400)) 400
client titledCompanion 'Slow' 240 160; sleep 1
[[ $(fact Slow .output) == '"Virtual-0"' ]] || probe sendCaptionToOutput Slow Virtual-0; sleep .8
board carryApplication "$app" "$(idOf Slow)" >/dev/null
kad aimPlacement "$cx" $((my + 1)) >/dev/null
kill -STOP "$client_pid"
kad placeApplication "$app" "$(idOf Slow)" "$cx" $((my + 1)) drop-3 >/dev/null; sleep 2
kill -CONT "$client_pid"; sleep 1.5
echo "slow $(fact Slow .)"
check "one slow to answer fills it too, and stays" is "$(whole Slow) $(fact Slow .output)" 'true "Virtual-1"'
check "none has two owners" test -z "$(kad ownershipViolations)"

if ((failures)); then echo "FAIL: board top edge: $failures checks" >&2; exit 1; fi
echo 'PASS: the top edge gives a window on a Board the whole screen'
