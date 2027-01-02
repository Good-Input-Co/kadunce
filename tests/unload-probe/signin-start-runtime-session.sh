#!/usr/bin/env bash
# The first sign-in after Shuffle is set up: the apps left open come back, one
# used last among them, and Shuffle's start page opens by itself. The start
# page is the one in sight and in use, whichever comes first, until the person
# presses something other than it. SIGNIN_BOARDS=false runs it with cards in
# place of Boards, and a key pressed before the start page is there.
# SIGNIN_START says when the start page comes, and SIGNIN_NEW=true runs it with
# nothing remembered, as where Kadunce never ran before.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
kwriteconfig6 --file kaduncerc --group Board --key Always "${SIGNIN_BOARDS:-true}"
mkdir -p "${XDG_DATA_HOME}/applications" "${XDG_STATE_HOME}"
for app in Terminal Greeter Mail; do
    printf '[Desktop Entry]\nType=Application\nName=%s\nExec=true\n' "$app" >"${XDG_DATA_HOME}/applications/$app.desktop"
done
kbuildsycoca6 >/dev/null 2>&1
printf '[General]\nloginMode=restorePreviousLogout\n[Session: saved at previous logout]\ncount=0\n' >"${XDG_CONFIG_HOME}/ksmserverrc"
printf '[0]\nappId=Terminal.desktop\n[1]\nappId=Greeter.desktop\n' >"${XDG_STATE_HOME}/plasmasessionrestorestaterc"
if [[ ${SIGNIN_NEW:-false} == false ]]; then
    remembered Terminal Virtual-0 card '' active
    remembered Greeter Virtual-0 card ''
fi
sign_in
point_at Virtual-0
start_page() { comes_back co.goodinput.Shuffle.Start Start; }
in_use() { kad workspaceContext | jq -r '.focus.windowId as $id | first(.applications[] | select(.windowId == $id)) | .title'; }
# How much of a window is on the display, in parts of a hundred. A Board says
# where it draws each, as those waiting out of view keep their own frames.
in_sight() {
    jq -nr --arg title "$1" --argjson all "$(kad workspaceContext)" --argjson board "$(board boardState 2>/dev/null || echo '[]')" '
        ($all.displayContext.displays[] | select(.name == "Virtual-0") | .geometry) as $d
        | first($all.applications[] | select(.title == $title)) as $w
        | (first($board[]? | select(.id == $w.windowId) | .drawn) // ($w.corners.frame | [splits("[ ,x]")] | map(tonumber)))
        | ([.[0] + .[2], $d.x + $d.width] | min) - ([.[0], $d.x] | max) | . * 100 / $d.width | floor | if . < 0 then 0 else . end'
}
case ${SIGNIN_START:-between} in
    first) start_page; comes_back Terminal Terminal; sleep 1; comes_back Greeter Greeter ;;
    between)
        comes_back Terminal Terminal
        if [[ ${SIGNIN_BOARDS:-true} == false ]]; then probe key 30 0 >/dev/null; sleep .2; fi
        start_page; sleep 1; probe key 30 0 >/dev/null; comes_back Greeter Greeter ;;
esac
sleep 3
report settled
echo "start page $(in_sight Start)% of the display's width in sight"
check "the start page is in use" is "$(in_use)" Start
check "and in sight" test "$(in_sight Start)" -ge 40
check "the Terminal is back" is "$(on Terminal)" Virtual-0
check "the Greeter too" is "$(on Greeter)" Virtual-0
# From there an app the person opens shows as any does.
probe key 30 0 >/dev/null; sleep .3
comes_back Mail Mail; sleep 1.5
check "an app opened after that is the one in use" is "$(in_use)" Mail
check "every window is held where it stands" held_where_they_stand
check "none has two owners" one_owner
finish "the start page is in front at the first sign-in"
