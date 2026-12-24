#!/usr/bin/env bash
# Plasma's own list of the applications it opens again, where ksmserverrc
# counts none: the glass waits for each of them, past the usual quiet, but not
# for one Plasma takes as started, nor past its limit for one that never opens.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
kwriteconfig6 --file kaduncerc --group Board --key Always true
mkdir -p "${XDG_DATA_HOME}/applications" "${XDG_CONFIG_HOME}/autostart" "${XDG_STATE_HOME}"
never=${KADUNCE_NEVER_OPENS:-}
for app in Mail Chat Notes Never; do
    printf '[Desktop Entry]\nType=Application\nName=%s\nExec=true\n' "$app" >"${XDG_DATA_HOME}/applications/$app.desktop"
done
# Started out of sight with the session, under the name of the application.
cp "${XDG_DATA_HOME}/applications/Notes.desktop" "${XDG_CONFIG_HOME}/autostart/Notes.desktop"
kbuildsycoca6 >/dev/null 2>&1
printf '[General]\nloginMode=restorePreviousLogout\n[Session: saved at previous logout]\ncount=0\n' >"${XDG_CONFIG_HOME}/ksmserverrc"
apps=(Mail Chat Notes)
if [[ -n $never ]]; then apps+=(Never); fi
for i in "${!apps[@]}"; do printf '[%s]\nappId=%s.desktop\n' "$i" "${apps[i]}"; done >"${XDG_STATE_HOME}/plasmasessionrestorestaterc"
log="${XDG_RUNTIME_DIR%/runtime}/session.log"
cleared() { grep -q "clears the sign-in glass" "$log"; }
not_cleared() { ! cleared; }
remembered Mail Virtual-0 pane left active
remembered Chat Virtual-0 pane right
remembered Notes Virtual-0 card ''
if [[ -n $never ]]; then remembered Never Virtual-0 card ''; fi
sign_in
point_at Virtual-1
comes_back Mail Mail
sleep 2.6
check "the glass waits for the one still to come" not_cleared
comes_back Chat Chat
if [[ -n $never ]]; then
    sleep 2.2
    check "and for one that has not opened" not_cleared
    sleep 6
else
    sleep 2.6
fi
check "it has cleared" cleared
check "both are home" is "$(on Mail) $(on Chat)" "Virtual-0 Virtual-0"
check "none has two owners" one_owner
finish "the glass waits for what Plasma opens again, and no longer"
