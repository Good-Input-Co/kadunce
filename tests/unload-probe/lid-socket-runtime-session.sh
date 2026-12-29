#!/usr/bin/env bash
# A monitor unplugged and plugged into another socket has another name there.
# It is the same monitor, and all its windows go back to it.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
kwriteconfig6 --file kaduncerc --group Board --key Always "${SIGNIN_BOARDS:-true}"
for _ in {1..40}; do qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe >/dev/null 2>&1 && break; sleep .1; done
probe oneMonitor
probe unplugOutput Virtual-1 >/dev/null; sleep .5; probe plugOutput 1 >/dev/null; sleep .5
sign_in; sleep 2.5
point_at Virtual-0; for app in Chat Terminal; do comes_back "$app" "$app"; sleep .7; done
point_at Virtual-1; for app in Mail Browser; do comes_back "$app" "$app"; sleep .7; done
sleep 1
all() { echo "$(on Chat) $(on Terminal) $(on Mail) $(on Browser)"; }
report before
check "two on each" is "$(all)" "Virtual-0 Virtual-0 Virtual-1 Virtual-1"
probe unplugOutput Virtual-1 >/dev/null; sleep 3
report unplugged
check "unplugged, none is lost" is "$(all)" "Virtual-0 Virtual-0 Virtual-0 Virtual-0"
probe plugOutput 7 >/dev/null; sleep 3.5
report "on another socket"
check "on another socket, its windows are back on it" is "$(all)" "Virtual-0 Virtual-0 Virtual-7 Virtual-7"
check "none has two owners" one_owner
finish "a monitor plugged into another socket has its windows again"
