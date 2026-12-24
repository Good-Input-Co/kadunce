#!/usr/bin/env bash
# A saved Board keeps its Stacks: cards that come back stand in the Stack they
# stood in, in its order, whichever of them comes first.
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
saved() { grep -A3 '^\[BoardSaved\]' "${XDG_CONFIG_HOME}/kaduncerc" | grep -o '"title":"[^"]*"' | sort | tr '\n' ' '; }
kwriteconfig6 --file kaduncerc --group Board --key WholeViews true
kwriteconfig6 --file kaduncerc --group Board --key AnyDisplay true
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
for name in One Two Three Four; do
    probe pointer $((mx + mw / 2)) $((my + mh / 2))
    client titledCompanion "Card $name" 560 420
    sleep .8
done
idOf() { probe windowIdByCaption "Card $1"; }
of() { board boardState | jq -c --arg id "$(idOf "$1")" "first(.[] | select(.id == \$id)) | $2"; }
behind() { kad workspaceContext | jq -r --arg id "$(idOf "$1")" --argjson names "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" \
    'first(.applications[] | select(.windowId == $id)) | [.paneStack[]? | $names[.] // .] | join(",")'; }
use() { probe activateWindowId "$(idOf "$1")" >/dev/null; sleep .6; }
# Three of them in one Stack, Three in front, then Two and One.
use One; use Two; probe keyHeld 31 1 125 42 >/dev/null; sleep 1
use Three; use Two; use Three; probe keyHeld 31 1 125 42 >/dev/null; sleep 1
stood="$(of Three .stack) $(behind Three)"
echo "stacked: $stood; $(order)"
check "a Stack of three" test "$(of Three .stack)" = 3
check "it is saved" grep -q '"stacks"' "${XDG_CONFIG_HOME}/kaduncerc"

# 1. Its windows close with the Board off, as at the end of a session, and
# come back one by one, the last of the Stack first.
board setBoard Virtual-1 false; sleep 1.2
for name in One Two Three Four; do client closeCompanion "Card $name"; sleep .3; done
sleep .5
board setBoard Virtual-1 true; sleep 1.5
for name in One Four Three Two; do
    probe pointer $((mx + mw / 2)) $((my + mh / 2))
    client titledCompanion "Card $name" 560 420; sleep 1.2
    echo "after $name: $(order) behind Three: $(behind Three)"
done
check "the Stack is as it stood" test "$(of Three .stack) $(behind Three)" = "$stood"
check "and Four has a place of its own" test "$(of Four '"\(.stack) \(.behind)"' | tr -d '"')" = "1 false"
# Signing in: the Boards open with the effect, before any window, and each
# window goes to the display whose Board kept its place.
board setBoard Virtual-0 true
read -r tx ty < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-0") | .geometry | "\(.x + .width / 2 | floor) \(.y + .height / 2 | floor)"')
probe minimizeWindow "$(probe windowFacts | jq -r 'first(.[] | select(.class == "unload-client" and (.title // .caption // "" | startswith("Card") | not))) | .id')" true >/dev/null; sleep .5
probe pointer "$tx" "$ty"
client titledCompanion "Card Five" 560 420; sleep 1.5
check "Five is on the other display" test "$(of Five .output)" = '"Virtual-0"'
cp "${XDG_CONFIG_HOME}/kaduncerc" "${XDG_RUNTIME_DIR}/kaduncerc.kept"
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.unloadEffect kwin4_effect_kadunce; sleep 1
for name in One Two Three Four Five; do client closeCompanion "Card $name"; sleep .2; done
sleep .5
cp "${XDG_RUNTIME_DIR}/kaduncerc.kept" "${XDG_CONFIG_HOME}/kaduncerc"
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce; sleep 1.5
for name in Five Four One Three Two; do
    probe pointer $((mx + mw / 2)) $((my + mh / 2))
    client titledCompanion "Card $name" 560 420; sleep 1.2
    echo "signed in, after $name: $(order) behind Three: $(behind Three)"
done
check "signed in, the Stack is as it stood" test "$(of Three .stack) $(behind Three)" = "$stood"
check "and Five is back on its own display" test "$(of Five .output)" = '"Virtual-0"'
check "none has two owners" test -z "$(kad ownershipViolations)"

if ((failures)); then echo "FAIL: board stack return: $failures checks" >&2; exit 1; fi
echo 'PASS: a Stack on a Board comes back as it stood'
