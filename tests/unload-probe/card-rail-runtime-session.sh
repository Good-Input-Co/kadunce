#!/usr/bin/env bash
# The rail of a display that holds cards (CardRail.cpp): its row as the dock
# shows it, a screen for each entry, lit where the card or layout shown
# stands. A tap on a piece, a slide let go and a page each bring another entry
# into use, and in Spread the row comes to it.
#
# Needs the tablet fixture: only a display that can own cards holds cards.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else echo "FAIL: card rail: $name" >&2; failures=$((failures + 1)); echo "state $name: $(rail) $(kad workspaceContext | jq -c '[.cardStage.presentation, .cardStage.selectedCardId]')"; fi
}
rail() { board rail Virtual-0; }
is() { rail | jq -e "$@"; }
at() { is --argjson n "$1" '.offset == $n * .view'; }
entries() { is --argjson n "$1" '.width == $n * .view'; }
context() { kad workspaceContext | jq -e "$@"; }
active() { context --arg id "$1" '.cardStage.presentation == "active" and .cardStage.selectedCardId == $id'; }
layout_shown() { context '.cardStage.presentation == "bento"'; }
signals=$XDG_RUNTIME_DIR/rail-signals
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
kwriteconfig6 --file kaduncerc --group Spread --key PairsAsOne true
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" "${monitor_pid:-}" 2>/dev/null || true' EXIT
sleep 1
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .8
declare -A w
w[Base]=$(kad workspaceContext | jq -r '.applications[0].windowId')

# 1. One window: one whole piece, all of it on the screen.
kad showActive; sleep .6
check "one window: one piece" is '(.columns | length) == 1 and .columns[0][0] == 0 and .columns[0][1] == .view and .width == .view and .offset == 0 and .steps'
for name in Alpha Beta Gamma; do client titledCompanion "$name" 500 400; sleep 1; w[$name]=$(probe windowIdByCaption "$name"); done
check "four cards: four pieces" is '(.columns | length) == 4 and .width == 4 * .view'
check "each piece names its application, not its window" is '(.names | length) == 4 and all(.names[]; . == "unload-client")'
here=$(rail | jq '.offset / .view')
check "lit where the shown card stands" active "${w[Gamma]}"
order=$(kad workspaceContext | jq -c '[.applications[] | select(.hasCard)] | sort_by(.entry) | map(.windowId)')
check "in the row's own order" test "$(jq -r --argjson n "$here" '.[$n]' <<<"$order")" = "${w[Gamma]}"

# 2. A tap on a piece brings its card into use, and the dock is told.
dbus-monitor "type='signal',interface='co.goodinput.Kadunce.Board',member='railChanged'" >"$signals" & monitor_pid=$!
sleep .5
check "a tap is taken" test "$(board goTo Virtual-0 0)" = true
sleep 1.2
check "the first card is in use" active "$(jq -r '.[0]' <<<"$order")"
check "the first piece is lit" at 0
check "the dock is told" grep -q offset "$signals"
check "no piece past the last" test "$(board goTo Virtual-0 9)" = false

# 3. The windows follow a slide when it is let go, to the nearest card.
view=$(rail | jq .view)
check "a slide is taken" test "$(board slideTo Virtual-0 $((view * 16 / 10)) false)" = true
sleep .6
check "nothing moves under the hand" at 0
board slideTo Virtual-0 $((view * 16 / 10)) true; sleep 1.2
check "let go, the nearest card is in use" active "$(jq -r '.[2]' <<<"$order")"
check "and its piece is lit" at 2

# 4. A page is one card, and stops at the row's end.
board page Virtual-0 1; sleep 1.2
check "a page goes on one card" at 3
board page Virtual-0 1; sleep 1
check "and stays at the end" at 3
board page Virtual-0 -1; sleep 1.2
check "and back" at 2

# 5. A side by side is one entry in two pieces, shown or not.
probe activateWindowId "${w[Gamma]}" >/dev/null; sleep .6
probe key 48 125; sleep 1.4
check "the pair is shown" layout_shown
check "three entries, one of them in two pieces" is '. as $r | .width == 3 * .view and (.columns | length) == 4 and ([.columns[] | select(.[1] < $r.view)] | length) == 2'
pair=$(rail | jq '.offset / .view')
check "lit over both halves" is --argjson n "$pair" '. as $r | [.columns[] | select(.[0] >= $n * $r.view and .[0] < ($n + 1) * $r.view)] | length == 2'
whole=$(rail | jq '. as $r | [.columns | to_entries[] | select(.value[1] == $r.view) | .key][0]')
board goTo Virtual-0 "$whole"; sleep 1.4
check "from the pair to a card" context '.cardStage.presentation == "active"'
check "the pair keeps its two pieces" is '. as $r | .width == 3 * .view and ([.columns[] | select(.[1] < $r.view)] | length) == 2'
half=$(rail | jq '. as $r | [.columns | to_entries[] | select(.value[1] < $r.view) | .key][0]')
board goTo Virtual-0 "$half"; sleep 1.6
check "and from the card to the pair, whole" layout_shown

# 6. In Spread the row comes to the piece, and Spread stays open.
kad showCardLine; sleep 1
check "Spread keeps the row's pieces" is '.spread and .width == 3 * .view'
for place in 0 1 2; do
    piece=$(rail | jq --argjson n "$place" '. as $r | [.columns[] | .[0] >= $n * $r.view] | index(true)')
    board goTo Virtual-0 "$piece"; sleep .8
    check "Spread comes to entry $place" at "$place"
done
check "and stays open" context '.cardStage.presentation == "cardLine"'

# 7. Everything goes back.
test "$(probe releaseRuntime)" = true || true
sleep .8
check "released, there is no rail" test -z "$(rail)"
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.unloadEffect kwin4_effect_kadunce
if ((failures)); then echo "FAIL: card rail: $failures checks" >&2; exit 1; fi
echo 'PASS: the rail shows a row of cards, and brings each of them into use'
