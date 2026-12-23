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

    # As a hand does, it goes for the low or the high part of the card where it
    # sees it, and follows as the row makes way.
    chase() { local to; for i in 1 2 3 4 5 6; do read -r tx ty < <(at "$1" .5 "$2"); to=${to:-$ty}; move "$tx" "$to"; sleep .07; done; }
    for part in "$c .9 $A,$C/$B" "$c .1 $A,$B/$C" "$a .9 $A/$B,$C" "$a .1 $B/$A,$C"; do
        read -r onto high want <<<"$part"
        read -r x y < <(at "$b" .5 .4); press "$x" "$y"
        move "$x" $((y - 20)); sleep .1; move "$x" $((y - 50)); sleep .3
        full=$(of "$onto" '.drawn[3]'); chase "$onto" "$high"
        sleep .5
        check "$on: $want: rested, the card gives half" test "$(jq -n "$(of "$onto" '.drawn[3]') < $full * .7")" = true
        lift
        check "$on: $want: they share a book" is "$(books)" "$want"
        # And out of it again, to where it was.
        read -r x y < <(at "$b" .5 .5); press "$x" "$y"; move "$x" $((y - 20)); sleep .1; move "$x" $((y - 40)); sleep .2
        for i in 1 2 3 4 5; do read -r tx ty < <(at "$a" 1.02 .5); move "$tx" "$ty"; sleep .07; done; sleep .5; lift
        check "$on: and beside each other again" is "$(books)" "$A,$B,$C"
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
done
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board share: $failures checks failed" >&2; exit 1; fi
echo 'PASS: cards make way once the hand rests, and two share a book from Spread'
