#!/usr/bin/env bash
# A sign-in that is touched while its apps still come back: the glass clears
# at once, and the ones to come still go where they stood. One app shows a
# small window of its own first, and closes it before its real one. An app
# the person opens anew opens where they are. SIGNIN_BOARDS=false runs it with
# cards in place of Boards.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
kwriteconfig6 --file kaduncerc --group Board --key Always "${SIGNIN_BOARDS:-true}"
remembered Mail Virtual-0 card ''
remembered Terminal Virtual-0 card ''
remembered Terminal Virtual-1 card ''
remembered Chat Virtual-0 card '' active
remembered Browser Virtual-1 card ''
remembered Notes Virtual-0 card ''
remembered Draft Virtual-0 card ''
sign_in
point_at Virtual-1
# KDE starts them all at once; each shows its window when it is ready. A
# process keeps the moment it began through exec.
late() { ( sleep "$2"; exec "${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" --opened "$1" "$1" ) & pids+=($!); }
late Terminal 4; late Mail 5; late Terminal 6; late Chat 7
comes_back Browser Browser
comes_back Mail Updating; updating=${pids[-1]}
sleep .3
probe key 30 0 >/dev/null; sleep 1.2
kill "$updating"; sleep .6
# From a desktop icon, a file manager or a terminal: a press, then the app.
probe button true >/dev/null; probe button false >/dev/null; sleep .1
comes_back Draft Draft
comes_back Editor Editor; sleep 6
report settled
check "the Mail is on its own display, after its first window closed" is "$(on Mail)" Virtual-0
check "the Chat is on its own display" is "$(on Chat)" Virtual-0
check "the Browser is on its own display" is "$(on Browser)" Virtual-1
check "the two Terminals are on the two displays they had" is "$(of_app Terminal)" "Virtual-0 Virtual-1"
check "one opened after a press anywhere opens where the pointer is" is "$(on Draft)" Virtual-1
check "an app that was not open opens where the pointer is" is "$(on Editor)" Virtual-1
# The one still to come, opened by the person from a window they press.
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" & pids+=($!)
sleep 1; qdbus6 co.goodinput.UnloadClient /Client hideMain; sleep .5
qdbus6 co.goodinput.UnloadClient /Client titledCompanion Opener 240 160; sleep 1
qdbus6 co.goodinput.UnloadClient /Client opensOnPress Opener Notes Notes; sleep .3
read -r x y < <(probe windowFacts | jq -r 'first(.[] | select(.caption == "Opener")) | "\(.x + .width / 2 | floor) \(.y + .height / 2 | floor)"')
echo "opener at $x $y on $(on Opener)"
probe pointer "$x" "$y" >/dev/null; probe button true >/dev/null; probe button false >/dev/null; sleep 2
check "one the person opens themselves opens where they are" is "$(on Notes)" "$(on Opener)"
comes_back Mail Letter; sleep 1.5
check "a second window of one that is back opens where the pointer is" is "$(on Letter)" Virtual-1
check "every window is held where it stands" held_where_they_stand
check "none has two owners" one_owner
finish "a sign-in touched early still brings each app to its display"
