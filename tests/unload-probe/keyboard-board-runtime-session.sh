#!/usr/bin/env bash
# ARCHITECTURE.md § Input ownership, on a Board: Spread opening with the keys
# up puts them away, they stay away as it closes, and a tap on the text brings
# them again.
#
# Needs the tablet fixture and an input method. Every check is reported, so a
# failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
vk() { qdbus6 org.kde.KWin /VirtualKeyboard org.kde.kwin.VirtualKeyboard."$@"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else echo "FAIL: keyboard board: $name: $*" >&2; failures=$((failures + 1)); fi
}
is() { test "$1" = "$2"; }
spread() { board boardState | jq -r 'length > 0 and all(.[]; .spread)'; }
# On the text itself, where its cursor stands.
tap() {
    local x y
    client focusText 'Keyboard centre probe'; sleep .6
    read -r x y < <(probe keyboardState | jq -r '.cursor | "\(.x + 40 | floor) \(.y + .height / 2 | floor)"')
    probe down 1 "$x" "$y" >/dev/null; sleep .05; probe up 1 >/dev/null; sleep 1.5
}
for attempt in {1..40}; do qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe && break; sleep .1; done
for attempt in {1..40}; do [[ $(vk available 2>/dev/null) == true ]] && break; sleep .1; done
test "$(vk available)" = true || { echo 'FAIL: keyboard board: no input method' >&2; exit 1; }
QT_IM_MODULE=wayland "${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client hideMain; sleep .4
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .8
client titledCompanion Other 400 300; sleep 1
client centreTextCompanion; sleep 1.5
probe windowFacts | jq -c '[.[] | select(.normal) | [.caption, .active, .x, .y, .width, .height]]'
tap
check "a tap on the text brings the keys" is "$(vk visible)" true
kad showCardLine >/dev/null; sleep 1.5
check "Spread opens" is "$(spread)" true
check "and puts them away" is "$(vk visible)" false
probe key 1 0 >/dev/null; sleep 1.5
check "closed, they stay away" is "$(spread) $(vk visible)" "false false"
tap
check "until the text is tapped again" is "$(vk visible)" true
if ((failures)); then echo "FAIL: keyboard board: $failures checks failed" >&2; exit 1; fi
echo 'PASS: the keys go as Spread opens on a Board'
