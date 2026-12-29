#!/usr/bin/env bash
# With the lid shut the monitor blinks as it wakes, and the laptop's own
# display lights for that moment. Opening the lid later leaves the monitor's
# windows where they are.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
kwriteconfig6 --file kaduncerc --group Board --key Always true
sign_in; sleep 1
kscreen-doctor output.Virtual-0.disable >/dev/null 2>&1; sleep 1.5
point_at Virtual-1; for app in Chat Terminal Mail Browser; do comes_back "$app" "$app"; sleep .7; done
sleep 1
all() { echo "$(on Chat) $(on Terminal) $(on Mail) $(on Browser)"; }
before=$(all); report before
check "with the lid shut all are on the monitor" is "$before" "Virtual-1 Virtual-1 Virtual-1 Virtual-1"
kscreen-doctor output.Virtual-0.enable output.Virtual-1.disable >/dev/null 2>&1; sleep "${BLINK:-.5}"
kscreen-doctor output.Virtual-1.enable output.Virtual-0.disable >/dev/null 2>&1; sleep 3.5
report "back"
check "the monitor back, all are on it" is "$(all)" "$before"
kscreen-doctor output.Virtual-0.enable >/dev/null 2>&1; sleep 3.5
report "lid open"
check "the lid opened, all stay on the monitor" is "$(all)" "$before"
check "none has two owners" one_owner
finish "a monitor that blinks with the lid shut keeps its windows as the lid opens"
