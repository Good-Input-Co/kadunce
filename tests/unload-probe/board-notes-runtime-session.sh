#!/usr/bin/env bash
# A note stuck to a card of a Board, in its Spread, on both displays, by
# finger and by pointer: a tap opens the card with its notes up, and
# a note held is carried to another card. The card itself still answers beside
# it.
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
        echo "FAIL: board notes: $on: $name: $*" >&2; failures=$((failures + 1))
        echo "asked: $(client notesAsked)"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
use() { probe activateWindowId "$1" >/dev/null; sleep .8; }
open() { client titledCompanion "$1" 240 160; sleep 1.2; }
spread() { board boardState | jq --arg on "$on" '[.[] | select(.output == $on)] | length > 0 and all(.spread)'; }
using() { board boardState | jq -r --arg on "$on" '.[] | select(.output == $on and .active) | .id'; }
# The middle of the mini note in a card's bottom right corner.
noteOn() { board boardState | jq -r --arg id "$1" 'first(.[] | select(.id == $id)) | .drawn | "\(.[0] + .[2] - 44 | floor) \(.[1] + .[3] - 34 | floor)"'; }
at() { board boardState | jq -r --arg id "$1" 'first(.[] | select(.id == $id)) | .drawn | "\(.[0] + .[2] / 2 | floor) \(.[1] + .[3] / 2 | floor)"'; }
# The hand: a finger on the first display, the pointer on the second.
press() { if [[ $on == Virtual-0 ]]; then probe down 7 "$1" "$2"; else probe pointer "$1" "$2"; sleep .1; probe button true; fi >/dev/null; }
move() { if [[ $on == Virtual-0 ]]; then probe motion 7 "$1" "$2"; else probe pointer "$1" "$2"; fi >/dev/null; }
lift() { if [[ $on == Virtual-0 ]]; then probe up 7; else probe button false; fi >/dev/null; }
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
probe minimizeWindow "$(probe windowFacts | jq -r 'first(.[] | select(.class == "unload-client")) | .id')" true >/dev/null; sleep .6

for on in Virtual-0 Virtual-1; do
    read -r mx my mw mh < <(kad workspaceContext | jq -r --arg on "$on" '.displayContext.displays[] | select(.name == $on) | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
    cx=$((mx + mw / 2)) cy=$((my + mh / 2))
    check "it takes a Board" is "$(board setBoard "$on" true)" on; sleep .4
    probe pointer "$cx" "$cy" >/dev/null
    first=N second=M; [[ $on == Virtual-1 ]] && first=P second=Q
    open "$first"; open "$second"
    one=$(idOf "$first") two=$(idOf "$second")
    client stickNote "$one" >/dev/null; sleep .5
    use "$two"
    probe key 31 125 >/dev/null; sleep 1
    check "Spread opens" is "$(spread)" true
    check "the notes over the windows step aside" is "$(client notesAsked)" pause

    read -r x y < <(noteOn "$one")
    press "$x" "$y"; sleep .15; lift; sleep 1
    check "a tap on the note asks for the notes on that card" grep -q "show $one" <<<"$(client notesAsked)"
    check "and opens its card" is "$(spread) $(using)" "false $one"

    probe key 31 125 >/dev/null; sleep 1
    read -r x y < <(noteOn "$one"); read -r tx ty < <(at "$two")
    press "$x" "$y"; sleep .9
    for step in 1 2 3 4; do move $((x + (tx - x) * step / 4)) $((y + (ty - y) * step / 4)); sleep .06; done
    sleep .3; lift; sleep .6
    check "a note held is carried to another card" grep -q "stick note-1 $two" <<<"$(client notesAsked)"
    check "and Spread stays" is "$(spread)" true

    # It stands on that card now, and the card it left answers a tap there.
    read -r x y < <(noteOn "$one")
    press "$x" "$y"; sleep .1; lift; sleep 1
    check "where no note is, the card answers" is "$(spread) $(using)" "false $one"
    echo "$on: asked: $(client notesAsked)"
done
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board notes: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a note on a card in a Board'"'"'s Spread is tapped, and carried to another card'
