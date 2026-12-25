#!/usr/bin/env bash
# An application removed since the last sign-out: the glass does not wait for
# it, and the ones beside it take its room.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
kwriteconfig6 --file kaduncerc --group Board --key Always true
mkdir -p "${XDG_DATA_HOME}/applications"
for app in Mail Chat; do
    printf '[Desktop Entry]\nType=Application\nName=%s\nExec=true\n' "$app" >"${XDG_DATA_HOME}/applications/$app.desktop"
done
kbuildsycoca6 >/dev/null 2>&1
# KDE's own list, which says that the session reopens its applications.
printf '[General]\nloginMode=restorePreviousLogout\n[Session: saved at previous logout]\ncount=3\n' >"${XDG_CONFIG_HOME}/ksmserverrc"
place() { jq -nc --arg app "$1" '{app: $app, title: $app, minWidth: 240, minHeight: 160}'; }
kwriteconfig6 --file kaduncerc --group BoardSaved --key "Virtual-0@$desktop" \
    "$(for app in Mail Gone Chat; do place "$app"; done | jq -sc '{root: {axis: "across", children: ., weights: map(1)}, extent: 1280, view: 1280, runs: [3]}')"
remembered Mail Virtual-0 pane left active
remembered Gone Virtual-0 pane left
remembered Chat Virtual-0 pane right
sign_in
point_at Virtual-1
for app in Chat Mail; do comes_back "$app" "$app"; done
sleep 3.2
check "the glass has cleared" grep -q "clears the sign-in glass: the reopened apps have settled" "${XDG_RUNTIME_DIR%/runtime}/session.log"
echo "stands $(board boardState | jq -c '[.[] | .drawn]')"
check "the two fill the view between them" is "$(board boardState | jq '[.[] | select(.output == "Virtual-0") | .drawn[2]] | add > 1200')" true
check "both are home" is "$(on Mail) $(on Chat)" "Virtual-0 Virtual-0"
check "none has two owners" one_owner
finish "an app that was removed holds nothing up"
