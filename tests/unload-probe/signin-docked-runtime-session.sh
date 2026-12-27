#!/usr/bin/env bash
# The monitor wakes and the lid shuts while the session reopens its apps. All
# of them stood on the monitor, and opening the lid later leaves them there.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
kwriteconfig6 --file kaduncerc --group Board --key Always true
for app in Chat Terminal Mail Browser; do remembered "$app" Virtual-1 pane full; done
kscreen-doctor output.Virtual-1.disable >/dev/null 2>&1; sleep .3
sign_in
point_at Virtual-0
comes_back Chat Chat; comes_back Mail Mail
kscreen-doctor output.Virtual-1.enable >/dev/null 2>&1
kscreen-doctor output.Virtual-0.disable >/dev/null 2>&1; sleep .4
comes_back Terminal Terminal; comes_back Browser Browser
sleep 4
all() { echo "$(on Chat) $(on Terminal) $(on Mail) $(on Browser)"; }
report "docked"
check "docked, all are on the monitor" is "$(all)" "Virtual-1 Virtual-1 Virtual-1 Virtual-1"
# KWin puts back those that opened on the lid's display, and they are
# slow to answer: that is no person sending it there.
# The one in use is the first the Board places again.
probe activateWindowId "$(probe windowIdByCaption Chat)" >/dev/null; sleep .8
[[ -z ${fills:-} ]] || { probe maximizeCaption Chat >/dev/null; sleep 1.2; }
kill -STOP "${pids[@]}"
kscreen-doctor output.Virtual-0.enable >/dev/null 2>&1; sleep "${silent:-1}"
kill -CONT "${pids[@]}"; sleep 2.5
report "lid open"
check "the lid opened, all stay on the monitor" is "$(all)" "Virtual-1 Virtual-1 Virtual-1 Virtual-1"
check "none has two owners" one_owner
finish "apps reopened as the device is docked stay on the monitor"
