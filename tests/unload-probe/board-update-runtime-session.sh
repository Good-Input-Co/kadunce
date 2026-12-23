#!/usr/bin/env bash
# What a person keeps who had cards before every display had a Board: Kadunce
# goes as they left it, a pair and a Stack on one display, a Stack and two
# cards on the other, and comes back with a Board on each. Every window is on
# its own display's Board, within reach. Cards kept no Stack past their end.
#
# Needs the tablet fixture, for its two displays. Every check is reported, so
# a failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
effects() { qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects."$@"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: board update: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(board boardState | jq -c '[.[] | {id: .id[1:5], output, tier, behind, stack}]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
use() { probe activateWindowId "$(idOf "$1")" >/dev/null; sleep .8; }
names() { kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries'; }
# The windows of a display, by name.
on() { board boardState | jq -r --arg on "$1" --argjson names "$(names)" '[.[] | select(.output == $on) | $names[.id]] | sort | join(" ")'; }
shows() { kad workspaceContext | jq -c '[.applications[] | {title, output, hasCard, pane, stackSize, paneStack: (.paneStack | length)}]'; }
for attempt in {1..40}; do
    if effects loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
effects loadEffect kwin4_effect_kadunce; sleep .5
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client hideMain; sleep .4
open() { client titledCompanion "$1" 500 400; sleep .8; probe sendCaptionToOutput "$1" "$2" >/dev/null; sleep .4; }
for name in A B C D; do open $name Virtual-0; done
for name in E F G H; do open $name Virtual-1; done
# A Stack and a pair among the cards, and a layout with a Stack beside them.
use A; use B; probe keyHeld 31 1 125 42 >/dev/null; sleep 1
use C; use D; probe key 48 125 >/dev/null; sleep 1.2
kad setDisplaySizing Virtual-1 connected >/dev/null; sleep 1
use E; use F; probe keyHeld 31 1 125 42 >/dev/null; sleep 1
echo "before $(shows)"
check "no display had a Board" is "$(board boardState | jq length)" 0

effects unloadEffect kwin4_effect_kadunce; sleep 1.5
kwriteconfig6 --file kaduncerc --group Board --key Always true
effects loadEffect kwin4_effect_kadunce; sleep 3.5
echo "after $(shows)"
echo "rails $(board rail Virtual-0) $(board rail Virtual-1)"
check "the first display's windows are on its Board" is "$(on Virtual-0)" "A B C D"
check "the other's on its own" is "$(on Virtual-1)" "E F G H"
for output in Virtual-0 Virtual-1; do
    check "$output: every view is whole" is "$(board rail "$output" | jq '.view as $v | all(.columns[]; .[1] <= $v + 2)')" true
done
check "nothing is minimized" is "$(probe windowFacts | jq '[.[] | select(.minimized)] | length')" 0
check "no window has two owners" test -z "$(kad ownershipViolations)"

# And off: they are all in reach.
effects unloadEffect kwin4_effect_kadunce; sleep 1.5
check "off, every window is on a screen" is "$(probe windowFacts | jq '[.[] | select(.y > 1500 or .x > 6000)] | length')" 0
if ((failures)); then echo "FAIL: board update: $failures checks failed" >&2; exit 1; fi
echo 'PASS: windows from before every display had a Board are on theirs'
