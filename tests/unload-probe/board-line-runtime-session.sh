#!/usr/bin/env bash
# The Board (BOARD.md): a line between places is dragged as a layout's divider
# is. The windows stay as they are while it is held; let go, each takes its
# place's new size, and Escape leaves everything as it was. Where a line
# between columns meets one between rows, both are held at once.
#
# Needs the tablet fixture, whose second display can hold a Board.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
failures=0
frames() { board boardState | jq -c '[.[] | select(.output == "Virtual-1")] | map({id, f: .frame, d: .drawn}) | sort_by(.id)'; }
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else echo "FAIL: board line: $name" >&2; failures=$((failures + 1)); echo "state $name: $(frames)"; fi
}
frame() { board boardState | jq -r --arg id "${w[$1]}" "first(.[] | select(.id == \$id)) | .frame[$2] | round"; }
near() { (($1 - $2 <= 3 && $2 - $1 <= 3)); }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
# A saved Board: one column, and beside it one of two rows.
place() { printf '{"app":"unload-client","title":"%s","minWidth":100,"minHeight":100}' "$1"; }
desktop=$(qdbus6 org.kde.KWin /VirtualDesktopManager org.freedesktop.DBus.Properties.Get org.kde.KWin.VirtualDesktopManager current)
kwriteconfig6 --file kaduncerc --group BoardSaved --key "Virtual-1@$desktop" \
    "{\"root\":{\"axis\":\"across\",\"weights\":[0.5,0.5],\"children\":[$(place Tall),{\"axis\":\"down\",\"weights\":[0.5,0.5],\"children\":[$(place Upper),$(place Lower)]}]}}"
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
read -r mx my mw mh < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-1") | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
board setBoard Virtual-1 true
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
declare -A w
for name in Tall Upper Lower; do
    probe pointer $((mx + mw / 2)) $((my + mh / 2))
    client titledCompanion "$name" 400 300; sleep .9
    w[$name]=$(probe windowIdByCaption "$name")
done
sleep 1
check "the saved rows are back" test "$(frame Upper 0)" = "$(frame Lower 0)" -a "$(frame Lower 1)" -gt "$(frame Upper 1)"
before=$(frames)
column=$(($(frame Tall 0) + $(frame Tall 2) + 5))
row=$(($(frame Upper 1) + $(frame Upper 3) + 5))
high=$(($(frame Upper 1) + $(frame Upper 3) / 3))
echo "column line $column, row line $row"

# 1. The line between the columns.
probe pointer "$column" "$high"; sleep .3
probe button true; sleep .1
for step in 1 2 3 4; do probe pointer $((column - step * 20)) "$high"; sleep .06; done
sleep .3
check "held, no window moves or is resized" test "$(frames)" = "$before"
probe button false; sleep .8
check "let go, the line is where the hand was" near "$(($(frame Tall 0) + $(frame Tall 2) + 5))" $((column - 80))
check "and the column beside took the room" near "$(frame Upper 2)" "$(($(jq -r --arg id "${w[Upper]}" 'first(.[] | select(.id == $id)) | .f[2] | round' <<<"$before") + 80))"
check "each stands where it is drawn" jq -e 'all(.[]; .f == .d)' <<<"$(frames)"

# 2. Escape leaves it where it was.
now=$(frames)
column=$((column - 80))
probe pointer "$column" "$high"; sleep .3
probe button true; sleep .1
probe pointer $((column + 60)) "$high"; sleep .2
probe key 1 0; sleep .2
probe button false; sleep .8
check "Escape leaves every window as it was" test "$(frames)" = "$now"

# 3. Where the lines meet, both move, by touch.
probe down 71 "$column" "$row"; sleep .1
for step in 1 2 3 4; do probe motion 71 $((column + step * 15)) $((row + step * 10)); sleep .06; done
sleep .3
check "both held, no window moves" test "$(frames)" = "$now"
probe up 71; sleep .8
check "both lines moved, across" near "$(($(frame Tall 0) + $(frame Tall 2) + 5))" $((column + 60))
check "and down" near "$(($(frame Upper 1) + $(frame Upper 3) + 5))" $((row + 40))
check "the windows of the rows keep one gap" near "$(($(frame Lower 1) - $(frame Upper 1) - $(frame Upper 3)))" 10

test "$(probe releaseRuntime)" = true || true
sleep .8
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.unloadEffect kwin4_effect_kadunce
if ((failures)); then echo "FAIL: board line: $failures checks" >&2; exit 1; fi
echo 'PASS: a line on the Board is dragged as a divider, and the windows follow once it is let go'
