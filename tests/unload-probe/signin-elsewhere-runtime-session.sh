#!/usr/bin/env bash
# Every app that comes back belongs to another workspace, and none was in use:
# the glass clears on the workspace shown as they settle, not at its longest.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
kwriteconfig6 --file kaduncerc --group Board --key Always true
vdm() { qdbus6 org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager."$@"; }
vdm createDesktop 1 Two >/dev/null; sleep .4
two=$(qdbus6 --literal org.kde.KWin /VirtualDesktopManager org.freedesktop.DBus.Properties.Get org.kde.KWin.VirtualDesktopManager desktops \
    | grep -oE '[0-9a-f]{8}-[0-9a-f-]{27}' | sed -n 2p)
stood_on=$two remembered Chat Virtual-0 card ''
stood_on=$two remembered Browser Virtual-1 card ''
sign_in
point_at Virtual-1
for app in Chat Browser; do comes_back "$app" "$app"; done
sleep 4
log="${XDG_RUNTIME_DIR%/runtime}/session.log"
check "the workspace shown is still the first" is "$(vdm current)" "$desktop"
check "both are on the second" is "$(probe windowFacts | jq -r '[.[] | select(.caption | test("^(Chat|Browser)")) | .desktops | join(",")] | unique | join(" ")')" "$two"
check "the glass has cleared for it" grep -q "clears the sign-in glass: the reopened apps are on other workspaces" "$log"
check "none has two owners" one_owner
finish "the glass clears when every app belongs to another workspace"
