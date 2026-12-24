#!/usr/bin/env bash
# CARD-LIFECYCLE.md §4, at sign-in: KWin opens every app the session restarts
# on one display, whichever they stood on. Each goes back to its own display,
# into its Board's saved place there, two windows of one app to two displays
# and a Stack together, whichever comes first.
#
# Opens them all on Virtual-1, or on the display named in SIGNIN_OPENS_ON.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
opens_on=${SIGNIN_OPENS_ON:-Virtual-1}
kwriteconfig6 --file kaduncerc --group Board --key Always true
place() { jq -nc --arg app "$1" '{app: $app, title: $app, minWidth: 240, minHeight: 160}'; }
row() { printf '%s\n' "$@" | jq -sc '{root: {axis: "across", children: ., weights: map(1)}, extent: 1280, view: 1280, runs: [length]}'; }
kwriteconfig6 --file kaduncerc --group BoardSaved --key "Virtual-0@$desktop" "$(row "$(place Chat)" "$(place Terminal)")"
kwriteconfig6 --file kaduncerc --group BoardSaved --key "Virtual-1@$desktop" \
    "$(row "$(place Mail)" "$(place Terminal)" | jq -c '.stacks = [[{app: "Mail", title: "Mail", window: ""}, {app: "Browser", title: "Browser", window: ""}]]')"
remembered Mail Virtual-1 pane left
remembered Terminal Virtual-1 pane right
remembered Browser Virtual-1 card ''
remembered Terminal Virtual-0 pane right
remembered Chat Virtual-0 pane left active
sign_in
point_at "$opens_on"
for app in Terminal Chat Browser Mail Terminal; do comes_back "$app" "$app"; done
sleep 3.5
report settled
check "the Chat is on its own display" is "$(on Chat)" Virtual-0
check "the Mail is on its own display" is "$(on Mail)" Virtual-1
check "the Browser is on its own display" is "$(on Browser)" Virtual-1
check "the two Terminals are on the two displays they had" is "$(of_app Terminal)" "Virtual-0 Virtual-1"
check "the one in use at sign-out is in use" is "$(kad workspaceContext | jq -r '.focus.title')" Chat
stands() { board boardState | jq -r --arg at "$1" --argjson names "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" \
    '[.[] | select(.output == $at and (.behind | not))] | sort_by(.drawn[0]) | map($names[.id]) | join(" ")'; }
echo "Virtual-0: $(stands Virtual-0); Virtual-1: $(stands Virtual-1)"
check "each stands in its saved place on one" is "$(stands Virtual-0)" "Chat Terminal"
check "and on the other" is "$(stands Virtual-1)" "Mail Terminal"
check "the Stack is one again" is "$(board boardState | jq '[.[] | select(.stack == 2 and (.behind | not))] | length')" 1
check "every window is held where it stands" held_where_they_stand
check "none has two owners" one_owner
finish "every window the session reopened is back on its display and in its place"
