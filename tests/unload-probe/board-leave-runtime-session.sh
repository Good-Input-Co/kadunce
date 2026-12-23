#!/usr/bin/env bash
# Cards switched off give every window back where a person can reach it, and
# it stays there whatever displays come or go afterwards: KWin remembers where
# windows stood with each set of displays, and must not be left remembering a
# place a Board kept one out of sight. Switched on again, every window takes the
# very place it had, though several have the same application and name.
#
# Needs the tablet fixture, whose second display can hold a Board. Every
# check is reported, so a failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
effects() { qdbus6 org.kde.KWin /Effects "org.kde.kwin.Effects.$1" "$2"; }
failures=0
facts() { probe windowFacts | jq -c '[.[] | select(.class == "unload-client" and .caption != "") | {caption, x, y, width, height, output, minimized}]'; }
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: board leave: $name: $*" >&2; failures=$((failures + 1)); echo "state $(facts)"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
use() { probe activateWindowId "$1" >/dev/null; sleep .8; }
screens() { kscreen-doctor -j 2>/dev/null | jq -c '[.outputs[] | select(.enabled) | {x: .pos.x, y: .pos.y, width: (.size.width / .scale), height: (.size.height / .scale)}]'; }
# Those whose top edge no screen shows.
astray() { facts | jq -c --argjson all "$(screens)" '[.[] | . as $w | select(any($all[]; ($w.x + $w.width / 2) as $x
    | $x > .x and $x < .x + .width and $w.y >= .y - 1 and $w.y < .y + .height - 20) | not) | .caption]'; }
order() { board boardState | jq -c 'map({id, output, x: .drawn[0], behind}) | sort_by(.output, .x) | map([.id, .output, .behind])'; }
for attempt in {1..40}; do
    if effects loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
