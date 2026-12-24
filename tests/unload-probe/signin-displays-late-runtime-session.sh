#!/usr/bin/env bash
# CARD-LIFECYCLE.md §8, at sign-in with the monitor not there: its apps wait on
# the display that is, none lost. When it wakes, they go to it and only they
# do. SIGNIN_BOARDS=false runs it with cards in place of Boards.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
kwriteconfig6 --file kaduncerc --group Board --key Always "${SIGNIN_BOARDS:-true}"
kscreen-doctor output.Virtual-1.disable >/dev/null 2>&1
sleep .5
remembered Mail Virtual-1 card ''
remembered Terminal Virtual-1 card ''
remembered Terminal Virtual-0 card ''
remembered Chat Virtual-0 card '' active
sign_in
point_at Virtual-0
for app in Mail Terminal Chat Terminal; do comes_back "$app" "$app"; done
sleep 3
report without
check "with no monitor every app is on the display there is" is "$(of_app '')" "Virtual-0 Virtual-0 Virtual-0 Virtual-0"
check "and every one is held there" held_where_they_stand
check "the one in use at sign-out is in use" is "$(kad workspaceContext | jq -r '.focus.title')" Chat
kscreen-doctor output.Virtual-1.enable >/dev/null 2>&1
sleep 4
report woke
check "the monitor awake, the Mail goes to it" is "$(on Mail)" Virtual-1
check "one Terminal does and one stays" is "$(of_app Terminal)" "Virtual-0 Virtual-1"
check "the Chat stays" is "$(on Chat)" Virtual-0
check "and is still the one in use" is "$(kad workspaceContext | jq -r '.focus.title')" Chat
check "every window is held where it stands" held_where_they_stand
check "none has two owners" one_owner
finish "a monitor that wakes late takes its own apps and no others"
