#!/usr/bin/env bash
# The laptop's own display goes, as the lid closing makes it, and comes back
# later: its windows wait on the other and return, and the other keeps its own.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
gone=${LID_DISPLAY:-Virtual-0}
kwriteconfig6 --file kaduncerc --group Board --key Always true
sign_in; sleep 2.5
point_at Virtual-0; for app in Chat Terminal; do comes_back "$app" "$app"; sleep .7; done
point_at Virtual-1; for app in Mail Browser; do comes_back "$app" "$app"; sleep .7; done
sleep 1
all() { echo "$(on Chat) $(on Terminal) $(on Mail) $(on Browser)"; }
before=$(all); report before
for away in "${LID_AWAY:-11}" 1; do
    kscreen-doctor "output.$gone.disable" >/dev/null 2>&1; sleep "$away"
    report "gone $away"
    check "gone, none is lost" is "$(all | tr ' ' '\n' | grep -vc "$gone")" 4
    kscreen-doctor "output.$gone.enable" >/dev/null 2>&1; sleep 3.5
    report "back after $away"
    check "back after $away s, each is where it was" is "$(all)" "$before"
    check "in use is still in use" is "$(kad workspaceContext | jq -r '.focus.title')" Browser
    check "none has two owners" one_owner
done
finish "a display that goes and comes back has its windows again"
