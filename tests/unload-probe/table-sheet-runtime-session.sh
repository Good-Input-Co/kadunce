#!/usr/bin/env bash
# A bar over everything, as Shuffle's tour stands above the dock, keeps its own
# presses while Table is open, the pointer's and a finger's, and Table stays
# open under it. A press beside the bar is Table's still.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else echo "FAIL: table sheet: $name" >&2; failures=$((failures + 1)); fi
}
is() { test "$1" = "$2"; }
open() { kad tableState | jq -r .open; }
for _ in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
probe pointer 600 400
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" & client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client companion 'One'; sleep .4
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce; sleep .8
client overlayBar 400 48 60; sleep .5
read -r wide tall < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-0") | .geometry | "\(.width) \(.height)"')
x=$((wide / 2)); y=$((tall - 84))
click() { probe pointer "$1" "$2"; sleep .1; probe button true; sleep .05; probe button false; sleep .3; }
tap() { probe down 1 "$1" "$2"; sleep .05; probe up 1; sleep .3; }
check "the bar hears a click with Table closed" is "$(click $x $y; client overlayPresses)" 1
probe pointer $x 300; kad toggleTable; sleep .6
check "Table is open" is "$(open)" true
check "the bar hears a click with Table open" is "$(click $x $y; client overlayPresses)" 2
check "and another, the pointer still on it" is "$(click $x $y; client overlayPresses)" 3
check "Table stays open under the bar" is "$(open)" true
probe pointer $x 300; sleep .1
check "the pointer is Table's again beside the bar" is "$(probe mouseIntercepted)" true
check "the bar hears a finger with Table open" is "$(tap $x $y; client overlayPresses)" 4
check "and another" is "$(tap $((x + 20)) $y; client overlayPresses)" 5
check "Table is open still" is "$(open)" true
tap 40 $((tall - 200)); sleep .3
check "a tap beside the bar closes Table" is "$(open)" false
check "and the bar heard none of it" is "$(client overlayPresses)" 5
if ((failures)); then echo "FAIL: table sheet: $failures checks failed" >&2; exit 1; fi
echo "PASS: a bar over an open Table keeps its own presses"
