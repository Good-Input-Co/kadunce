#!/usr/bin/env bash
# A card in the hand over a Board's Spread, on both displays: nothing makes
# way while it passes over, the row does once it has rested, and one let go
# before that still lands where it was let go. Let go low or high on a card
# they share a book, one above the other.
#
# Needs the tablet fixture, for its two displays. Every check is reported, so
# a failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
source "$(dirname "${BASH_SOURCE[0]}")/carry-waits.bash"
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: board share: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(board boardState | jq -c --arg on "$on" '[.[] | select(.output == $on) | {id: .id[0:4], drawn: (.drawn | map(round)), frame, behind}]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
of() { board boardState | jq -c --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
at() { of "$1" .drawn | jq -r --argjson x "$2" --argjson y "$3" '"\(.[0] + .[2] * $x | floor) \(.[1] + .[3] * $y | floor)"'; }
others() { board boardState | jq -c --arg on "$on" --arg but "$1" '[.[] | select(.output == $on and .id != $but) | .drawn | map(round)] | sort_by(.[0])'; }
# Books from the left by name, those of one from the top.
books() { board boardState | jq -r --arg on "$on" --argjson names "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" \
    '[.[] | select(.output == $on and (.behind | not)) | {name: $names[.id], x: (.drawn[0] / 8 | round), y: .drawn[1]}] | group_by(.x) | map(sort_by(.y) | map(.name) | join("/")) | join(",")'; }
press() { if [[ $on == Virtual-0 ]]; then probe down 7 "$1" "$2"; sleep .5; else probe pointer "$1" "$2"; sleep .1; probe button true; sleep .1; fi >/dev/null; }
move() { if [[ $on == Virtual-0 ]]; then probe motion 7 "$1" "$2"; else probe pointer "$1" "$2"; fi >/dev/null; }
lift() { if [[ $on == Virtual-0 ]]; then probe up 7; else probe button false; fi >/dev/null; sleep .9; }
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
client hideMain; sleep .5
for on in Virtual-0 Virtual-1; do board setBoard "$on" true >/dev/null; kad setDisplaySizing "$on" connected >/dev/null; done
for on in Virtual-1 Virtual-0; do
    read -r mx my mw mh < <(kad workspaceContext | jq -r --arg on "$on" '.displayContext.displays[] | select(.name == $on) | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
    cx=$((mx + mw / 2)) cy=$((my + mh / 2))
    probe pointer "$cx" "$cy" >/dev/null
    for name in A B C; do client titledCompanion "$on$name" 240 160; sleep 1; done
    a=$(idOf "${on}A") b=$(idOf "${on}B") c=$(idOf "${on}C") A=${on}A B=${on}B C=${on}C
    probe activateWindowId "$b" >/dev/null; sleep .8
    probe key 31 125 >/dev/null; sleep 1.2
    check "$on: three books" is "$(books)" "$A,$B,$C"

    # As a hand does, it goes for the part of a card where it sees it, and
    # rests there while the row makes way.
    go() { local tx ty; read -r tx ty < <(at "$1" "$2" "$3"); for i in 1 2 3 4; do move $((x + (tx - x) * i / 4)) $((y + (ty - y) * i / 4)); sleep .03; done; }
    # The middle one out of a book again, to where it was.
    out() { read -r x y < <(at "$b" .5 .5); press "$x" "$y"; go "$a" .9 .5; sleep .5; lift; check "$on: and beside each other again" is "$(books)" "$A,$B,$C"; }
    for part in "$c .85 $A,$C/$B" "$c .12 $A,$B/$C" "$a .85 $A/$B,$C" "$a .12 $B/$A,$C"; do
        read -r onto high want <<<"$part"
        read -r x y < <(at "$b" .5 .4); press "$x" "$y"
        full=$(of "$onto" '.drawn[3]'); go "$onto" .5 "$high"; sleep .9
        check "$on: $want: rested, the card gives half" test "$(jq -n "$(of "$onto" '.drawn[3]') < $full * .7")" = true
        lift
        check "$on: $want: they share a book" is "$(books)" "$want"
        out
    done
    # Held low over one, then over its middle as it now stands, the two
    # stay as they are under the hand till they are a Stack.
    read -r x y < <(at "$b" .5 .4); press "$x" "$y"; go "$c" .5 .85; sleep .9
    half=$(of "$c" '.drawn[3]'); read -r tx ty < <(at "$c" .5 .5); move "$tx" "$ty"; sleep .5
    check "$on: over the middle of one that gave half, it stays so" is "$(of "$c" '.drawn[3]')" "$half"
    sleep .8; lift
    check "$on: and the two are a Stack" is "$(of "$b" .stack) $(books)" "2 $A,$B"
    probe key 1 0 >/dev/null; sleep .8; probe keyHeld 22 1 125 42 >/dev/null; sleep 1; probe activateWindowId "$b" >/dev/null; sleep .6
    probe key 31 125 >/dev/null; sleep 1.2
    if [[ $(books) != "$A,$B,$C" ]]; then read -r x y < <(at "$b" .5 .5); press "$x" "$y"; go "$a" .9 .5; sleep .5; lift; fi
    check "$on: and each on its own again" is "$(books)" "$A,$B,$C"
    # Thrown at the low or the high part of a card where it stood as the hand
    # set off, it lands on that one.
    for part in "$c .85 $A,$C/$B" "$c .12 $A,$B/$C" "$a .85 $A/$B,$C" "$a .12 $B/$A,$C"; do
        read -r onto high want <<<"$part"
        read -r x y < <(at "$b" .5 .4); press "$x" "$y"; go "$onto" .5 "$high"; lift
        check "$on: thrown there, $want" is "$(books)" "$want"
        out
    done
    # Passed over, the row stands; let go before it has made way, it lands
    # there all the same.
    read -r x y < <(at "$b" .5 .4); press "$x" "$y"; move "$x" $((y - 20)); sleep .1; move "$x" $((y - 50)); sleep .5
    stood=$(of "$a" '.drawn[3]')
    read -r tx ty < <(at "$a" .5 .1); move "$tx" "$ty"; sleep .08
    read -r tx ty < <(at "$a" .5 .9); move "$tx" "$ty"; sleep .05
    check "$on: only just there, nothing makes way" is "$(of "$a" '.drawn[3]')" "$stood"
    lift
    check "$on: let go at once, it lands there too" is "$(books)" "$A/$B,$C"
    probe key 1 0 >/dev/null; sleep 1
    check "$on: and stands so on the desktop" is "$(books)" "$A/$B,$C"
    check "$on: at the sizes drawn" is "$(of "$b" '[(.frame[2] - .drawn[2] | fabs < 2), (.frame[3] - .drawn[3] | fabs < 2)] | all')" true

    # A hand hurrying over a place is not at rest on it, however long.
    hold() { set_pause "$1"; sleep .3; }
    probe activateWindowId "$c" >/dev/null; sleep .8; probe key 31 125 >/dev/null; sleep 1.2
    read -r x y < <(at "$c" .5 .4); press "$x" "$y"; move "$x" $((y - 20)); sleep .1; move "$x" $((y - 50)); sleep .7
    stood=$(others "$c")
    read -r x y < <(at "$a" .2 .85); read -r tx ty < <(at "$a" .8 .85)
    hurry() { for ((lap = 0; lap < $1; ++lap)); do for ((step = 0; step <= 3; ++step)); do move $((x + (tx - x) * step / 3)) "$y"; sleep .03; done; done; }
    hurry 6
    check "$on: under way over it, nothing makes way" is "$(others "$c")" "$stood"
    # The hold is Settings', and a new one counts at once.
    hold 1500 & setting=$!; hurry 6
    while kill -0 "$setting" 2>/dev/null; do hurry 1; done
    move $(((x + tx) / 2)) $((y - 40)); sleep .1; move $(((x + tx) / 2)) "$y"; sleep .8
    check "$on: at rest for less than a longer hold, nothing yet" is "$(others "$c")" "$stood"
    sleep 1.2
    check "$on: and for all of it, they make way" test "$(others "$c")" != "$stood"
    probe key 1 0 >/dev/null; sleep .8; lift; hold 450
    probe key 1 0 >/dev/null; sleep 1
done
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board share: $failures checks failed" >&2; exit 1; fi
echo 'PASS: cards make way once the hand rests, and two share a book from Spread'
