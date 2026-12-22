#!/usr/bin/env bash
# The Board (BOARD.md) keeps to the room the panels leave: one that comes
# after the windows are laid out, as after its display is switched off and
# on, moves them out from under it, and one that goes gives its room back.
#
# Needs the tablet fixture, whose second display can hold a Board.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
failures=0
live() { board boardState | jq -c '[.[] | select(.output == "Virtual-1" and .tier == "live")] | map({id, f: .frame, d: .drawn}) | sort_by(.id)'; }
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else echo "FAIL: board panel: $name" >&2; failures=$((failures + 1)); echo "state $name: $(live)"; fi
}
# The edges every window in view shares, and that each stands where it is drawn.
top() { live | jq -r 'map(.f[1]) | min | round'; }
foot() { live | jq -r 'map(.f[1] + .f[3]) | max | round'; }
drawn() { live | jq -e 'length >= 1 and all(.[]; .f == .d)'; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
read -r mx my mw mh < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-1") | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
board setBoard Virtual-1 true
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
for name in One Two Three; do
    probe pointer $((mx + mw / 2)) $((my + mh / 2))
    client titledCompanion "Board $name" 560 420; sleep .8
done
high=$(top) low=$(foot)
echo "laid out from $high to $low"
client topBarSurface Virtual-1 40; sleep 1.2
check "a panel that comes later has its room" test "$(top)" = $((high + 40))
check "and the feet of the windows stay" test "$(foot)" = "$low"
check "each stands where it is drawn" drawn

# The panel's display switched off and on: its panel comes back after it.
kscreen-doctor output.Virtual-1.disable >/dev/null 2>&1; sleep 1.5
kscreen-doctor output.Virtual-1.enable >/dev/null 2>&1; sleep 2.5
echo "back $(live)"
client topBarSurface Virtual-1 60; sleep 1.5
room=$(kad workspaceContext | jq -c '.displayContext.displays[] | select(.name == "Virtual-1") | .geometry')
echo "display $room, from $(top) to $(foot)"
check "back again, the windows stand under the panel" test "$(top)" -ge $((my + 60))
check "every one where it is drawn" drawn

# One that comes while another desktop is shown has its room on the way back.
desktops() { busctl --user call org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager "$@"; }
current() { busctl --user --json=short get-property org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager current | jq -r .data; }
show() { busctl --user set-property org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager current s "$1"; }
first=$(current)
desktops createDesktop us 1 Second >/dev/null; sleep .4
second=$(busctl --user --json=short get-property org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager desktops | jq -r --arg f "$first" '.data[] | .[1] | select(. != $f)' | head -1)
show "$second"; sleep 1
high=$((my + 60))
client topBarSurface Virtual-1 30; sleep 1
show "$first"; sleep 1.5
echo "returned $(live)"
check "back on its desktop, the Board has the room left now" test "$(top)" -ge $((high + 30))
check "and stands where it is drawn there" drawn

test "$(probe releaseRuntime)" = true || true
sleep .8
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.unloadEffect kwin4_effect_kadunce
if ((failures)); then echo "FAIL: board panel: $failures checks" >&2; exit 1; fi
echo 'PASS: the Board keeps to the room its panels leave, whenever they come'
