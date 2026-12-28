#!/usr/bin/env bash
# The Board (BOARD.md): a saved Board gives a window its own place back, and a
# place whose window has not come back takes no room: none on the Board, none
# in its rail, and none in what is saved once it has been let go.
#
# Needs the tablet fixture, whose second display can hold a Board.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else echo "FAIL: board return: $name" >&2; failures=$((failures + 1)); echo "state $name: $(rail) $(order) $(saved)"; fi
}
rail() { board rail Virtual-1; }
is() { rail | jq -e "$1"; }
order() { board boardState | jq -c --argjson facts "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" '[.[] | select(.output == "Virtual-1")] | sort_by(.drawn[0]) | map($facts[.id])'; }
saved() { grep -A3 '^\[BoardSaved\]' "${XDG_CONFIG_HOME}/kaduncerc" | grep -o '"mark":"[^"]*"' | sort | tr '\n' ' '; }
# How a saved place names a window (TitleMark.h).
mark() { printf '"mark":"%s"' "$(printf %s "$1" | sha256sum | cut -c1-2)"; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
read -r mx my mw mh < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-1") | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
board setBoard Virtual-1 true
probe pointer $((mx + mw / 2)) $((my + mh / 2))
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
for name in One Two Three Four Five; do
    probe pointer $((mx + mw / 2)) $((my + mh / 2))
    client titledCompanion "Board $name" 560 420
    sleep .7
done
sleep 1
many=$(rail | jq '.columns | length')
echo "columns with every window: $many; order $(order)"
check "the Board is wider than its display" is '.width > .view'

# 1. Switched off, three windows close; switched on, the rest come together.
board setBoard Virtual-1 false; sleep 1.2
for name in One Three Four; do client closeCompanion "Board $name"; sleep .3; done
sleep .5
board setBoard Virtual-1 true; sleep 2
count=$(board boardState | jq '[.[] | select(.output == "Virtual-1")] | length')
echo "back: $count windows; $(order)"
check "the rail has no place without a window" is ".columns | length <= $count"
check "the places closed up" is '.width < 2.3 * .view'
check "every window left is on the Board" test "$count" -ge 2
check "the other places are kept for now" grep -qF "$(mark 'Board Three')" <<<"$(saved)"

# 2. One comes back in time: it takes its own place between the others.
probe pointer $((mx + mw / 2)) $((my + mh / 2))
client titledCompanion "Board Three" 560 420; sleep 1.5
check "it stands where it stood" jq -e '(index("Board Two") < index("Board Three")) and (index("Board Three") < index("Board Five"))' <<<"$(order | jq -c 'map(select(startswith("Board")))')"
kept=$(rail)

# 3. The rest are let go with nothing on the Board changing.
sleep 21.5
check "nothing moved as they were let go" test "$(rail)" = "$kept"
check "they are saved no longer" test -z "$(saved | grep -F "$(mark 'Board Four')")"
check "and the ones here still are" grep -qF "$(mark 'Board Three')" <<<"$(saved)"

# 4. Meta+B never takes a Board apart: its windows stay, in their order, and
# every column has half the screen.
stood=$(order)
board page Virtual-1 1; sleep .8
probe key 48 125; sleep 1.2
check "Meta+B keeps every window in its order" test "$(order)" = "$stood"
check "and gives every column a half" is '.view as $v | (.columns | length) >= 2 and all(.columns[]; (.[1] - $v / 2) | fabs <= 1)'

test "$(probe releaseRuntime)" = true || true
sleep .8
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.unloadEffect kwin4_effect_kadunce
if ((failures)); then echo "FAIL: board return: $failures checks" >&2; exit 1; fi
echo 'PASS: places without a window take no room, and a window that comes back has its own'
