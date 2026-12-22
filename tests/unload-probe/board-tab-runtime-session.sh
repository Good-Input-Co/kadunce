#!/usr/bin/env bash
# A tab pulled out of its window on a Board. Virtual-1 holds three windows in a
# row; the pointer presses the first, and its application opens a window and
# asks for it to be carried, as a browser does. Held still over the side of a
# window and let go, it lands there however long it was held; opened once the button is already up,
# it stands beside the window it came out of, not at the end.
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
        echo "FAIL: board tab: $name: $*" >&2; failures=$((failures + 1))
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
# The windows from left to right.
row() { board boardState | jq -r '[.[] | select(.output == "Virtual-1" and (.behind | not))] | sort_by(.drawn[0]) | map(.id) | join(" ")'; }
move() { probe contactMotion "$1" "$2" >/dev/null; sleep .1; }
at() { of "$1" .drawn | jq -r --argjson x "$2" --argjson y "$3" '"\(.[0] + .[2] * $x | floor) \(.[1] + .[3] * $y | floor)"'; }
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
for title in 'Mon A' 'Mon B' 'Mon C'; do
    client titledCompanion "$title" 240 160; sleep .5
    [[ $(app "$(idOf "$title")" .output) == Virtual-1 ]] || probe sendCaptionToOutput "$title" Virtual-1
    sleep .7
done
ta=$(idOf 'Tab A') ma=$(idOf 'Mon A') mb=$(idOf 'Mon B')
app=$(kad workspaceContext | jq -r --arg id "$ma" 'first(.applications[] | select(.windowId == $id)) | .appId')
mc=$(idOf 'Mon C')
check "three in a row" is "$(row)" "$ma $mb $mc"


pid=$(qdbus6 org.freedesktop.DBus / org.freedesktop.DBus.GetConnectionUnixProcessID co.goodinput.UnloadClient)
# 1. Held still over the side of the next window, longer than a landing waits.
use "$ma"
read -r x y < <(at "$ma" .5 .4); move "$x" "$y"
probe contactButton true >/dev/null; sleep .1
kad carryOpenedWindow early "$pid" unload-client 20 20 >/dev/null
client titledCompanion 'Tab One' 240 160; sleep .6
one=$(idOf 'Tab One')
check "pulled: it is in the hand, not on the Board" is "$(row)" "$ma $mb $mc"
check "pulled: the view stays with the window it came out of" is "$(of "$ma" .tier)" '"live"'
read -r x y < <(at "$ma" .95 .5)
move "$((x - 40))" "$y"; move "$x" "$y"; sleep .8
client tooltip; sleep 2.8
check "pulled: a tooltip over it leaves it in the hand" is "$(row)" "$ma $mb $mc"
probe contactButton false >/dev/null; sleep 1.6
check "pulled: let go, it lands beside that window" is "$(row)" "$ma $one $mb $mc"
check "pulled: in use" is "$(app "$one" .focused)" true

# 2. Opened as the button is already up, beside the window it came out of.
use "$ma"
read -r x y < <(at "$ma" .5 .4); move "$x" "$y"
kad carryOpenedWindow late "$pid" unload-client 20 20 >/dev/null
client titledCompanion 'Tab Two' 240 160; sleep 1.6
two=$(idOf 'Tab Two')
check "late: on the Board" is "$(row | wc -w)" 5
check "late: next to its source" is "$(row)" "$ma $two $one $mb $mc"

# 3. Any other window opens beside the one in use too, though it has the focus
# before it has a place, and after paging, beside one in view.
use "$ma"
client titledCompanion 'Plain' 240 160; sleep 1.6
plain=$(idOf 'Plain')
check "opened: beside the window in use" is "$(row)" "$ma $plain $two $one $mb $mc"
use "$mc"
board page Virtual-1 -1 >/dev/null; sleep .8
board page Virtual-1 -1 >/dev/null; sleep .8
stood=$(row); seen=$(board boardState | jq -r '[.[] | select(.output == "Virtual-1" and .tier == "live" and (.behind | not))] | sort_by(.drawn[0]) | map(.id) | join(" ")')
client titledCompanion 'After' 240 160; sleep 1.6
after=$(idOf 'After')
before=$(row | tr ' ' '\n' | grep -B1 "$after" | head -1)
check "opened: after a window that was in view, not at the end" grep -qw -- "$before" <<<"$seen"
check "opened: the rest stand as they stood" is "$(row | sed "s/ *$after//")" "$stood"

check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board tab: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a tab pulled out on the Board lands where it is let go, or beside its source'
