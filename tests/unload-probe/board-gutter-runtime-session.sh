#!/usr/bin/env bash
# The Board (BOARD.md): a click or tap in the outer gutter of a Board display,
# beside the first or last window wholly on screen, pages a screenful that
# way, as Meta and the wheel do. The gap between two windows pages nothing.
# The press is the Board's, so no window's invisible border behind it takes
# it.
#
# Needs the tablet fixture, whose second display can hold a Board. Every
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
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else echo "FAIL: board gutter: $name" >&2; failures=$((failures + 1)); fi
}
is() { test "$1" = "$2"; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
read -r mx my mw mh < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-1") | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
echo "monitor $mx $my ${mw}x$mh"
echo "board: $(board setBoard Virtual-1 true)"
probe pointer $((mx + mw / 2)) $((my + mh / 2))
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
for colour in 3b6ea5 a5523b 2c3e50 3ba56e 8a5ba5; do
    probe pointer $((mx + mw / 2)) $((my + mh / 2))
    client colouredCompanion "Board $colour" "$colour" 560 420
    sleep .7
done
sleep 1.5
live() { board boardState | jq -c '[.[] | select(.output == "Virtual-1" and .tier == "live") | .frame] | sort_by(.[0])'; }
start=$(live)
echo "live: $start"
check "the Board holds more than one screenful" is "$(board boardState | jq '[.[] | select(.output == "Virtual-1" and .tier != "live")] | length > 0')" true
# The gutter reaches the screen's edge, over a sliver of a column partly
# shown; the line between a sliver and a window is a divider, so the presses
# go at the edges themselves.
read -r gap mid < <(jq -r '"\(if length > 1 then (.[0][0] + .[0][2] + .[1][0]) / 2 | floor else -1 end) \(.[0][1] + .[0][3] / 2 | floor)"' <<<"$start")
left=$((mx + 3))
right=$((mx + mw - 3))
echo "left gutter $left, right gutter $right, gap $gap, at height $mid"
press() { probe pointer "$1" "$mid"; sleep .2; probe button true; sleep .08; probe button false; sleep 1.2; }
tap() { probe down "$2" "$1" "$mid"; sleep .06; probe up "$2"; sleep 1.2; }
if ((gap > 0)); then
    press "$gap"
    check "a click in the gap between two windows pages nothing" is "$(live)" "$start"
fi
# Whichever end the Board stands at, one side pages and the other is the end.
press "$right"
after=$(live)
if [[ $after == "$start" ]]; then
    press "$left"
    after=$(live)
    check "a click in the left gutter pages a screenful" test "$after" != "$start"
    tap "$right" 91
    check "a tap in the right gutter pages back" is "$(live)" "$start"
else
    check "a click in the right gutter pages a screenful" test "$after" != "$start"
    tap "$left" 91
    check "a tap in the left gutter pages back" is "$(live)" "$start"
fi
# Meta and two fingers page it the way they move, sideways as up and down.
swipe() { probe pointer $((mx + mw / 2)) $((my + mh / 2)); probe fingerSwipe "$1" "$2" "${3:-125}"; sleep 1.2; }
board goTo Virtual-1 0 >/dev/null; sleep .8
first=$(live)
swipe 20 4
second=$(live)
check "Meta and a sideways swipe pages the Board" test "$second" != "$first"
swipe -20 4
check "and pages it back the other way" is "$(live)" "$first"
swipe 4 20
check "up and down pages as before, one page a step" is "$(live)" "$second"
swipe -4 -20
check "and back" is "$(live)" "$first"
swipe 200 30
check "a long swipe pages once, as a short one does" is "$(live)" "$second"
swipe -200 -30
check "and once back" is "$(live)" "$first"
probe fingerSwipe 200 30 125; sleep .6; probe fingerSwipe -200 -30 125; sleep 1.2
check "one soon after another, the fingers lifted between, pages too" is "$(live)" "$first"
swipe 20 0 0
check "a sideways swipe with no key is the app's" is "$(live)" "$first"
# Meta let go after a turn is not Meta tapped by itself, which opens Search.
keys() { busctl --user call org.kde.kglobalaccel /kglobalaccel org.kde.KGlobalAccel "$@"; }
keys doRegister as 4 meta-alone tapped "Meta alone" Tapped
keys setShortcutKeys 'asa(ai)u' 4 meta-alone tapped "Meta alone" Tapped 1 4 $((0x10000000 | 0x01000022)) 0 0 0 6
gdbus monitor --session --dest org.kde.kglobalaccel >"$XDG_RUNTIME_DIR/taps" 2>&1 &
monitor_pid=$!
sleep .5
taps() { grep -c "globalShortcutPressed.*tapped" "$XDG_RUNTIME_DIR/taps"; }
probe key 125 0; sleep .4
check "Meta tapped by itself is heard" is "$(taps)" 1
swipe 20 4
check "Meta let go after a sideways swipe is not a tap" is "$(taps)" 1
swipe -4 -20
check "nor after up and down" is "$(taps)" 1
kill "$monitor_pid" 2>/dev/null
# A column partly shown has its line just inside the edge that pages: the
# pointer shows the page, as the press does.
shape() { probe pointer "$1" "$mid"; sleep .3; probe pointerShape; }
board goTo Virtual-1 0 >/dev/null; sleep .8
check "at the first column the right edge shows the page" is "$(shape "$right")" kadunce-page-right
board goTo Virtual-1 2 >/dev/null; sleep .8
check "further along the left edge does" is "$(shape "$left")" kadunce-page-left
if ((failures)); then echo "FAIL: board gutter: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a click or tap in a Board'"'"'s outer gutter pages a screenful, and the gap between windows does not'
