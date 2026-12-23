#!/usr/bin/env bash
# A window minimized off a Board stands in its Spread, on both displays, where
# it would come back, and takes no room on the Board. A tap or Enter wakes it
# there, Delete closes it, a card can be carried past it, and with every window
# minimized Spread shows them all.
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
        echo "FAIL: board asleep: $on: $name: $*" >&2; failures=$((failures + 1))
        echo "row $(row) drawn $(others '') rail $(board rail "$on" | jq -c '{offset, view, columns, runs}')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
use() { probe activateWindowId "$1" >/dev/null; sleep .8; }
open() { client titledCompanion "$1" 240 160; sleep 1.2; }
# The cards from the left, by name.
row() { board boardState | jq -r --arg on "$on" --argjson names "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" \
    '[.[] | select(.output == $on and (.behind | not) and $names[.id]) | {name: $names[.id], x: .drawn[0]}] | sort_by(.x) | map(.name) | join("")'; }
# Left and right of every card but one, from the left.
others() { board boardState | jq -c --arg on "$on" --arg but "$1" '[.[] | select(.output == $on and (.behind | not) and .id != $but) | [.drawn[0], .drawn[0] + .drawn[2]]] | sort_by(.[0])'; }
# The widest space between two of them, and whether `x` is in it.
widest() { others "$1" | jq '[.[1:], .[:-1]] | transpose | map(.[0][0] - .[1][1]) | max'; }
holds() { others "$1" | jq -e --argjson x "$2" '[.[1:], .[:-1]] | transpose | any((.[0][0] - .[1][1]) > 100 and .[1][1] < $x and .[0][0] > $x)'; }
runs() { board rail "$on" | jq -c .runs; }
at() { board boardState | jq -r --arg id "$1" 'first(.[] | select(.id == $id)) | .drawn | "\(.[0] + .[2] / 2 | floor) \(.[1] + .[3] / 2 | floor)"'; }
middle() { board boardState | jq --arg id "$1" 'first(.[] | select(.id == $id)) | .drawn | .[0] + .[2] / 2'; }
widthOf() { board boardState | jq --arg id "$1" 'first(.[] | select(.id == $id)) | .drawn[2]'; }
spread() { board boardState | jq --arg on "$on" '[.[] | select(.output == $on)] | length > 0 and all(.spread)'; }
test_() { jq -en "$1"; }
asleep() { board boardState | jq -r --arg id "$1" 'first(.[] | select(.id == $id)) | "\(.asleep) \(.spread)"'; }
drawn() { board boardState | jq -r --arg id "$1" 'any(.[]; .id == $id)'; }
sleeps() { probe minimizeWindow "$1" true >/dev/null; sleep 1; }
key() { probe key "$1" "${2:-0}" >/dev/null; sleep 1; }
columns() { board rail "$on" | jq '.columns | length'; }
# On the part of it this display shows.
tap() { read -r x y < <(at "$1"); x=$((x < mx + 12 ? mx + 12 : x > mx + mw - 12 ? mx + mw - 12 : x)); probe pointer "$x" "$y" >/dev/null; sleep .1; probe button true >/dev/null; sleep .1; probe button false >/dev/null; sleep 1.2; }
minimized() { probe windowFacts | jq -r --arg id "$1" 'first(.[] | select(.id == $id)) | .minimized'; }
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
    check "it takes a Board" is "$(board setBoard "$on" true)" on; sleep .4
    probe pointer "$cx" "$cy" >/dev/null
    names=(A B C D); [[ $on == Virtual-1 ]] && names=(E F G H)
    for name in "${names[@]}"; do open "$name"; done
    one=$(idOf "${names[0]}") two=$(idOf "${names[1]}") three=$(idOf "${names[2]}") four=$(idOf "${names[3]}")
    all=$(IFS=; echo "${names[*]}")

    # Minimized, it has no place on the Board, and one in Spread.
    use "$three"; key 31 125; wide=$(widthOf "$three") own=$(widthOf "$two"); key 1
    use "$three"; sleeps "$two"
    check "the Board closes up over it" is "$(columns) $(drawn "$two")" "3 false"
    use "$three"; key 31 125
    check "Spread shows it where it was" is "$(spread) $(row) $(asleep "$two")" "true $all true true"
    check "as wide as it was, and so are the rest" test_ "($(widthOf "$two") - $own | fabs < 2) and ($(widthOf "$three") - $wide | fabs < 2)"
    check "and no two cards lie over each other" test_ "$(others '' | jq '[.[1:], .[:-1]] | transpose | all(.[0][0] >= .[1][1] - 1)')"
    check "with the one in use in the middle" test_ "($(middle "$three") - $cx) | fabs < 60"
    key 1
    check "Escape leaves it minimized" is "$(spread) $(drawn "$two") $(minimized "$two")" "false false true"

    # Tapped, it wakes in its place.
    key 31 125; tap "$two"
    check "a tap wakes it" is "$(spread) $(minimized "$two") $(columns)" "false false 4"
    key 31 125
    check "in its own place" is "$(row) $(asleep "$two")" "$all false true"
    key 1

    # The keys walk onto it, and Enter wakes it.
    sleeps "$two"; use "$one"; key 31 125; key 106
    key 28
    check "Right and Enter wake it" is "$(spread) $(minimized "$two") $(probe windowFacts | jq -r 'first(.[] | select(.active)) | .id')" "false false $two"

    # A card carried past it goes to its far side.
    sleeps "$two"; use "$three"; key 31 125
    read -r x y < <(at "$three"); read -r tx ty < <(at "$two")
    probe pointer "$x" "$y" >/dev/null; sleep .1; probe button true >/dev/null; sleep .1
    probe pointer "$x" $((y - 24)) >/dev/null; sleep .4
    read -r tx ty < <(at "$one")
    tx=$((tx + $(widthOf "$one" | cut -d. -f1) * 46 / 100)); tx=$((tx < mx + 80 ? mx + 80 : tx))
    probe pointer "$tx" "$ty" >/dev/null; sleep 1.2
    echo "$on: over its end: $(row) $(others "$three")"
    probe button false >/dev/null; sleep 1
    check "carried, nothing is lost" is "$(spread) $(row | grep -o . | sort | tr -d '\n')" "true $all"
    check "and it still sleeps" is "$(asleep "$two") $(minimized "$two")" "true true true"
    echo "$on: carried: $(row)"
    key 1

    # Closed in its sleep, its card goes.
    sleeps "$four"; use "$one"; key 31 125
    check "two asleep" is "$(board boardState | jq --arg on "$on" '[.[] | select(.output == $on and .asleep)] | length')" 2
    client closeCompanion "${names[3]}"; sleep 1
    check "one closed is gone from the row" is "$(row | grep -o . | sort | tr -d '\n')" "${names[0]}${names[1]}${names[2]}"
    key 1

    # With every window minimized Spread shows them all.
    for id in "$one" "$two" "$three" "$four"; do sleeps "$id"; done
    probe pointer "$cx" "$cy" >/dev/null; key 31 125
    check "every window minimized, Spread shows them all" is "$(spread) $(board boardState | jq --arg on "$on" '[.[] | select(.output == $on and .asleep)] | length')" "true $(probe windowFacts | jq --arg a "$one" --arg b "$two" --arg c "$three" --arg d "$four" '[.[] | select(.id == $a or .id == $b or .id == $c or .id == $d)] | length')"
    # The one at the display's middle: the others may stand past its sides.
    near=$(board boardState | jq -r --arg on "$on" --argjson c "$cx" '[.[] | select(.output == $on)] | min_by(.drawn[0] + .drawn[2] / 2 - $c | fabs) | .id')
    tap "$near"
    check "and one wakes" is "$(spread) $(minimized "$near") $(columns)" "false false 1"
done
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board asleep: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a window minimized off a Board stands in its Spread, and wakes in its place'
