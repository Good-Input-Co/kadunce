#!/usr/bin/env bash
# At sign-in, apps going back to workspaces that are not shown go quietly:
# none asks for attention, whatever Settings says about apps on another
# workspace, as nobody asked for them. Neither does one that raises itself
# once there, before anything is pressed.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
kwriteconfig6 --file kaduncerc --group Board --key Always "${SIGNIN_BOARDS:-true}"
mkdir -p "${XDG_DATA_HOME}/applications"
for app in Mail Chat Browser Terminal; do
    printf '[Desktop Entry]\nType=Application\nName=%s\nExec=true\n' "$app" >"${XDG_DATA_HOME}/applications/$app.desktop"
done
kbuildsycoca6 >/dev/null 2>&1
vdm() { qdbus6 org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager."$@"; }
vdm createDesktop 1 Two >/dev/null; vdm createDesktop 2 Three >/dev/null; sleep .4
read -r two three < <(qdbus6 --literal org.kde.KWin /VirtualDesktopManager org.freedesktop.DBus.Properties.Get org.kde.KWin.VirtualDesktopManager desktops \
    | grep -oE '[0-9a-f]{8}-[0-9a-f-]{27}' | sed 1d | head -2 | tr '\n' ' ')
remembered Mail Virtual-0 card '' active
stood_on=$two remembered Chat Virtual-0 card ''
stood_on=$two remembered Browser Virtual-1 card ''
stood_on=$three remembered Terminal Virtual-0 card ''
sign_in
policy() { kwriteconfig6 --file kwinrc --group Windows --key ActivationDesktopPolicy "$1"; probe reloadEdgeOptions >/dev/null; sleep .3; }
policy "${SIGNIN_POLICY:-DoNothing}"
asking() { probe windowFacts | jq -r '[.[] | select(.attention) | .caption] | join(" ")'; }
fact() { probe windowFacts | jq -r --arg title "$1" "first(.[] | select(.caption | startswith(\$title))) | $2"; }
asked=
look() { asked+=$(asking); }
for app in Terminal Chat Browser Mail; do comes_back "$app" "$app"; look; done
for _ in {1..14}; do sleep .25; look; done
echo "facts $(probe windowFacts | jq -c '[.[] | [.caption, .output, .desktops, .active, .attention]]')"
check "the Chat is back on its workspace" is "$(fact Chat '.desktops | join(",")')" "$two"
check "the Browser too" is "$(fact Browser '.desktops | join(",")')" "$two"
check "the Terminal too" is "$(fact Terminal '.desktops | join(",")')" "$three"
check "none asked for attention on the way ($asked)" test -z "$asked"
for app in Chat Browser Terminal; do probe activateWindowId "$(fact "$app" .id)" >/dev/null; sleep .3; done; sleep .3
check "raising themselves, none asks for attention ($(asking))" test -z "$(asking)"
# Where apps come here, one on a workspace not entered yet comes.
[[ -n ${SIGNIN_POLICY:-} ]] || check "nor has the keys" is "$(probe windowFacts | jq -r 'first(.[] | select(.active) | .caption) // "none"' | cut -c1-4)" Mail
finish "apps go back to their workspaces quietly"
