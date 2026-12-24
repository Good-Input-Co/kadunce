#!/usr/bin/env bash
# signin-displays-runtime with cards in place of Boards: a pair on each
# display comes back as that display's pair, all having opened on one.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
remembered Mail Virtual-1 pane left
remembered Terminal Virtual-1 pane right
remembered Terminal Virtual-0 pane right
remembered Chat Virtual-0 pane left active
sign_in
point_at Virtual-1
for app in Terminal Chat Mail Terminal; do comes_back "$app" "$app"; done
sleep 4
report settled
check "the Chat is on its own display" is "$(on Chat)" Virtual-0
check "the Mail is on its own display" is "$(on Mail)" Virtual-1
check "the two Terminals are on the two displays they had" is "$(of_app Terminal)" "Virtual-0 Virtual-1"
pair() { kad workspaceContext | jq -r --arg at "$1" '[.applications[] | select(.output == $at and .pane)] | length'; }
check "one display has its pair" is "$(pair Virtual-0)" 2
check "and the other has its own" is "$(pair Virtual-1)" 2
check "every window is held where it stands" held_where_they_stand
check "none has two owners" one_owner
finish "both pairs are back, each on its own display"
