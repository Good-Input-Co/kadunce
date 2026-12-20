#!/usr/bin/env bash
# CARD-LIFECYCLE.md §10 with §2: closing the Active card returns Spread, which
# draws a sleeping card dimmed; that card closed while Spread draws it, as
# from the dock's sheet, leaves Spread and KWin standing. KWin frees a closed
# sleeping window at once, with no closing animation to wait for.
#
# Needs the tablet fixture: only a display that can own cards holds cards.
set -euo pipefail
trap 'echo "FAIL: closing sleeper runtime $LINENO" >&2' ERR
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]]
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
# A failed bus call prints nothing, so KWin is asked whether it still runs.
alive() { qdbus6 org.kde.KWin /KWin org.kde.KWin.currentDesktop >/dev/null; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client hideMain
client titledCompanion "Sleeper" 900 600
sleep .8
client titledCompanion "Awake" 900 600
sleep .8
sleeper=$(probe windowIdByCaption "Sleeper")
awake=$(probe windowIdByCaption "Awake")
[[ -n $sleeper && -n $awake ]]
test "$(probe minimizeWindow "$sleeper" true)" = true
sleep .6
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep 1
kad workspaceContext | jq -e --arg id "$awake" '.cardStage.selectedCardId == $id and .cardStage.presentation == "active"'

# The Active card closes, and Spread returns with the sleeping card drawn.
client closeCompanion "Awake"
sleep .5
kad workspaceContext | jq -e --arg id "$sleeper" '.cardStage.selectedCardId == $id and .cardStage.presentation == "cardLine"'
# The sleeping card closes while Spread draws it.
client closeCompanion "Sleeper"
sleep 1
alive
test -z "$(probe windowIdByCaption "Sleeper")"
kad workspaceContext | jq -e '.cardStage.presentation == "cardLine" and .cardStage.spreadEmpty == true'
echo 'PASS: a sleeping card closed while Spread draws it leaves Spread empty and KWin running'

# Again with Spread long open, nothing else closing.
client titledCompanion "Sleeper" 900 600
sleep .8
sleeper=$(probe windowIdByCaption "Sleeper")
[[ -n $sleeper ]]
test "$(probe minimizeWindow "$sleeper" true)" = true
sleep .6
kad showCardLine
sleep .8
kad workspaceContext | jq -e --arg id "$sleeper" '.cardStage.selectedCardId == $id and .cardStage.presentation == "cardLine"'
client closeCompanion "Sleeper"
sleep 1
alive
test -z "$(probe windowIdByCaption "Sleeper")"
kad workspaceContext | jq -e '.cardStage.spreadEmpty == true'
echo 'PASS: a sleeping card closed in a standing Spread leaves it, and KWin running'
