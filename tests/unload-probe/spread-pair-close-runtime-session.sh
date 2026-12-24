#!/usr/bin/env bash
# CARD-LIFECYCLE.md §4 and §5 on the display that can own cards: a Single pair
# stands in Spread as one entry, and when one of its windows closes there the
# layout ends, as a layout down to one pane does anywhere. The window left is
# then a lone card, and opened it fills the Active card's place, not its old
# half.
#
# Needs the tablet fixture: only a display that can own cards holds cards.
set -euo pipefail
trap 'echo "FAIL: spread pair close $LINENO" >&2' ERR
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
partner=$(probe windowIdByCaption "Partner")
probe pointer 500 350
kad showCardLine
sleep .4
kad showActive
sleep .6
# The Active card's place, as a lone card stands in it.
active=$(kad workspaceContext | jq -r '.cardStage.selectedCardId')
place=$(probe windowGeometry "$active" | jq -c .)
echo "the Active card's place: $place"
test "$(kad toggleBentoOnOutput Virtual-0)" = true
sleep .8
kad outputStageState | rg '^Virtual-0\|tablet\|.*\|2$'
survivor=$(kad workspaceContext | jq -r --arg p "$partner" \
    'first(.applications[] | select(.output == "Virtual-0" and .windowId != $p)) | .windowId')
test -n "$survivor" && test "$survivor" != "$partner"
echo 'PASS: the tablet presents a two-pane layout'
kad showCardLine
sleep .9
kad workspaceContext | jq -e --arg s "$survivor" --arg p "$partner" \
    '[.applications[] | select(.windowId == $s or .windowId == $p) | .entry] | length == 2 and .[0] == .[1] and .[0] != null'
echo 'PASS: in Spread the pair is one entry'
client closeCompanion "Partner"
sleep 1.2
kad workspaceContext | jq -e '.cardStage.presentation == "cardLine"'
kad workspaceContext | jq -e '[.displayContext.displays[] | select(.name == "Virtual-0" and .bentoActive)] | length == 0'
kad workspaceContext | jq -e --arg s "$survivor" 'first(.applications[] | select(.windowId == $s)) | .hasCard and .stackSize == 1'
echo 'PASS: a window of the pair closed in Spread ends the layout, and the other is a lone card'
# Opened from Spread, as Enter or a tap on it opens the entry chosen.
kad workspaceContext | jq -e --arg s "$survivor" '.cardStage.selectedCardId == $s'
kad showActive
sleep 1.2
echo "state opened $(kad workspaceContext | jq -c '{p: .cardStage.presentation, sel: .cardStage.selectedCardId}')"
kad workspaceContext | jq -e --arg s "$survivor" '.cardStage.presentation == "active" and .cardStage.selectedCardId == $s'
kad workspaceContext | jq -e '[.displayContext.displays[] | select(.name == "Virtual-0" and .bentoActive)] | length == 0'
echo "the window left: $(probe windowGeometry "$survivor" | jq -c .)"
test "$(probe windowGeometry "$survivor" | jq -c .)" = "$place"
echo 'PASS: opened, the window left fills the Active card'"'"'s place, not its old half'
# A pane pulled down out of a Single pair parts it, as one carried out does:
# two entries, no layout, and the pane left stands at the Active card's size.
client colouredCompanion "Pulled" "3a7ac0" 700 500
sleep .8
pulled=$(probe windowIdByCaption "Pulled")
kad showActive
sleep .6
test "$(kad toggleBentoOnOutput Virtual-0)" = true
sleep .8
kad showCardLine
sleep .9
kad workspaceContext | jq -e --arg s "$survivor" --arg p "$pulled" \
    '[.applications[] | select(.windowId == $s or .windowId == $p) | .entry] | length == 2 and .[0] == .[1] and .[0] != null'
read -r px py < <(kad workspaceContext | jq -r --arg p "$pulled" 'first(.applications[] | select(.windowId == $p)) | .spreadRect
    | "\(.x + .width / 2 | floor) \(.y + .height / 2 | floor)"')
probe down 91 "$px" "$py"
for step in 1 2 3 4 5 6 7 8; do probe motion 91 "$px" "$((py + step * 30))"; sleep .04; done
probe up 91
sleep 1.5
echo "state pulled $(kad workspaceContext | jq -c --arg s "$survivor" --arg p "$pulled" '[.applications[] | select(.windowId == $s or .windowId == $p) | {title, entry, stackSize, spreadRect}]')"
kad workspaceContext | jq -e --arg s "$survivor" --arg p "$pulled" \
    '[.applications[] | select(.windowId == $s or .windowId == $p) | .entry] | length == 2 and .[0] != .[1]'
kad workspaceContext | jq -e '[.displayContext.displays[] | select(.name == "Virtual-0" and .bentoActive)] | length == 0'
test "$(probe windowGeometry "$survivor" | jq -c .)" = "$place"
echo 'PASS: a pane pulled down out of a pair parts it; the other stands at the Active card'"'"'s place'
