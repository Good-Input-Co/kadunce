#!/usr/bin/env bash
# An open app is carried from the dock to a side of another.
set -uo pipefail
source "$(dirname "$0")/signin-placed-by.bash"
use Terminal
app=$(kad workspaceContext | jq -r 'first(.applications[] | select(.title == "Mail")) | .appId')
before=$(board boardState | jq -c '[.[] | {window, drawn, stack}]')
board carryApplication "$app" "$(id Mail)" >/dev/null
read -r x y < <(point Terminal .95 .5)
check "a side of an app is a place" is "$(kad aimPlacement "$x" "$y")" place; sleep .5
check "it is taken" is "$(kad placeApplication "$app" "$(id Mail)" "$x" "$y" drop-1)" true; sleep 1.5
echo "$before"; board boardState | jq -c '[.[] | {window, drawn, stack}]'
opens_with Mail
