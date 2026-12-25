#!/usr/bin/env bash
# A Board window given back to the desktop stays there: by the keys, and let
# go by its title bar at the display's bottom edge. Its title bar let go
# anywhere else puts it back on the Board. The title bar of a Stack's front,
# held still, shows the Stack; drawn up its card goes in where it is let go,
# and drawn aside it is carried alone, the next card in its place,
# also to the other display.
#
# Needs the tablet fixture, whose second display can hold a Board. Every
# check is reported, so a failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
failures=0 on=Virtual-0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $on: $name"; else
        echo "FAIL: board release: $on: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(board boardState | jq -c '[.[] | {id: .id[0:4], output, behind, stack, drawn, frame, active}]') $(probe windowFacts | jq -c 'map(select(.normal) | {caption, id: .id[0:4], output, x, y, width, height})')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
use() { probe activateWindowId "$1" >/dev/null; sleep .8; }
open() { client titledCompanion "$1" 240 160; sleep 1.2; }
of() { board boardState | jq -c --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
onBoard() { board boardState | jq --arg id "$1" 'any(.[]; .id == $id)'; }
stack() { of "$1" .stack; }
waits() { of "$1" .behind; }
facts() { probe windowFacts | jq -c --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
title_of() { probe titleBarOf "$1" | jq -r '"\(.x | floor) \(.y | floor)"'; }
ladder() { kad nativeCarryState | jq -c .scrubPlace; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
probe minimizeWindow "$(probe windowFacts | jq -r 'first(.[] | select(.class == "unload-client")) | .id')" true >/dev/null; sleep .6

for on in Virtual-0 Virtual-1; do
    read -r mx my mw mh < <(kad workspaceContext | jq -r --arg on "$on" '.displayContext.displays[] | select(.name == $on) | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
    cx=$((mx + mw / 2)) cy=$((my + mh / 2))
    check "it takes a Board" is "$(board setBoard "$on" true)" on; sleep .4
    probe pointer "$cx" "$cy" >/dev/null
    first=N second=M third=O; [[ $on == Virtual-1 ]] && first=P second=Q third=R
    open "$first"; open "$second"; open "$third"
    one=$(idOf "$first") two=$(idOf "$second") three=$(idOf "$third")
    for id in "$one" "$two" "$three"; do probe serverDecorate "$id" >/dev/null; done; sleep .8

    use "$one"
    probe keyHeld 14 1 125 42 >/dev/null; sleep 2.5
    check "the keys give it to the desktop, and it stays" is "$(onBoard "$one") $(facts "$one" .output)" "false \"$on\""
    check "smaller than the screen" test "$(facts "$one" "(.width < $mw * .95 and .height < $mh * .95)")" = true
    check "in use" is "$(kad workspaceContext | jq -r '.applications[] | select(.focused) | .windowId')" "$one"
    use "$two"; use "$one"
    read -r x y < <(title_of "$one")
    check "and stays when the Board is used and left" is "$(onBoard "$one")" false
    check "over the Board while it is in use" is "$(probe windowAt "$x" "$y" | jq -r .target.caption)" "$first"
    probe pointer "$x" "$y" >/dev/null; sleep .2
    probe contactButton true >/dev/null; sleep .1
    probe contactMotion $((x + 30)) $((y + 30)) >/dev/null; sleep .1
    probe contactMotion "$cx" "$cy" >/dev/null; sleep .3
    probe contactButton false >/dev/null; sleep 2
    check "let go elsewhere by its title bar, it is back" is "$(onBoard "$one")" true

    use "$two"
    read -r x y < <(title_of "$two")
    probe pointer "$x" "$y" >/dev/null; sleep .2
    probe contactButton true >/dev/null; sleep .1
    probe contactMotion $((x + 30)) $((y + 40)) >/dev/null; sleep .1
    probe contactMotion "$cx" $((my + mh / 2)) >/dev/null; sleep .1
    probe contactMotion "$cx" $((my + mh - 2)) >/dev/null; sleep .4
    check "at the bottom edge it is offered the desktop" test "$(kad workspaceContext | jq '[.. | strings | select(. == "returnToDesktop")] | length')" -ge 1
    probe contactButton false >/dev/null; sleep 2.5
    check "let go there, it is on the desktop" is "$(onBoard "$two") $(facts "$two" .output)" "false \"$on\""
    check "within the display" test "$(facts "$two" "(.x >= $mx and .y >= $my and .x + .width <= $mx + $mw and .y + .height <= $my + $mh)")" = true

    # The first and the third as one Stack, the third in front.
    use "$one"; use "$three"
    probe keyHeld 31 1 125 42 >/dev/null; sleep 1
    check "two in a Stack" is "$(stack "$three") $(waits "$one")" "2 true"
    hold() { read -r x y < <(title_of "$three"); probe pointer "$x" "$y" >/dev/null; sleep .2; probe contactButton true >/dev/null; sleep 1.2; }
    hold
    check "held still, its Stack shows" is "$(ladder)" 0
    # The pointer stops at the screen's edge, and the hand goes on.
    for step in 1 2 3 4 5 6 7 8; do probe contactNudge 0 -10 >/dev/null; sleep .03; done
    check "drawn up, it passes one" is "$(ladder)" 1
    probe contactButton false >/dev/null; sleep 1
    check "let go, the other is in front" is "$(waits "$three") $(waits "$one") $(ladder)" "true false -1"
    use "$three"; hold
    probe wheel -1 >/dev/null; sleep .2
    check "a turn of the wheel passes one" is "$(ladder)" 1
    probe key 1 0 >/dev/null; sleep .8; probe contactButton false >/dev/null; sleep .8
    check "Escape leaves it as it was" is "$(waits "$three") $(ladder)" "false -1"
    hold
    probe contactMotion $((x + 60)) $((y + 30)) >/dev/null; sleep .2
    check "drawn aside, it is carried" is "$(ladder)" -1
    check "alone: the next has the place" is "$(waits "$one") $(stack "$one") $(of "$one" .tier)" 'false 1 "live"'
    probe key 1 0 >/dev/null; sleep .8; probe contactButton false >/dev/null; sleep .8
    check "Escape puts it back in front" is "$(stack "$three") $(waits "$three") $(waits "$one")" "2 false true"
    hold
    probe contactMotion $((x + 30)) $((y + 20)) >/dev/null; sleep .5
    probe contactButton false >/dev/null; sleep 1
    check "let go close by, it is back too" is "$(stack "$three") $(waits "$three") $(waits "$one")" "2 false true"
    hold
    probe contactMotion "$x" $((y + 40)) >/dev/null; sleep .2
    check "and so it is drawn straight down" is "$(ladder)" -1
    probe key 1 0 >/dev/null; sleep .8; probe contactButton false >/dev/null; sleep .8

    # A finger the same, wherever the mouse left its pointer.
    use "$three"; read -r x y < <(title_of "$three")
    for near in 60 400; do
        probe pointer $((x + near)) $((y + near / 2)) >/dev/null; sleep .3
        probe down 7 "$x" "$y" >/dev/null; sleep 1.2
        check "a finger held $near px from the pointer shows the Stack" is "$(ladder)" 0
        probe motion 7 $((x + 1)) $((y - 12)) >/dev/null; sleep .05; probe motion 7 $((x + 1)) $((y > 24 ? 2 : y - 20)) >/dev/null; sleep .2
        check "and still does as it moves on" test "$(ladder)" -ge 0
        probe motion 7 "$x" "$my" >/dev/null; sleep .2
        check "at the screen's edge it has passed the other" is "$(ladder)" 1
        probe motion 7 "$x" "$y" >/dev/null; sleep .2
        check "back where it was held, it has passed none" is "$(ladder)" 0
        probe motion 7 $((x + 10)) $((y + 40)) >/dev/null; sleep .1
        probe up 7 >/dev/null; sleep 1
    done
    use "$three"

    # Dragged at once, its title bar moves that card alone.
    drag() {
        read -r x y < <(title_of "$three"); probe pointer "$x" "$y" >/dev/null; sleep .2
        probe contactButton true >/dev/null; sleep .05
        probe contactMotion $((x + 40)) $((y + 40)) >/dev/null
        probe contactMotion $((x + 60)) $((y + 60)) >/dev/null; sleep .1
        probe contactMotion $((($1 + x) / 2)) $((($2 + y) / 2)) >/dev/null; sleep .1
        probe contactMotion $(($1 - 2)) "$2" >/dev/null; sleep .05; probe contactMotion "$1" "$2" >/dev/null; sleep "$3"
    }
    use "$three"; was=$(of "$three" '.drawn | map(round)')
    drag "$cx" "$cy" .1; probe contactButton false >/dev/null; sleep 1.2
    check "over its own Stack's middle, it is in front again" is "$(stack "$three") $(waits "$one") $(of "$three" '.drawn | map(round)')" "2 true $was"
    read -r px py < <(of "$three" .drawn | jq -r '"\(.[0] + .[2] * .9 | floor) \(.[1] + .[3] / 2 | floor)"')
    drag "$px" "$py" .8; probe contactButton false >/dev/null; sleep 1.2
    check "to its side, the two stand apart" is "$(stack "$three") $(stack "$one") $(waits "$three") $(waits "$one")" "1 1 false false"
    check "side by side, in use" test "$(of "$one" .drawn | jq --argjson b "$(of "$three" .drawn)" '.[0] + .[2] <= $b[0] + 1')" = true
    check "its window stands there" is "$(of "$three" '.frame | map(round)')" "$(of "$three" '.drawn | map(round)')"
    use "$one"; use "$three"; probe keyHeld 31 1 125 42 >/dev/null; sleep 1
done
# Its display unplugged, a window on the desktop stays one, and so once back,
# with two separate cards beside it.
use "$three"; probe keyHeld 22 1 125 42 >/dev/null; sleep 1.5
check "two cards stand apart there" is "$(stack "$three") $(waits "$one")" "1 false"
check "one is on the desktop there" is "$(onBoard "$two")" false
kscreen-doctor output.Virtual-1.disable >/dev/null 2>&1; sleep 2.5
check "unplugged, it is on the other desktop" is "$(onBoard "$two") $(facts "$two" .output)" 'false "Virtual-0"'
kscreen-doctor output.Virtual-1.enable >/dev/null 2>&1; sleep 3.5
check "plugged in, it is no card anywhere" is "$(onBoard "$two") $(kad workspaceContext | jq --arg id "$two" 'first(.applications[] | select(.windowId == $id)) | .hasCard or .pane')" "false false"

# Its title bar takes one card to the other display too, and Escape brings it back.
over() {
    use "$three"; read -r x y < <(title_of "$three"); probe pointer "$x" "$y" >/dev/null; sleep .2
    probe contactButton true >/dev/null; sleep .05
    probe contactMotion $((x + 40)) $((y + 40)) >/dev/null; probe contactMotion $((x + 60)) $((y + 60)) >/dev/null; sleep .1
    probe contactMotion 640 400 >/dev/null; sleep .1; probe contactMotion 642 400 >/dev/null; sleep .8
}
use "$one"; use "$three"; probe keyHeld 31 1 125 42 >/dev/null; sleep 1.2
check "a Stack there" is "$(stack "$three") $(waits "$one") $(of "$three" .output)" '2 true "Virtual-1"'
over; probe key 1 0 >/dev/null; sleep .8; probe contactButton false >/dev/null; sleep 1
check "Escape over the other display: back in front" is "$(stack "$three") $(waits "$one") $(of "$three" .output)" '2 true "Virtual-1"'
over; probe contactButton false >/dev/null; sleep 3
check "let go there, it alone goes" is "$(of "$three" .output) $(waits "$three") $(stack "$three")" '"Virtual-0" false 3'
check "and the next keeps the place" is "$(of "$one" .output) $(waits "$one") $(stack "$one") $(of "$one" .tier)" '"Virtual-1" false 1 "live"'
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board release: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a Board window goes to the desktop and stays, and a held title bar shows its Stack'
