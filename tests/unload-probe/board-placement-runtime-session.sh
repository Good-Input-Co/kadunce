#!/usr/bin/env bash
# REQUESTS.md: an application another program carries over a Board, as the dock
# does, is named the places a carried window is, and let go it takes that
# place: at a card's side, in its Stack, or at the Board's end. One not open
# yet lands there as it opens, one open comes from wherever it stands, and a
# place too small, the dock's band and Escape give it none.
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
        echo "FAIL: board placement: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(board boardState | jq -c '[.[] | {window, id: .id[0:4], tier, behind, stack, drawn, active}]')"
        echo "apps $(kad workspaceContext | jq -c '[.applications[] | {title, id: .windowId[0:4], output, hasCard, pane, focused, minimized, stackSize, paneStack}]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
app() { kad workspaceContext | jq -r --arg id "$1" "first(.applications[] | select(.windowId == \$id)) | $2"; }
of() { board boardState | jq -c --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
# Its place, the size of its Stack, and how many places the Board shows.
place() { of "$1" '.drawn | map(floor)'; }
stack() { of "$1" .stack; }
waits() { of "$1" .behind; }
places() { board boardState | jq '[.[] | select(.output == "Virtual-1" and (.behind | not))] | length'; }
use() { probe activateWindowId "$1" >/dev/null; sleep .7; }
aim() { kad aimPlacement "$1" "$2"; }
# Carried by an app's name and, when open, its window; then let go at a point.
carry() { board carryApplication "$app" "$1" >/dev/null; }
let_go() { kad placeApplication "$app" "$1" "$2" "$3" "drop-$RANDOM"; }
# A point of a card: across and down it, as shares of its size.
at() { of "$1" .drawn | jq -r --argjson x "$2" --argjson y "$3" '"\(.[0] + .[2] * $x | floor) \(.[1] + .[3] * $y | floor)"'; }
under() { jq -n --argjson a "$(of "$1" .drawn)" --argjson b "$(of "$2" .drawn)" '($a[0] - $b[0] | fabs) < 3 and $b[1] > $a[1] + $a[3] * .9 and ($a[3] - $b[3] | fabs) < 40'; }
right_of() { jq -n --argjson a "$(of "$1" .drawn)" --argjson b "$(of "$2" .drawn)" '$b[0] > $a[0] + $a[2] * .9 and ($a[1] - $b[1] | fabs) < 3'; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
read -r mx my mw mh < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-1") | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client titledCompanion 'Tab A' 240 160; sleep .5
board setBoard Virtual-1 true >/dev/null
probe pointer $((mx + mw / 2)) $((my + mh / 2))
for title in 'Mon A' 'Mon B'; do
    client titledCompanion "$title" 240 160; sleep .5
    [[ $(app "$(idOf "$title")" .output) == Virtual-1 ]] || probe sendCaptionToOutput "$title" Virtual-1
    sleep .7
done
ta=$(idOf 'Tab A') ma=$(idOf 'Mon A') mb=$(idOf 'Mon B')
app=$(kad workspaceContext | jq -r --arg id "$ma" 'first(.applications[] | select(.windowId == $id)) | .appId')
check "two places" is "$(places)" 2

# 0. Beside a card too narrow to share, the map shows the column it opens:
# every card steps aside whole, and stands as it was once nothing is carried.
use "$ma"
stood=$(of "$ma" .drawn)
carry ''
read -r x y < <(at "$ma" .05 .5)
check "own column: a side is a place" is "$(aim "$x" "$y")" place; sleep .5
check "own column: the card steps aside whole" jq -en --argjson was "$stood" --argjson now "$(of "$ma" .seen)" \
    '$now[0] > $was[0] + $was[2] * .8 and ($now[2] - $was[2] | fabs) < 2'
kad clearPlacementAim; sleep .5
check "own column: put back" is "$(of "$ma" '.seen | map(floor)')" "$(jq -c 'map(floor)' <<<"$stood")"

# 1. Not open yet, let go at a card's foot: it opens in a small place under it.
carry ''
read -r x y < <(at "$ma" .5 .95)
check "map: a card's foot is a place" is "$(aim "$x" "$y")" place
check "map: the dock's band is none" is "$(aim "$x" $((my + mh - 10)))" none
check "map: and a place again" is "$(aim "$x" "$y")" place
check "launch: taken" is "$(let_go '' "$x" "$y")" true
client titledCompanion 'New A' 240 160; sleep 1.3
na=$(idOf 'New A')
check "launch: under that card, sharing its column" is "$(under "$ma" "$na") $(places)" "true 3"
check "launch: its window stands there" is "$(of "$na" '.frame | map(floor)')" "$(place "$na")"
check "launch: in use" is "$(app "$na" .focused)" true

# 2. Over a card's middle it joins that card's Stack.
carry ''
read -r x y < <(at "$mb" .5 .5)
check "map: a card's middle is a place" is "$(aim "$x" "$y")" place
check "launch: into the Stack, taken" is "$(let_go '' "$x" "$y")" true
client titledCompanion 'New B' 240 160; sleep 1.3
nb=$(idOf 'New B')
check "launch: in front of that card" is "$(places) $(stack "$nb") $(waits "$mb")" "3 2 true"

# 3. Already open here: it moves, and its Stack goes with it.
carry "$mb"
read -r x y < <(at "$na" .95 .5)
check "open: a side is a place" is "$(aim "$x" "$y")" place
check "open: nothing moves before it is let go" is "$(places) $(waits "$mb")" "3 true"
check "open: taken" is "$(let_go "$mb" "$x" "$y")" true; sleep 1
check "open: at that side, its Stack behind it" is "$(right_of "$na" "$mb") $(stack "$mb") $(places)" "true 2 3"
check "open: in use" is "$(app "$mb" .focused)" true

# 4. From the other display.
carry "$ta"
read -r x y < <(at "$ma" .5 .95)
check "sent: a place" is "$(aim "$x" "$y")" place
check "sent: taken" is "$(let_go "$ta" "$x" "$y")" true; sleep 2
check "sent: under that card" is "$(app "$ta" .output) $(under "$ma" "$ta") $(places)" "Virtual-1 true 4"
check "sent: in use" is "$(app "$ta" .focused)" true

# 5. Minimized, it comes to the place, not back to where it was.
probe minimizeWindow "$ta" true >/dev/null; sleep .9
check "minimized: its place closed" is "$(places)" 3
carry "$ta"
read -r x y < <(at "$ma" .95 .5)
check "minimized: a place" is "$(aim "$x" "$y")" place
check "minimized: taken" is "$(let_go "$ta" "$x" "$y")" true; sleep 1.3
check "minimized: at that side" is "$(right_of "$ma" "$ta") $(places)" "true 4"

# 6. One that needs more than a place has is offered none there.
client companionMinimumSize 'Tab A' 240 1200; sleep .5
carry "$ta"
read -r x y < <(at "$na" .5 .05)
was=$(board boardState | jq -c '[.[] | {id, frame}]')
check "too small: no place" is "$(aim "$x" "$y")" none
check "too small: refused" is "$(let_go "$ta" "$x" "$y")" false; sleep .6
check "too small: nothing moved" is "$(board boardState | jq -c '[.[] | {id, frame}]')" "$was"

# 7. Escape while it is carried: let go after that, it goes nowhere.
carry ''
read -r x y < <(at "$ma" .5 .05)
check "Escape: a place before" is "$(aim "$x" "$y")" place
probe key 1 0 >/dev/null; sleep .2
check "Escape: none after" is "$(aim "$x" "$y")" none
check "Escape: refused" is "$(let_go '' "$x" "$y")" false
carry ''
check "Escape: the next carry is named places" is "$(aim "$x" "$y")" place
kad clearPlacementAim; sleep .4
check "cleared: nothing moved" is "$(board boardState | jq -c '[.[] | {id, frame}]')" "$was"

# 8. One started for a place whose request is dropped opens as any does.
carry ''; aim "$x" "$y" >/dev/null
kad placeApplication "$app" '' "$x" "$y" dropped >/dev/null
kad cancelPlacement dropped
client titledCompanion 'New C' 240 160; sleep 1.3
check "cancelled: not over that card" is "$(under "$(idOf 'New C')" "$ma")" false

# 9. One still starting keeps its place through another drop, refused or not.
use "$ma"
carry ''; read -r x y < <(at "$ma" .5 .05)
check "waiting: a place" is "$(aim "$x" "$y") $(let_go '' "$x" "$y")" "place true"
kad placeApplication "$app" "$na" 1 1 refused >/dev/null; sleep .2
client titledCompanion 'New D' 240 160; sleep 1.3
check "waiting: over that card all the same" is "$(under "$(idOf 'New D')" "$ma")" true

# 10. A finished screenshot stands over the Board at its own size.
use "$ma"
was=$(board boardState | jq -c '[.[] | {id, drawn}]')
client terminalTextCompanion org.kde.spectacle; sleep 1.3
check "screenshot: nothing moved, nor paged" is "$(board boardState | jq -c '[.[] | {id, drawn}]')" "$was"
check "screenshot: over the Board" is "$(probe windowFacts | jq -r 'first(.[] | select(.caption == "Keyboard terminal probe")) | "\(.output) \(.hidden)"')" "Virtual-1 false"
check "screenshot: at its own size" is "$(probe windowGeometry "$(idOf 'Keyboard terminal probe')" | jq -c '.width >= 560 and .width <= 568')" true # its title bar may have sides

check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board placement: $failures checks failed" >&2; exit 1; fi
echo 'PASS: an application carried over the Board goes to the place it is let go on'
