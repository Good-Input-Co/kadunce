#!/usr/bin/env bash
# A saved layout opened while one of its apps stands on the other display of
# the same workspace takes that window to its own place: from a book of its
# own there, from a Stack, whose others stay, and from a display of cards.
# Of two windows of one app on two displays both go to the layout, and one
# brought from another workspace and display is put back there.
#
# Needs the tablet fixture, and lets its own display hold a Board. Every
# check is reported, so a failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: board layout displays: $name: $*" >&2; failures=$((failures + 1))
        echo "views $(views) rail $(board rail $at | jq -c '{offset, view, width, columns}')"
        echo "state $(board boardState | jq -c '[.[] | {window, id: .id[0:4], tier, behind, stack, drawn, frame, active}]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
app() { kad workspaceContext | jq -r --arg id "$1" "first(.applications[] | select(.windowId == \$id)) | $2"; }
of() { board boardState | jq -c --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
in_use() { probe windowFacts | jq -r 'first(.[] | select(.active)) | .caption'; }
use() { probe activateWindowId "$1" >/dev/null; sleep .8; }
# Every view from the left, "A,B|C/D": books apart by commas, and the windows
# of one book, from the top, by strokes; those of the workspace shown.
at=Virtual-1
left() { kad workspaceContext | jq --arg at "$at" '.displayContext.displays[] | select(.name == $at) | .geometry.x'; }
views() {
    board boardState | jq -r --argjson rail "$(board rail $at)" --argjson x "$(left)" --arg at "$at" \
        --argjson names "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" '
        [.[] | select(.output == $at and (.behind | not))
            | {name: $names[.id], at: (.drawn[0] + .drawn[2] / 2 - $x + $rail.offset), top: .drawn[1]}] as $all
        | [$rail.columns[] | . as $c | [$all[] | select(.at >= $c[0] and .at < $c[0] + $c[1])] | sort_by(.top) | map(.name) | join("/")] as $books
        | [$rail.runs | foreach .[] as $n (0; . + $n; $books[. - $n:.] | join(","))] | join("|")'
}
widths() { board rail $at | jq -c '.view as $v | [.columns[] | .[1] / $v * 100 | round]'; }
spot() { of "$1" .drawn | jq -r --argjson x "$2" --argjson y "$3" '"\(.[0] + .[2] * $x | floor) \(.[1] + .[3] * $y | floor)"'; }
drop() { board carryApplication "$(app "$1" .appId)" "$1" >/dev/null; kad aimPlacement "$2" "$3" >/dev/null; sleep "${4:-.1}"; kad placeApplication "$(app "$1" .appId)" "$1" "$2" "$3" "drop-$RANDOM" >/dev/null; sleep 1.4; }
calls() { python3 "$(dirname "${BASH_SOURCE[0]}")/layout-calls.py" "$@"; }
desks=(org.kde.KWin /VirtualDesktopManager)
all_desks() { qdbus6 --literal "${desks[@]}" org.kde.KWin.VirtualDesktopManager.desktops | grep -o '[0-9a-f-]\{36\}'; }
go() { qdbus6 "${desks[@]}" org.kde.KWin.VirtualDesktopManager.current "$1"; sleep 1.5; }
desktop_of() { probe windowFacts | jq -r --arg c "$1" 'first(.[] | select(.caption == $c)) | .desktops | join(",")'; }
screen_of() { probe windowFacts | jq -r --arg c "$1" 'first(.[] | select(.caption == $c)) | .output'; }
brought() { gdbus call --session -d org.kde.KWin -o /Kadunce -m co.goodinput.Kadunce.layoutBroughtOver; }
count() { brought | grep -o "'count': <[0-9]*" | grep -o '[0-9]*$' || echo 0; }
token() { brought | grep -o "'token': <'[^']*" | sed "s/.*'//"; }
put_back() { local moved; moved=$(kad putBackBroughtOver "$(token)"); sleep 2; echo "$moved"; }
# The layout opened on the second workspace, until all it brings over is there.
over() {
    go "$two"; probe pointer "$cx" "$cy" >/dev/null
    calls open "$XDG_RUNTIME_DIR/layout.json" >/dev/null
    for i in {1..50}; do sleep .3; [[ $(count) -gt 0 ]] && break; done; sleep 2.5
}
mkdir -p "$XDG_DATA_HOME/applications"
for name in A B C D; do printf '[Desktop Entry]\nType=Application\nName=%s\nExec=true\n' "$name" > "$XDG_DATA_HOME/applications/scene-$name.desktop"; done
kwriteconfig6 --file kaduncerc --group Board --key WholeViews true
kwriteconfig6 --file kaduncerc --group Board --key AnyDisplay true
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
qdbus6 "${desks[@]}" org.kde.KWin.VirtualDesktopManager.createDesktop 1 Other
qdbus6 "${desks[@]}" org.kde.KWin.VirtualDesktopManager.createDesktop 2 Third
one=$(qdbus6 "${desks[@]}" org.kde.KWin.VirtualDesktopManager.current)
two=$(all_desks | sed -n 2p) three=$(all_desks | sed -n 3p)
read -r mx my mw mh < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-1") | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
probe minimizeWindow "$(probe windowFacts | jq -r 'first(.[] | select(.class == "unload-client")) | .id')" true >/dev/null; sleep .6
for output in Virtual-0 Virtual-1; do check "$output takes a Board" is "$(board setBoard "$output" true)" on; done
cx=$((mx + mw / 2)) cy=$((my + mh / 2))
probe pointer "$cx" "$cy"
for title in A B C D; do client appCompanion "scene-$title" "$title" 240 160; sleep 1.2; done
for title in A B C D; do [[ $(screen_of "$title") == Virtual-1 ]] || { probe sendCaptionToOutput "$title" Virtual-1 >/dev/null; sleep 1.6; }; done
a=$(idOf A) b=$(idOf B) c=$(idOf C) d=$(idOf D)
stack_on() { use "$2"; read -r x y < <(spot "$2" .5 .5); drop "$1" "$x" "$y" 1.6; }
stack_on "$d" "$c"
where() { for title in A B C D; do screen_of "$title"; done | sort | uniq -c | xargs; }
# From the left of what is kept, wherever the view stands.
kept() { calls read | jq -c '[.[] | select(.display == "Virtual-1")] | (map(.x) | min) as $left | [.[] | {display, apps, stack, run, x: ((.x - $left) * 50 | round), y: (.y * 50 | round), w: (.width * 50 | round), h: (.height * 50 | round)}]'; }
send() { use "$(idOf "$1")"; probe sendCaptionToOutput "$1" "$2" >/dev/null; sleep 1.6; }
reopen() { calls open "$XDG_RUNTIME_DIR/layout.json" >/dev/null; sleep "${1:-6}"; }
calls read > "$XDG_RUNTIME_DIR/layout.json"; saved=$(kept)
echo "saved $saved"
check "the layout is three books, the last a Stack" is "$(jq -c '[.[].apps | length]' <<<"$saved")" '[1,1,2]'

# 1. From a book of its own on the other display's Board.
for title in A B; do
    send "$title" Virtual-0
    check "$title stands on the other display" is "$(screen_of "$title")" Virtual-0
    reopen
    check "$title comes back from the other display" is "$(screen_of "$title")" Virtual-1
    check "and the layout is whole with $title" is "$(kept)" "$saved"
    check "one to put back" is "$(count)" 1
    check "with $title at the size of its place" is "$(of "$(idOf "$title")" '((.frame[2] - .drawn[2] | fabs) < 2) and ((.frame[3] - .drawn[3] | fabs) < 2)')" true
done
# Put back, it stands on the other display again, and the rest stay.
moved=$(put_back)
check "$title is put back on its display" is "$moved $(screen_of "$title") $(of "$(idOf "$title")" .output)" '1 Virtual-0 "Virtual-0"'
check "alone" is "$(where)" "1 Virtual-0 3 Virtual-1"
check "and nothing more is offered" is "$(count)" 0
reopen; check "opened again, it comes once more" is "$(kept) $(count)" "$saved 1"
# Taken by hand since, it is no longer offered; one that did not move never was.
send "$title" Virtual-0
sleep 1
check "taken there by hand, it is not put back" is "$(count)" 0
reopen; reopen
check "opened where all stand, nothing is offered" is "$(count)" 0

# 2. From a Stack there, with one that is no part of the layout.
client titledCompanion Own 240 160; sleep 1.2
[[ $(screen_of Own) == Virtual-0 ]] || send Own Virtual-0
own=$(idOf Own)
send A Virtual-0; stack_on "$a" "$own"
check "A stands in a Stack there" is "$(of "$a" "[.output, .stack]") $(of "$own" .behind)" '["Virtual-0",2] true'
reopen
check "A comes out of the Stack to its place" is "$(kept)" "$saved"
check "and the one it was stacked with stays" is "$(screen_of Own) $(board boardState | jq -r --arg id "$own" 'first(.[] | select(.id == $id)) | "\(.tier) \(.behind)"')" "Virtual-0 live false"
moved=$(put_back)
check "put back, it stands in that Stack again" is "$moved $(screen_of A) $(board boardState | jq -c --arg id "$own" '[.[] | select(.output == "Virtual-0") | .stack] | max')" "1 Virtual-0 2"
reopen

# 3. Several at once.
send A Virtual-0; send B Virtual-0
reopen 7
check "two at once come back" is "$(kept)" "$saved"
check "both can be put back" is "$(put_back) $(screen_of A) $(screen_of B)" "2 Virtual-0 Virtual-0"
reopen 7
check "and come again" is "$(kept)" "$saved"

# 4. From a display that shows one card at a time.
board setBoard Virtual-0 false >/dev/null; sleep 1.2
send A Virtual-0
check "A is a card there" is "$(screen_of A) $(of "$a" .id)" "Virtual-0 "
reopen
check "A comes back from the card display" is "$(kept)" "$saved"
check "and is put back as a card" is "$(put_back) $(screen_of A) $(app "$a" .hasCard)" "1 Virtual-0 true"
reopen
board setBoard Virtual-0 true >/dev/null; sleep 1.2

# 5. Two windows of one app, one on either display, are two places.
client appCompanion scene-A A2 240 160; sleep 1.2
[[ $(screen_of A2) == Virtual-1 ]] || send A2 Virtual-1
calls read | jq -c '[.[] | select(.display == "Virtual-1")]' > "$XDG_RUNTIME_DIR/layout.json"
two_of=$(kept)
check "both are kept" is "$(jq '[.[].apps[] | select(. == "scene-A")] | length' <<<"$two_of")" 2
send A2 Virtual-0
reopen
check "both of one app stand in the layout" is "$(screen_of A) $(screen_of A2)" "Virtual-1 Virtual-1"
check "and it is whole" is "$(kept)" "$two_of"

# 6. From the other display of another workspace, and put back there.
send B Virtual-0
over
check "B came over to the layout's display" is "$(desktop_of B) $(screen_of B)" "$two Virtual-1"
moved=$(put_back)
check "put back, they are where they were" is "$(desktop_of B) $(screen_of B) $(desktop_of C) $(screen_of C)" "$one Virtual-0 $one Virtual-1"
go "$one"
check "and B is held there" is "$(of "$b" .output)" '"Virtual-0"'
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board layout displays: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a saved layout takes the windows it needs from the other display'
