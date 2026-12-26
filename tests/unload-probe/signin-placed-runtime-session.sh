#!/usr/bin/env bash
# Signed in with the lid shut, the device's own apps wait on the monitor and go
# home when it opens, however late. One the person has moved, carried or traded
# places since stays where they put it. SIGNIN_BOARDS=false runs it with cards.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
boards=${SIGNIN_BOARDS:-true}
kwriteconfig6 --file kaduncerc --group Board --key Always "$boards"
kscreen-doctor output.Virtual-0.disable >/dev/null 2>&1; sleep .5
for app in Chat Terminal Mail; do remembered "$app" Virtual-0 card ''; done
remembered Browser Virtual-1 card '' active
sign_in
point_at Virtual-1
for app in Chat Terminal Mail Browser; do comes_back "$app" "$app"; done
sleep 4
all() { echo "$(on Chat) $(on Terminal) $(on Mail) $(on Browser)"; }
check "with the lid shut all are on the monitor" is "$(all)" "Virtual-1 Virtual-1 Virtual-1 Virtual-1"
use() { probe activateWindowId "$(probe windowIdByCaption "$1")" >/dev/null; sleep 1; }
use Mail
mail=$(probe windowIdByCaption Mail)
probe serverDecorate "$mail" >/dev/null; sleep .8
read -r x y < <(probe titleBarOf "$mail" | jq -r '"\(.x | floor) \(.y | floor)"')
probe pointer "$x" "$y" >/dev/null; sleep .2
probe contactButton true >/dev/null; sleep .15
for step in 1 2 3 4; do probe contactMotion $((x + step * 10)) $((y + step * 40)) >/dev/null; sleep .1; done
probe contactButton false >/dev/null; sleep 1.5
if [[ $boards == true ]]; then use Terminal; probe keyHeld 106 1 125 42 >/dev/null; sleep 1.2; moved=Virtual-1; else moved=Virtual-0; fi
report placed
check "placed, all are on the monitor" is "$(all)" "Virtual-1 Virtual-1 Virtual-1 Virtual-1"
use Browser; use Chat; use Browser
kscreen-doctor output.Virtual-0.enable >/dev/null 2>&1; sleep 4
report "lid open"
check "the one only used goes home" is "$(on Chat)" Virtual-0
check "the one carried stays" is "$(on Mail)" Virtual-1
check "the one that traded places stays" is "$(on Terminal)" "$moved"
check "the monitor's own stays" is "$(on Browser)" Virtual-1
check "none has two owners" one_owner
finish "an app placed since sign-in stays as the lid opens"
