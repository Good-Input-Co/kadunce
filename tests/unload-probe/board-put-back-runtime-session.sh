#!/usr/bin/env bash
# A saved layout brings the windows of applications that open only one over
# from another workspace; put back, they stand there as they did, and nowhere
# they had not been: with one closed or taken elsewhere by hand since, their
# display unplugged and back twice, or what they stood with moved meanwhile.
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
        echo "FAIL: board put back: $name: $*" >&2; failures=$((failures + 1))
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
plug() { kscreen-doctor "output.Virtual-1.$1" >/dev/null 2>&1; sleep "$2"; }
# The layout opened on the second workspace, until all it brings over is there;
# an app that calls the window it has forward instead of opening one names it.
over() {
    go "$two"; probe pointer "$cx" "$cy" >/dev/null
    if [[ -n ${only:-} ]]; then jq -c --arg app "scene-$only" '[.[] | select(.apps | index($app)) | .apps = [$app] | .stack = false]' "$XDG_RUNTIME_DIR/layout.json" > "$XDG_RUNTIME_DIR/asked.json"
    else cp "$XDG_RUNTIME_DIR/layout.json" "$XDG_RUNTIME_DIR/asked.json"; fi
    if [[ -n ${1:-} ]]; then probe button true >/dev/null; sleep .1; probe button false >/dev/null; sleep .2; fi
    calls open "$XDG_RUNTIME_DIR/asked.json" >/dev/null
    if [[ -n ${1:-} ]]; then sleep .6; probe activateWindowId "$1" >/dev/null; sleep .4; called=$(desktop_of A); fi
    for i in {1..50}; do sleep .3; [[ $(count) -gt 0 ]] && break; done; sleep 2.5
    echo "over: $(count) windows, $(views)"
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
use "$c"; use "$b"; probe keyHeld 31 1 125 42 >/dev/null; sleep 1.2
use "$a"; read -r x y < <(spot "$a" 1 .5)
probe pointer $((x + 5)) "$y" >/dev/null; sleep .3; probe contactButton true >/dev/null; sleep .2
probe contactMotion $((x + mw / 20)) "$y" >/dev/null; sleep .2; probe contactMotion $((x + mw / 8)) "$y" >/dev/null; sleep .4
probe contactButton false >/dev/null; sleep 1
calls read > "$XDG_RUNTIME_DIR/layout.json"
# One of this workspace's own, no part of the layout.
client titledCompanion Own 240 160; sleep 1.2
[[ $(screen_of Own) == Virtual-1 ]] || { probe sendCaptionToOutput Own Virtual-1 >/dev/null; sleep 1.6; }
own=$(idOf Own)
was="$(views) $(widths) $(of "$b" .stack)"
echo "was: $was"

# 1. Put back, every one stands as it did.
over
check "all four came over" is "$(count) $(desktop_of A) $(desktop_of C)" "4 $two $two"
check "another token puts nothing back" is "$(kad putBackBroughtOver other) $(count)" "0 4"
kept=$(token)
check "put back: all four" is "$(put_back)" 4
check "put back: nothing is left to" is "$(count) $(kad putBackBroughtOver "$kept")" "0 0"
check "put back: the layout's workspace holds none" is "$(views)" ""
go "$one"
check "put back: the workspace is as it was" is "$(views) $(widths) $(of "$b" .stack)" "$was"

# 2. One taken to a third workspace by hand, and one to the other display:
# both stay there.
over
probe sendCaptionToDesktop A "$three" >/dev/null; sleep .6
check "moved to another workspace, it is no longer counted" is "$(count)" 3
use "$d"; probe sendCaptionToOutput D Virtual-0 >/dev/null; sleep 2.5
check "nor one taken to the other display" is "$(count)" 2
check "the two left go back" is "$(put_back)" 2
check "the others stay where they were taken" is "$(desktop_of A) $(desktop_of D) $(screen_of D)" "$three $two Virtual-0"
go "$one"
check "and the Stack is whole again" is "$(desktop_of B) $(desktop_of C) $(of "$b" .stack)" "$one $one 2"
probe sendCaptionToDesktop A "$one" >/dev/null; go "$two"
probe sendCaptionToOutput D Virtual-1 >/dev/null; sleep 2; probe sendCaptionToDesktop D "$one" >/dev/null; sleep .6
go "$one"
check "and those two go back by hand" is "$(desktop_of A) $(desktop_of D) $(screen_of D)" "$one $one Virtual-1"
was="$(views) $(widths) $(of "$b" .stack)"
echo "now: $was"

# 3. Their display unplugged twice, and put back while it is gone: they stand
# on the display that is there, and go home with it.
over
plug disable 2.5; plug enable 3.5
check "unplugged and back, none counts as moved by hand" is "$(count)" 4
plug disable 2.5
check "unplugged again, all go back" is "$(put_back)" 4
for each in A B C D; do check "$each is on the workspace it had" is "$(desktop_of "$each") $(screen_of "$each")" "$one Virtual-0"; done
go "$one"; plug enable 4
echo "home: $(views) $(widths) $(of "$b" .stack)"
for each in A B C D; do check "$each is on the display it had" is "$(desktop_of "$each") $(screen_of "$each")" "$one Virtual-1"; done
check "their Stack is whole" is "$(of "$b" .stack)" 2
was="$(views) $(widths) $(of "$b" .stack)"

# One that came as its app called it forward goes back too.
over "$a"
check "called forward, it comes at once" is "$called" "$two"
check "and all four go back" is "$(put_back)" 4
go "$one"
check "called forward, it stands as it did too" is "$(views) $(widths) $(of "$b" .stack)" "$was"

# Back again before that workspace is looked at, it is as if it never left.
over
plug disable 2.5
check "put back while it is gone" is "$(put_back)" 4
plug enable 3.5; go "$one"
check "their display back first, they stand there as they did" is "$(views) $(widths) $(of "$b" .stack)" "$was"

# Two that share a view, one of them no part of the layout: the pair the move
# split is a pair again, and as wide as they were.
use "$a"; probe keyHeld 48 1 125 42 >/dev/null; sleep 1.2
pair="$(views) $(widths) $(of "$b" .stack)"; echo "paired: $pair"
check "two share a view" test "${pair%% *}" != "${was%% *}"
over
check "a pair split: all four go back" is "$(put_back)" 4
go "$one"
check "and it is a pair again" is "$(views) $(widths) $(of "$b" .stack)" "$pair"
over; put_back >/dev/null; over
check "brought over again before that is seen, all four go back" is "$(put_back)" 4
go "$one"
check "and it is still a pair" is "$(views) $(widths) $(of "$b" .stack)" "$pair"
use "$a"; probe keyHeld 48 1 125 42 >/dev/null; sleep 1.2
was="$(views) $(widths) $(of "$b" .stack)"

# The view that was in front as the layout opened is in front again, with the
# keys in it.
shown() { board rail $at | jq -c '[.offset, .view] | map(round)'; }
for each in "$b" "$own"; do
    use "$each"; sleep .6
    front="$(shown) $(in_use)"; echo "in front: $front, $(views)"
    over
    check "all four go back" is "$(put_back)" 4
    go "$one"; sleep .6
    check "the view that was in front is in front again" is "$(shown)" "${front% *}"
    check "and one of its windows has the keys" test "$(of "$(idOf "$(in_use)")" .behind)" = false
done

# 4. Put back while its own workspace is the one shown, it all stands at
# once; a Stack taken apart after that stays apart.
over; go "$one"; use "$own"
check "put back onto the workspace shown" is "$(put_back)" 4
check "the window in use stays in use" is "$(in_use)" Own
sleep .5; check "it stands at once" is "$(views) $(widths) $(of "$b" .stack)" "$was"
use "$b"; probe keyHeld 22 1 125 42 >/dev/null; sleep 1.2
check "the Stack is taken apart" is "$(of "$b" .stack) $(of "$c" .stack)" "$(of "$d" .stack) $(of "$d" .stack)"
go "$two"; go "$one"
check "and stays apart" is "$(of "$b" .stack) $(of "$c" .stack)" "$(of "$d" .stack) $(of "$d" .stack)"

# 5. One closed in between: the rest go back, and no place is held for it.
use "$c"; use "$b"; probe keyHeld 31 1 125 42 >/dev/null; sleep 1.2
over
client closeTitled C; sleep 1
check "closed, it is no longer counted" is "$(count)" 3
check "the rest go back" is "$(put_back)" 3
go "$one"; echo "left: $(views) $(widths)"
check "each stands in a book of its own, and none is empty" is "$(views | tr '|,/' '\n\n\n' | sort | tr '\n' ' ')$(widths | jq length)" "A B D Own 4"

# A second layout takes them on from where the first had put them: they go
# back there, one step and not two.
client appCompanion scene-C C 240 160; sleep 1.2; c=$(idOf C)
over
go "$three"; calls open "$XDG_RUNTIME_DIR/layout.json" >/dev/null
for i in {1..50}; do sleep .3; [[ $(count) -gt 0 ]] && break; done; sleep 2.5
check "a second layout brings them on" is "$(count) $(desktop_of A)" "4 $three"
check "they go back" is "$(put_back)" 4
check "to where they were just before" is "$(desktop_of A) $(desktop_of B) $(desktop_of D) $(count)" "$two $two $two 0"
for title in A B C D; do probe sendCaptionToDesktop "$title" "$one" >/dev/null; sleep .3; done
go "$one"

# One that stayed, sized since, keeps the size it was given.
over; go "$one"; use "$own"; whole=$(of "$own" '.drawn[2]')
probe keyHeld 106 1 125 42 >/dev/null; sleep 1.2; sized=$(of "$own" '.drawn[2]')
check "one that stayed is given another size" test "${sized%.*}" -lt "${whole%.*}"
check "the four go back around it" is "$(put_back)" 4
sleep 1; check "and it keeps that size" is "$(of "$own" '.drawn[2]') $(in_use)" "$sized Own"

# One opened there since is no reason to hold any of them back, and keeps the keys.
stood=$(views | tr -d '/'); echo "stood: $stood"
over; go "$one"; use "$own"
client appCompanion scene-N N 240 160; sleep 1.5; echo "since: $(views)"
check "the four go back around one opened since" is "$(put_back)" 4
sleep 1; check "each finds the place it had, that one among them" is "$(views | tr -d '/')" "${stood/Own/N,Own}"
check "which is still in use" is "$(in_use)" N
client closeTitled N; sleep 1

# A Stack of three that gave up one, its front or one between, is whole again.
for next in "$c" "$b" "$d"; do
    use "$next"
    [[ $next == "$c" ]] || { probe keyHeld 31 1 125 42 >/dev/null; sleep 1.2; }
done
whole="$(views) $(of "$d" .stack)"; echo "three: $whole"
check "three are one Stack" is "$(of "$d" .stack)" 3
for only in D B C; do
    over
    check "$only alone came over" is "$(count) $(desktop_of "$only")" "1 $two"
    check "with $only gone, the layout's workspace is still the one shown" is "$(qdbus6 "${desks[@]}" org.kde.KWin.VirtualDesktopManager.current)" "$two"
    check "$only goes back" is "$(put_back)" 1
    go "$one"; sleep .6
    check "and the Stack with $only in it is as it was" is "$(views) $(of "$d" .stack)" "$whole"
done
# On the workspace shown, and arranged since, it is still one Stack.
for only in D B C; do
    over; go "$one"; use "$own"; probe keyHeld 105 1 125 42 >/dev/null; sleep 1.2
    check "$only goes back where another was moved since" is "$(put_back)" 1
    # Whichever of them KWin gave the keys to as the workspace was shown is in front.
    sleep 1; check "and the three are one Stack" is "$(for each in "$b" "$c" "$d"; do of "$each" .stack; done | sort | tail -1)" 3
done
unset only

# 6. Their workspace removed in between: they stay with the layout.
over
qdbus6 "${desks[@]}" org.kde.KWin.VirtualDesktopManager.removeDesktop "$one"; sleep 1.5
check "with no workspace to go back to, there is nothing to put back" is "$(count) $(desktop_of A)" "0 $two"
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board put back: $failures checks failed" >&2; exit 1; fi
echo 'PASS: what a layout brought over goes back where it was'
