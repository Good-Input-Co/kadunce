#!/usr/bin/env bash
# CARD-LIFECYCLE.md §5 on the display that can own cards: a card lifted in
# Spread and carried aside lets the row close up, so its neighbour comes to the
# centre; dropped on the right third of that centred card, the two pair, the
# carried card on the right.
#
# Needs the tablet fixture: only a display that can own cards holds cards.
set -euo pipefail
trap 'echo "FAIL: spread pair drop $LINENO" >&2' ERR
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]]
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
kwriteconfig6 --file kaduncerc --group Spread --key PairsAsOne true
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
client colouredCompanion "Partner" "c03a3a" 700 500
sleep .8
client colouredCompanion "Carried" "2e8b57" 700 500
sleep .8
carried=$(probe windowIdByCaption "Carried")
probe pointer 500 350
kad showCardLine
sleep .9
kad workspaceContext | jq -e --arg c "$carried" '.cardStage.presentation == "cardLine" and .cardStage.selectedCardId == $c'
read -r cx cy cw < <(kad workspaceContext | jq -r 'first(.applications[] | select(.selected and .spreadRect)) | .spreadRect
    | "\(.x + .width / 2 | floor) \(.y + .height / 2 | floor) \(.width | floor)"')
middle=$(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-0") | .geometry | .x + .width / 2 | floor')
# Carried left by less than half a card: the row closes up under the hand
# and a neighbour stands across the display's middle.
travel=$((cw * 2 / 5))
echo "centred card at $cx,$cy; the display's middle $middle"
echo 'PASS: Spread opens with the carried card centred'
# Held still past the hold, then carried left: the row closes up behind it.
probe down 81 "$cx" "$cy"
sleep .45
for step in 1 2 3 4 5 6 7 8 9 10; do probe motion 81 "$((cx - travel * step / 10))" "$((cy + 20))"; sleep .04; done
sleep 1.5
echo "state carried $(kad workspaceContext | jq -c '[.applications[] | {title, windowId, spreadRect}]') $(kad nativeCarryState | jq -c '{aim: .carryAim, line: .lineRect}' 2>/dev/null)"
# The card standing across the display's middle.
centred=$(kad workspaceContext | jq -r --arg c "$carried" --argjson m "$middle" \
    'first(.applications[] | select(.windowId != $c and .spreadRect and .spreadRect.x <= $m and .spreadRect.x + .spreadRect.width >= $m)) | .windowId')
read -r nx ny nw < <(kad workspaceContext | jq -r --arg n "$centred" 'first(.applications[] | select(.windowId == $n)) | .spreadRect
    | "\(.x | floor) \(.y + .height / 2 | floor) \(.width | floor)"')
test -n "$centred" && test "$centred" != "$carried"
echo "the centred card is $centred at x $nx, width $nw"
echo 'PASS: carried aside, the row closes up and a neighbour is centred'
# Its right third, wholly on screen.
tx=$((nx + nw * 5 / 6))
# Straight onto it: over a side third of the centred card the row holds still.
probe motion 81 "$tx" "$((cy + 20))"
sleep 1
# The card gives that third: its room is whole, on that side.
kad workspaceContext | jq -e --arg n "$centred" 'first(.applications[] | select(.windowId == $n)) | .spreadRoom == 1'
echo 'PASS: the card under the hand makes room at its right'
# Off to its left third, the room goes with the hand.
probe motion 81 "$((nx + nw / 6))" "$((cy + 20))"
sleep 1
kad workspaceContext | jq -e --arg n "$centred" 'first(.applications[] | select(.windowId == $n)) | .spreadRoom == -1'
echo 'PASS: moved to its left third, it makes room there'
# Between it and the next card, no card is narrowed and the row's room shows.
# A row sliding past stands closed up; slowed or stopped, it parts.
probe motion 81 "$((nx + nw + 8))" "$((cy + 20))"
for _ in {1..20}; do
    sleep .25
    kad nativeCarryState | jq -e '(.gapRect.width // 0) > 0' >/dev/null && break
done
sleep .3
echo "between $(kad nativeCarryState | jq -c '{aim: .carryAim, gap: .gapRect}') $(kad workspaceContext | jq -c '[.applications[] | {title, spreadRect, spreadRoom}]')"
kad workspaceContext | jq -e '[.applications[] | select(.spreadRoom)] | length == 0'
kad nativeCarryState | jq -e --argjson x "$((nx + nw + 8))" '.gapRect | .width > 0 and .x < $x and .x + .width > $x'
echo 'PASS: between cards none is narrowed, and the row holds the room'
# Leaned the other way, the row brings the card back across the middle.
mid=$((nx + nw / 2))
for _ in {1..60}; do
    probe motion 81 "$((nx - 40))" "$((cy + 20))"; sleep .08
    kad workspaceContext | jq -e --arg n "$centred" --argjson m "$mid" 'first(.applications[] | select(.windowId == $n)) | .spreadRect
        | . != null and .x + .width / 2 > $m - 160 and .x + .width / 2 < $m + 160' >/dev/null && break
done
probe motion 81 "$mid" "$((cy + 20))"
sleep .6
# The row may still be coming to rest: the third is read once it stands still.
nx=""
for _ in {1..12}; do
    now=$(kad workspaceContext | jq -r --arg n "$centred" 'first(.applications[] | select(.windowId == $n)) | .spreadRect.x | floor')
    [[ $now == "$nx" ]] && break
    nx=$now
    sleep .25
done
echo "at rest at $nx"
tx=$((nx + nw * 5 / 6))
probe motion 81 "$tx" "$((cy + 20))"
sleep 1
echo "state over $(kad workspaceContext | jq -c --arg n "$centred" 'first(.applications[] | select(.windowId == $n)) | .spreadRect')"
probe up 81
sleep 1.5
kad workspaceContext | jq -e '[.displayContext.displays[] | select(.name == "Virtual-0" and .bentoActive)] | length == 1'
echo "panes: $(probe windowGeometry "$centred" | jq -c .) $(probe windowGeometry "$carried" | jq -c .)"
test "$(probe windowGeometry "$carried" | jq '.x | floor')" -gt "$(probe windowGeometry "$centred" | jq '.x | floor')"
test "$(probe windowGeometry "$carried" | jq '.width | floor')" -lt "$(probe windowGeometry "$centred" | jq '.width | floor')"
echo 'PASS: dropped on the centred card'"'"'s right third, the two pair, the carried card on the right in a third'
