#!/usr/bin/env bash
# A Board three views along at sign-out: the same windows stand in each view,
# and the view that was left is the one shown.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
kwriteconfig6 --file kaduncerc --group Board --key Always true
place() { jq -nc --arg app "$1" '{app: $app, title: $app, minWidth: 240, minHeight: 160}'; }
kwriteconfig6 --file kaduncerc --group BoardSaved --key "Virtual-1@$desktop" \
    "$(for app in Mail Browser Notes Music Chat Files; do place "$app"; done | jq -sc '{root: {axis: "across", children: ., weights: map(1)}, extent: 3840, view: 1280, runs: [2, 2, 2]}')"
for app in Mail Browser Notes Music Chat; do remembered "$app" Virtual-1 pane left; done
remembered Files Virtual-1 pane right active
sign_in
point_at Virtual-0
for app in Files Music Mail Chat Notes Browser; do comes_back "$app" "$app"; done
sleep 4
shown() { board boardState | jq -r --argjson names "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" \
    '[.[] | select(.output == "Virtual-1")] | sort_by(.drawn[0]) | map($names[.id] + "@" + (.drawn[0] | floor | tostring)) | join(" ")'; }
echo "stands $(shown)"
check "the order is the one that was left" is "$(shown | sed -E 's/@[-0-9]+//g')" "Mail Browser Notes Music Chat Files"
check "the last view is the one shown" is "$(kad workspaceContext | jq -r '.focus.title')" Files
check "none has two owners" one_owner
finish "a long Board is as it was left"
