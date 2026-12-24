#!/usr/bin/env bash
# A Stack carried from one display's Board to another's goes whole, waits
# there behind the same window, and comes back; none of it is left behind.
#
# Needs the tablet fixture with three displays: the first is the card
# display, which never takes a Board.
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
        echo "FAIL: two Boards: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(board boardState | jq -c '[.[] | {window, id: .id[0:4], output, tier, behind, stack, drawn}]')"
    fi
}
is() { test "$1" = "$2"; }
of() { board boardState | jq -c --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
# The windows a display's Board holds, and how many places they stand in.
holds() { board boardState | jq -r --arg out "$1" '[.[] | select(.output == $out).id] | sort | join(" ")'; }
places() { board boardState | jq --arg out "$1" '[.[] | select(.output == $out and (.behind | not))] | length'; }
id_of() { probe windowIdByCaption "$1"; }
sorted() { printf '%s\n' "$@" | sort | xargs; }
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
for output in Virtual-1 Virtual-2; do check "$output takes a Board" is "$(board setBoard "$output" true)" on; done
for title in 'Two A' 'Two B' 'Two C' 'Two D' 'Two E'; do
    client titledCompanion "$title" 500 400; sleep .5
    to=Virtual-1; [[ $title == 'Two E' ]] && to=Virtual-2
    [[ $(kad workspaceContext | jq -r --arg id "$(id_of "$title")" 'first(.applications[] | select(.windowId == $id)).output') == "$to" ]] \
        || probe sendCaptionToOutput "$title" "$to" >/dev/null
    sleep .7
done
a=$(id_of 'Two A') b=$(id_of 'Two B') c=$(id_of 'Two C') d=$(id_of 'Two D') e=$(id_of 'Two E')
check "four windows here, one there" is "$(places Virtual-1) $(places Virtual-2)" "4 1"

# Three of them become one Stack, C in front.
stack_key() { probe activateWindowId "$1" >/dev/null; sleep .7; probe keyHeld 31 1 125 42 >/dev/null; sleep .9; }
probe activateWindowId "$a" >/dev/null; sleep .7
stack_key "$b"; stack_key "$c"
check "a Stack of three" is "$(of "$c" .stack) $(places Virtual-1)" "3 2"

probe sendCaptionToOutput 'Two C' Virtual-2 >/dev/null; sleep 4
check "sent: one place there, C in front" is "$(places Virtual-2) $(of "$c" .stack) $(of "$c" .behind) $(of "$a" .behind) $(of "$b" .behind)" "2 3 false true true"
check "sent: all three are there" is "$(holds Virtual-2)" "$(sorted "$a" "$b" "$c" "$e")"
check "sent: one window is left here" is "$(holds Virtual-1)" "$d"

probe sendCaptionToOutput 'Two C' Virtual-1 >/dev/null; sleep 4
check "back: one place here, the Stack whole" is "$(places Virtual-1) $(of "$c" .stack) $(of "$c" .behind)" "2 3 false"
check "back: none is left there" is "$(holds Virtual-1) / $(holds Virtual-2)" "$(sorted "$a" "$b" "$c" "$d") / $e"
if ((failures)); then echo "FAIL: two Boards: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a Stack goes from one Board to another whole, and back'
