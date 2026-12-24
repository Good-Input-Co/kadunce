#!/usr/bin/env bash
# At sign-in every app opens on the first workspace. Each goes back to the
# workspace and display it stood on, and the workspace in use is shown.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
kwriteconfig6 --file kaduncerc --group Board --key Always "${SIGNIN_BOARDS:-true}"
# Only an app that can be started again is recorded.
mkdir -p "${XDG_DATA_HOME}/applications"
for app in Mail Chat Browser Terminal; do
    printf '[Desktop Entry]\nType=Application\nName=%s\nExec=true\n' "$app" >"${XDG_DATA_HOME}/applications/$app.desktop"
done
kbuildsycoca6 >/dev/null 2>&1
vdm() { qdbus6 org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager."$@"; }
vdm createDesktop 1 Two >/dev/null; vdm createDesktop 2 Three >/dev/null; sleep .4
read -r two three < <(qdbus6 --literal org.kde.KWin /VirtualDesktopManager org.freedesktop.DBus.Properties.Get org.kde.KWin.VirtualDesktopManager desktops \
    | grep -oE '[0-9a-f]{8}-[0-9a-f-]{27}' | sed 1d | head -2 | tr '\n' ' ')
remembered Mail Virtual-1 card ''
stood_on=$two remembered Chat Virtual-0 card '' active
stood_on=$two remembered Browser Virtual-1 card ''
stood_on=$three remembered Terminal Virtual-0 card ''
sign_in
point_at Virtual-1
for app in Terminal Mail Chat Browser; do comes_back "$app" "$app"; done
sleep 3.5
of() { probe windowFacts | jq -r --arg title "$1" 'first(.[] | select(.caption | startswith($title))) | "\(.output) \(.desktops | join(","))"'; }
echo "facts $(probe windowFacts | jq -c .)"
check "the workspace in use is shown" is "$(vdm current)" "$two"
check "the Chat is on it" is "$(of Chat)" "Virtual-0 $two"
check "and the Browser, on its display" is "$(of Browser)" "Virtual-1 $two"
check "the Mail is on the first" is "$(of Mail)" "Virtual-1 $desktop"
check "the Terminal is on the third" is "$(of Terminal)" "Virtual-0 $three"
for at in "$three" "$desktop" "$two"; do
    qdbus6 org.kde.KWin /VirtualDesktopManager org.freedesktop.DBus.Properties.Set org.kde.KWin.VirtualDesktopManager current "$at" >/dev/null; sleep 1.2
    report "on $at"
    check "every window there is held where it stands" held_where_they_stand
done
check "none has two owners" one_owner
# And the record this session leaves names them all, each on its own.
probe activateWindowId "$(probe windowFacts | jq -r 'first(.[] | select(.caption | startswith("Chat"))) | .id')" >/dev/null; sleep .6
qdbus6 org.kde.KWin /Session org.kde.KWin.Session.setState 1 >/dev/null; sleep .6
left() { jq -r '[.current.windows[] | "\(.app) \(.output) \(.desktop) \(.active // false)"] | sort | join("\n")' "${XDG_DATA_HOME}/kadunce/workspace-memory.json"; }
echo "left $(left | tr '\n' ';')"
check "the record holds every workspace" is "$(left)" "$(printf '%s\n' "Browser Virtual-1 $two false" "Chat Virtual-0 $two true" "Mail Virtual-1 $desktop false" "Terminal Virtual-0 $three false" | sort)"
finish "every app is back on its workspace"
