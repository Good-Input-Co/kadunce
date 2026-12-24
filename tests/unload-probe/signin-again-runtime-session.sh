#!/usr/bin/env bash
# The desktop starts again without a sign-out, or after a restart that gives
# the sign-in the number the last one had: the apps go back to where they
# stood last, not to where the sign-out before that left them.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
kwriteconfig6 --file kaduncerc --group Board --key Always "${SIGNIN_BOARDS:-true}"
kwin=$(qdbus6 org.freedesktop.DBus /org/freedesktop/DBus org.freedesktop.DBus.GetConnectionUnixProcessID org.kde.KWin)
last_session=${XDG_SESSION_ID:-kwin-$(cat /proc/sys/kernel/random/boot_id)-$kwin}
remembered Chat Virtual-1 card '' active
remembered Mail Virtual-0 card ''
before_that=$(printf '%s\n' "${windows[@]}" | jq -s .)
windows=()
remembered Mail Virtual-1 card ''
remembered Chat Virtual-0 card '' active
sign_in
point_at Virtual-1
for app in Mail Chat; do comes_back "$app" "$app"; done
sleep 3
report settled
check "the Chat is where it stood last" is "$(on Chat)" Virtual-0
check "and the Mail" is "$(on Mail)" Virtual-1
check "every window is held where it stands" held_where_they_stand
check "none has two owners" one_owner
finish "a desktop started again puts back what stood last"