effects loadEffect kwin4_effect_kadunce; sleep .5
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
probe minimizeWindow "$(probe windowFacts | jq -r 'first(.[] | select(.class == "unload-client")) | .id')" true >/dev/null; sleep .6
for output in Virtual-0 Virtual-1; do board setBoard "$output" true >/dev/null; done; sleep .4
for output in Virtual-1 Virtual-0; do
    read -r mx my mw mh < <(kad workspaceContext | jq -r --arg on "$output" '.displayContext.displays[] | select(.name == $on) | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
    for n in 1 2 3 4; do
        probe pointer $((mx + mw / 2)) $((my + mh / 2)) >/dev/null
        client titledCompanion "W$output$n" 500 400; sleep 1
        probe sendCaptionToOutput "W$output$n" "$output" >/dev/null; sleep .4
    done
done
probe minimizeWindow "$(idOf WVirtual-12)" true >/dev/null; sleep .8
check "every window is on a Board" is "$(board boardState | jq length)" 7

# 1. Unplugged, off, and plugged in again.
kscreen-doctor output.Virtual-1.disable >/dev/null 2>&1; sleep 2.5
effects unloadEffect kwin4_effect_kadunce; sleep 1.5
check "off with one unplugged: all in reach" is "$(astray)" "[]"
kscreen-doctor output.Virtual-1.enable >/dev/null 2>&1; sleep 2.5
check "plugged in after: all in reach still" is "$(astray)" "[]"
probe minimizeWindow "$(idOf WVirtual-12)" false >/dev/null; sleep .6
check "and one that was minimized" is "$(astray)" "[]"
kscreen-doctor output.Virtual-1.disable >/dev/null 2>&1; sleep 2
check "unplugged once more" is "$(astray)" "[]"
kscreen-doctor output.Virtual-1.enable >/dev/null 2>&1; sleep 2

# 2. Several of one application and one name, two of them a Stack: off and on
# again, each has the very place it had.
effects loadEffect kwin4_effect_kadunce; sleep 2.5
kad setDisplaySizing Virtual-1 connected >/dev/null; sleep .6
probe pointer $((mx + mw + mw / 2)) $((my + mh / 2)) >/dev/null
for n in 1 2 3 4; do client titledCompanion Same 500 400; sleep 1; probe sendCaptionToOutput Same Virtual-1 >/dev/null; sleep .6; done
probe keyHeld 31 1 125 42 >/dev/null; sleep 1.2
# Those whose title bar other windows cover from end to end.
hidden() { facts | jq -c '[.[] | select(.minimized | not)] as $all | [range($all | length) as $i | $all[$i] as $w
    | select([range(1; 20)] | all(. as $n | ($w.x + $w.width * $n / 20) as $x | ($w.y + 15) as $y
        | any($all[$i + 1:][]; $x >= .x and $x < .x + .width and $y >= .y and $y < .y + .height))) | [$w.caption, $w.x, $w.y]]'; }
same() { board boardState | jq -c 'map(select(.output == "Virtual-1")) | {order: (map(select(.behind | not)) | sort_by(.drawn[0]) | map(.id)), stacks: (map(select(.behind or .stack > 1)) | map([.id, .behind]) | sort)}'; }
places() { board rail Virtual-1 | jq -c '{columns, runs}'; }
for turn in once twice; do
    had=$(same)
    effects unloadEffect kwin4_effect_kadunce; sleep 1.5
    effects loadEffect kwin4_effect_kadunce; sleep 3
    echo "$turn: $had"
    check "off and on again, $turn: every window has its own place" is "$(same)" "$had"
done
# Every one brought forward meanwhile, as from a dock, and on again: they stand
# as wide, and as many to a view, as they did.
had=$(same) stood=$(places)
effects unloadEffect kwin4_effect_kadunce; sleep 1.5
check "off: every title bar shows" is "$(hidden)" "[]"
check "and all are in reach" is "$(astray)" "[]"
for id in $(probe windowFacts | jq -r '.[] | select(.class == "unload-client" and (.minimized | not)) | .id'); do use "$id"; done
effects loadEffect kwin4_effect_kadunce; sleep 3
check "used while off: every window has its own place" is "$(same)" "$had"
check "and its own size" is "$(places)" "$stood"
echo "places: $stood"
check "one is a Stack" is "$(same | jq '.stacks | length')" 2
# One minimized as they go off is back where it was when it is woken.
order_() { same | jq -c .order; }
had=$(order_) one=$(idOf WVirtual-13)
probe minimizeWindow "$one" true >/dev/null; sleep 1
effects unloadEffect kwin4_effect_kadunce; sleep 1.5
effects loadEffect kwin4_effect_kadunce; sleep 3
check "minimized, it has no place" is "$(order_)" "$(jq -c --arg id "$one" 'map(select(. != $id))' <<<"$had")"
probe minimizeWindow "$one" false >/dev/null; sleep 1.2
check "woken after off and on, it is back where it was" is "$(order_)" "$had"

# 3. Off with both, then unplugged and plugged in.
effects unloadEffect kwin4_effect_kadunce; sleep 1.5
check "off with both: all in reach" is "$(astray)" "[]"
kscreen-doctor output.Virtual-1.disable >/dev/null 2>&1; sleep 2
kscreen-doctor output.Virtual-1.enable >/dev/null 2>&1; sleep 2
check "a display gone and back after: all in reach" is "$(astray)" "[]"
check "no two stand in the very same spot" is "$(facts | jq '[.[] | select(.minimized | not) | [.x, .y]] | group_by(.) | map(length) | max')" 1
check "each as a whole on its display" is "$(facts | jq -c --argjson all "$(screens)" '[.[] | . as $w | select(any($all[]; $w.x >= .x and $w.x + $w.width <= .x + .width + 1 and $w.y + $w.height <= .y + .height + 1) | not) | .caption]')" "[]"

if ((failures)); then echo "FAIL: board leave: $failures checks failed" >&2; exit 1; fi
echo 'PASS: cards off leaves every window in reach, whatever displays come and go'
