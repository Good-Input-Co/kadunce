#!/usr/bin/env bash
# A card carried to a side in a Board's Spread and let go while the row still
# turns, on both displays, by finger and by pointer: whichever part of a card
# is there, it is set down beside that one, and no other changes its place.
#
# Needs the tablet fixture, whose second display can hold a Board. Every
# check is reported, so a failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
failures=0 on=Virtual-0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $on: $name"; else
        echo "FAIL: board turn: $on: $name: $*" >&2; failures=$((failures + 1))
        echo "row $(row) drawn $(others '') rail $(board rail "$on" | jq -c '{offset, view, columns, runs}')"
    fi
}
test_() { jq -en "$1"; }
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
use() { probe activateWindowId "$1" >/dev/null; sleep .8; }
open() { client titledCompanion "$1" 240 160; sleep 1.2; }
# The cards from the left, by name.
row() { board boardState | jq -r --arg on "$on" --argjson names "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" \
    '[.[] | select(.output == $on and (.behind | not) and $names[.id]) | {name: $names[.id], x: .drawn[0]}] | sort_by(.x) | map(.name) | join("")'; }
# Left and right of every card but one, from the left.
others() { board boardState | jq -c --arg on "$on" --arg but "$1" '[.[] | select(.output == $on and (.behind | not) and .id != $but) | [.drawn[0], .drawn[0] + .drawn[2]]] | sort_by(.[0])'; }
at() { board boardState | jq -r --arg id "$1" 'first(.[] | select(.id == $id)) | .drawn | "\(.[0] + .[2] / 2 | floor) \(.[1] + .[3] / 2 | floor)"'; }
# The hand: a finger on the first display, the pointer on the second.
press() { if [[ $on == Virtual-0 ]]; then probe down 7 "$1" "$2"; sleep .5; else probe pointer "$1" "$2"; sleep .1; probe button true; sleep .1; fi >/dev/null; }
move() { if [[ $on == Virtual-0 ]]; then probe motion 7 "$1" "$2"; else probe pointer "$1" "$2"; fi >/dev/null; }
lift() { if [[ $on == Virtual-0 ]]; then probe up 7; else probe button false; fi >/dev/null; sleep .8; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client hideMain; sleep .6

for on in Virtual-0 Virtual-1; do
    read -r mx my mw mh < <(kad workspaceContext | jq -r --arg on "$on" '.displayContext.displays[] | select(.name == $on) | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
    cx=$((mx + mw / 2)) cy=$((my + mh / 2))
    probe pointer "$cx" "$cy" >/dev/null
    check "it takes a Board" is "$(board setBoard "$on" true)" on; sleep .4
    names=(A B C D); [[ $on == Virtual-1 ]] && names=(E F G H)
    for name in "${names[@]}"; do open "$name"; done
    # The second let go past the last has a view of its own there, so the row
    # rests with the middle of a card at the side.
    two=$(idOf "${names[1]}"); use "$two"; probe key 31 125 >/dev/null; sleep 1
    read -r x y < <(at "$two"); press "$x" "$y"; move "$x" $((y - 30)); sleep .1; move $((mx + mw - 6)) "$cy"; sleep 4
    lift; probe key 1 0 >/dev/null; sleep .8
    middles=0
    for lets in 0 middle; do
        order=$(row) first=${order:0:1} gone=$(idOf "${order:0:1}")
        use "$gone"; probe key 31 125 >/dev/null; sleep 1
        read -r x y < <(at "$gone"); stood=$(others "$gone" | jq '.[0][0]')
        press "$x" "$y"; move "$x" $((y - 30)); sleep .1; move $((mx + mw - 6)) "$cy"
        for _ in {1..60}; do [[ $(others "$gone" | jq ".[0][0] < $stood - 60") == true ]] && break; sleep .02; done
        for _ in {1..80}; do
            under=$(others "$gone" | jq -c --argjson x $((mx + mw - 6)) 'map(($x - .[0]) / (.[1] - .[0]) | . * 100 | round / 100) | map(select(. > 0 and . < 1))')
            [[ $lets == 0 ]] || jq -e 'any(. > .35 and . < .6)' <<<"$under" >/dev/null && break
        done
        lift; jq -e 'any(. > .3 and . < .7)' <<<"$under" >/dev/null && middles=$((middles + 1))
        echo "$on: let go ($lets) as it slides at $under of a card: $order to $(row)"
        check "let go as the row slides, the others stay in their order" is "$(row | tr -d "$first")" "${order:1}"
        [[ $on == Virtual-1 ]] || check "and it has a view of its own" test_ "($(board boardState | jq --arg id "$gone" 'first(.[] | select(.id == $id)) | .drawn[2]') - $(board boardState | jq --arg on "$on" '[.[] | select(.output == $on) | .drawn[2]] | max')) | fabs < 2"
        probe key 1 0 >/dev/null; sleep .8
    done
    check "let go over the middle of one, too" test "$middles" -gt 0
done
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board turn: $failures checks failed" >&2; exit 1; fi
echo "PASS: a card let go while a Board's Spread turns is set down beside the one there, and no other moves out"
