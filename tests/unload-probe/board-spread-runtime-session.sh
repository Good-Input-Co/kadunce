#!/usr/bin/env bash
# Spread on a Board display (BOARD.md): the Board pulled back, every window at
# its place and none laid out again. A click opens the card under it, Escape
# goes back, the wheel slides, the keys walk and zoom, a drag sets a card at
# another's side, and an app that opens leaves Spread for its window. No
# window's frame changes while it is open.
#
# Needs the tablet fixture, whose second display can hold a Board. Every
# check is reported, so a failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
here=$(dirname "$0")
photo() { [[ -z ${KADUNCE_BOARD_PHOTOS:-} ]] || "${KADUNCE_PHOTO_PYTHON:-python3}" "$here/capture-png.py" "$mx" "$my" "$mw" "$mh" "$KADUNCE_BOARD_PHOTOS/$1.png"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else echo "FAIL: board spread: $name" >&2; failures=$((failures + 1)); fi
}
is() { test "$1" = "$2"; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
read -r mx my mw mh < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-1") | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
echo "monitor $mx $my ${mw}x$mh"
echo "board: $(board setBoard Virtual-1 true)"
cx=$((mx + mw / 2)) cy=$((my + mh / 2))
probe pointer "$cx" "$cy"
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
for colour in 3b6ea5 a5523b 2c7a50 8a5ba5; do
    client colouredCompanion "Board $colour" "$colour" 560 420
    sleep .5
done
sleep 1
state() { board boardState | jq -c '[.[] | select(.output == "Virtual-1")]'; }
frames() { state | jq -c 'map({window, frame}) | sort_by(.window)'; }
spread() { state | jq 'length > 0 and all(.[]; .spread)'; }
onDisplay() { state | jq -c --argjson x "$mx" --argjson w "$mw" 'map(select(.drawn[0] >= $x and .drawn[0] + .drawn[2] <= $x + $w)) | sort_by(.drawn[0])'; }
shown() { kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-1") | .presentation'; }
active() { state | jq -r '.[] | select(.active) | .window'; }
centre() { state | jq -r --arg w "$1" '.[] | select(.window == $w) | .drawn | "\(.[0] + .[2] / 2 | floor) \(.[1] + .[3] / 2 | floor)"'; }
key() { probe key "$1" "${2:-0}" >/dev/null; sleep .5; }
click() { probe pointer "$1" "$2"; sleep .1; probe button true; sleep .06; probe button false; sleep .7; }
S=31 META=125 ESC=1 ENTER=28 RIGHT=106 LEFT=105 MINUS=12

photo 1-board
before=$(frames)
held=$(active)
key $S $META
photo 2-spread
check "Meta+S pulls the Board back" is "$(spread)" true
check "the panels are told it is Spread" is "$(shown)" cardLine
check "the window in use is wholly on the display" is "$(onDisplay | jq --arg w "$held" 'any(.[]; .window == $w)')" true
check "with more than its screenful" test "$(onDisplay | jq length)" -gt 2
check "no window's frame changed" is "$(frames)" "$before"
check "cards keep their windows' shape" is "$(state | jq '[.[] | (.drawn[2] / .drawn[3])] | max / min < 1.02')" true
key $ESC
check "Escape goes back" is "$(spread)" false
check "to the same screenful" is "$(frames)" "$before"
check "and the same window in use" is "$(active)" "$held"

key $S $META
far=$(onDisplay | jq -r 'if .[0].active then .[-1] else .[0] end | .window')
click $(centre "$far")
check "a click opens the card under it" is "$(spread)" false
check "which is the window in use" is "$(active)" "$far"
check "wholly on screen" is "$(state | jq -r --arg w "$far" '.[] | select(.window == $w) | .tier')" live
key $S $META
click "$cx" $((my + mh - 12))
check "a click beside the cards goes back" is "$(spread)" false
check "with the same window in use" is "$(active)" "$far"

key $S $META
key $LEFT; key $LEFT; key $LEFT; key $LEFT
photo 3-keys
first=$(state | jq -r 'sort_by(.drawn[0]) | .[0].window')
key $ENTER
check "Enter opens the card the keys walked to" is "$(active)" "$first"
check "and leaves Spread" is "$(spread)" false

key $S $META
whole=$(state | jq '[.[].drawn[2]] | max')
key $MINUS; key $MINUS; key $MINUS; key $MINUS; key $MINUS; key $MINUS
photo 4-out
check "zoomed out, a Board shown whole stays whole" is "$(state | jq --argjson w "$whole" '[.[].drawn[2]] | max | . <= $w + 1 and . > 100')" true
for i in 1 2 3 4; do key 13; done
near=$(state | jq '[.[].drawn[2]] | max')
photo 5-in
check "= zooms in" test "$(jq -n "$near > $whole * 1.2")" = true
probe pointer "$cx" "$cy"
at=$(state | jq 'map(.drawn[0]) | min')
probe wheel 1; sleep .3
down=$(state | jq 'map(.drawn[0]) | min')
probe wheel -1; sleep .3
up=$(state | jq 'map(.drawn[0]) | min')
echo "wheel: $at, $down, $up"
check "the wheel slides the Board" test "$(jq -n "($at != $down) or ($down != $up)")" = true
check "and still changes no frame" is "$(state | jq 'all(.[]; .spread)')" true
key $ESC

# A drag by any part of a card sets it at another's side.
key $S $META
moved=$(onDisplay | jq -r '.[0].window')
onto=$(onDisplay | jq -r '.[-1].window')
read -r x y < <(centre "$moved")
read -r tx ty < <(state | jq -r --arg w "$onto" '.[] | select(.window == $w) | .drawn | "\(.[0] + .[2] - 14 | floor) \(.[1] + .[3] / 2 | floor)"')
probe pointer "$x" "$y"; probe button true; sleep .1
probe pointer $((x + 30)) "$y"; sleep .1
probe pointer $(((x + tx) / 2)) "$y"; sleep .1
probe pointer "$tx" "$ty"; sleep .4
photo 6-carry
seen() { state | jq --arg w "$1" '.[] | select(.window == $w) | [.seen[0] - .drawn[0], .seen[2] / .drawn[2]] | map(. * 100 | round)' -c; }
echo "room: $(seen "$onto") $(state | jq -c --arg w "$onto" '.[] | select(.window == $w)')"
check "the card under it makes room at that side: the left half is left" test "$(seen "$onto" | jq '.[0] == 0 and .[1] > 45 and .[1] < 51')" = true
probe button false; sleep .7
photo 7-dropped
check "a card dropped at another's right goes there" is "$(state | jq --arg a "$moved" --arg b "$onto" 'map({key: .window, value: .drawn[0]}) | from_entries | .[$a] > .[$b]')" true
check "and Spread stays open" is "$(spread)" true

# A panel's popup takes the keys and gives them back. That is the popup
# closing, not a window called, whether it opened over Spread or before it.
used=$(active)
client keyedPopup Virtual-1; sleep .8
echo "popup: active $(active), spread $(spread)"
check "a panel's popup opens over Spread" is "$(spread) $(active)" "true "
key $ESC; sleep .3
echo "popup: active $(active), spread $(spread)"
check "Escape closes the popup first, back to the window in use" is "$(active)" "$used"
check "and Spread stays open" is "$(spread)" true
key $ESC
check "the next Escape closes Spread" is "$(spread)" false
client keyedPopup Virtual-1; sleep .8
kad showCardLine >/dev/null; sleep .8
check "Spread opens beside a popup" is "$(spread)" true
client closePopup; sleep .8
check "and stays as the popup closes" is "$(spread)" true
# The window in use may have changed as Spread closed and opened again.
used=$(active)
client keyedPopup Virtual-1; sleep .8
other=$(state | jq -r --arg w "$used" '[.[] | select(.window != $w)] | last | .id')
client closePopup; sleep .15; probe activateWindowId "$other" >/dev/null; sleep .8
echo "called: used $used, other $other, active $(active), spread $(spread)"
check "a window called just after a popup closes is the one in use" is "$(state | jq -r '.[] | select(.active) | .id') $(spread)" "$other false"
key $S $META
probe activateWindowId "$(state | jq -r '[.[] | select(.active | not)] | first | .id')" >/dev/null; sleep .8
check "a window called still closes it" is "$(spread)" false
key $S $META
kad activateApplicationWindow "$(state | jq -r '.[] | select(.active) | .id')" >/dev/null; sleep .8
check "as does the window in use, asked for by name" is "$(spread)" false
key $S $META

# An app that opens is what the person asked to see.
client colouredCompanion "Board opened" "d0a040" 560 420
sleep 1
photo 8-arrival
check "an app opened from Spread leaves it" is "$(spread)" false
check "with its window live" is "$(state | jq -r '.[] | select(.active) | .tier')" live

rest=$(frames)
key $S $META; key $ESC
check "no Spread opened or closed moved a frame for good" is "$(frames)" "$rest"
if ((failures)); then echo "FAIL: board spread: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a Board display'"'"'s Spread is its Board pulled back, opened, walked, zoomed, slid and rearranged with no frame changed'
