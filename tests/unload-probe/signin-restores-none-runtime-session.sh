#!/usr/bin/env bash
# Plasma's own list names only an application removed since: once the splash
# has gone, the glass does not wait for a first one that never comes.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
mkdir -p "${XDG_STATE_HOME}"
printf '[General]\nloginMode=restorePreviousLogout\n[Session: saved at previous logout]\ncount=0\n' >"${XDG_CONFIG_HOME}/ksmserverrc"
printf '[0]\nappId=Gone.desktop\n' >"${XDG_STATE_HOME}/plasmasessionrestorestaterc"
remembered Gone Virtual-0 card '' active
sign_in
comes_back ksplashqml Splash; splash=${pids[-1]}
sleep .8
log="${XDG_RUNTIME_DIR%/runtime}/session.log"
check "the glass stands under the splash" test "$(grep -c 'clears the sign-in glass' "$log")" = 0
kill "$splash"
sleep 2.6
check "it has cleared for want of anything to come" grep -q "clears the sign-in glass: nothing was reopened" "$log"
finish "a list of removed applications holds nothing up"
