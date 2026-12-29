#!/usr/bin/env bash
# With cards, a display that goes and is back within moments shows the card
# last used there, not the bare desktop, and the other keeps the one it shows.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
kwriteconfig6 --file kaduncerc --group Board --key Always false
sign_in; sleep 2.5
point_at Virtual-0; for app in Chat Terminal; do comes_back "$app" "$app"; sleep .7; done
point_at Virtual-1; for app in Mail Browser; do comes_back "$app" "$app"; sleep .7; done
sleep 1
all() { echo "$(on Chat) $(on Terminal) $(on Mail) $(on Browser)"; }
# What each display presents, and the card it shows.
shown() {
    kad workspaceContext | jq -r '(.applications | map({(.windowId): .title}) | add) as $title
        | [.displayContext.displays[] | "\(.name):\(.presentation):\([.shows[] | $title[.]] | join(","))"] | sort | join(" ")'
}
before=$(all) seen=$(shown); report before; echo "shown $seen"
for gone in Virtual-1 Virtual-0; do
    kscreen-doctor "output.$gone.disable" >/dev/null 2>&1; sleep 2
    kscreen-doctor "output.$gone.enable" >/dev/null 2>&1; sleep 3.5
    report "$gone back"; echo "shown $(shown)"
    check "$gone back, each is where it was" is "$(all)" "$before"
    check "$gone back, each display shows the card it showed" is "$(shown)" "$seen"
    check "$gone back, the one in use is in use" is "$(kad workspaceContext | jq -r '.applications[] | select(.focused) | .title')" Browser
    check "none has two owners" one_owner
done
finish "a display that comes back shows its card again"
