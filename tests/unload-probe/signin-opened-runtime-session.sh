#!/usr/bin/env bash
# Applications that stood on the other display at sign-out and that the person
# opens in the first moments of a session, by what tells them from those the
# session reopens: a press on a panel or on Search, and one that began later
# than the session's own. Each opens where the person is. One the session had
# begun by then still goes home, though its window asks for a ticket itself.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
kwriteconfig6 --file kaduncerc --group Board --key Always true
for app in Mail Paper Letter; do remembered "$app" Virtual-0 card ''; done
sign_in
point_at Virtual-1
client="${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client"
( sleep 4; exec "$client" --opened Mail Mail ) & pids+=($!)
"$client" --surface Launcher & launcher=$!; pids+=("$launcher")
sleep 1.2
point_at Virtual-0; probe button true >/dev/null; probe button false >/dev/null
kill "$launcher"; sleep .3; point_at Virtual-1
comes_back Paper Paper; sleep 1.2
check "one opened from a panel opens where the pointer is" is "$(on Paper)" Virtual-1
sleep 3
check "one the session had begun goes home" is "$(on Mail)" Virtual-0
# Past the moments in which the session starts its own.
sleep 5
comes_back Letter Letter; sleep 1.2
check "one begun later opens where the pointer is" is "$(on Letter)" Virtual-1
check "every window is held where it stands" held_where_they_stand
check "none has two owners" one_owner
finish "what the person opens in a new session stays where they are"
