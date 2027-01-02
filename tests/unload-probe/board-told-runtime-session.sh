#!/usr/bin/env bash
# What a Board as every display has it by default tells the rest of the
# desktop: the window that takes the keys as the one in use is minimized, the
# windows each display shows, for the panels, and Spread's chosen card, for a
# screen reader.
#
# Needs the tablet fixture, for its two displays. Every check is reported, so
# a failure does not hide the ones after it.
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
        echo "FAIL: board told: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(board boardState | jq -c '[.[] | {id: .id[0:4], output, tier, spread, behind, drawn}]')"
        echo "facts $(probe windowFacts | jq -c '[.[] | select(.normal) | [.id[0:4], .caption, .active, .minimized, .x, .y]]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
active() { probe windowFacts | jq -r 'first(.[] | select(.active)) | .caption'; }
# The windows standing on a display, by title, and those it is said to show.
stands() { jq -nr --argjson f "$(probe windowFacts)" --argjson b "$(board boardState)" --arg on "$1" \
    '[$b[] | select(.output == $on and .tier == "live" and (.behind | not)) | .id as $id | $f[] | select(.id == $id) | .caption] | sort | join(" ")'; }
shows() { jq -nr --argjson f "$(probe windowFacts)" --argjson c "$(kad workspaceContext)" --arg on "$1" \
    '[$c.displayContext.displays[] | select(.name == $on) | .shows[] as $id | $f[] | select(.id == $id) | .caption] | sort | join(" ")'; }
use() { probe activateWindowId "$(idOf "$1")" >/dev/null; sleep 1; }
minimize() { probe minimizeWindow "$(idOf "$1")" true >/dev/null; sleep 1.2; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client hideMain; sleep .4
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .8
for display in Virtual-0 Virtual-1; do kad setDisplaySizing "$display" solo >/dev/null; done; sleep .4
probe pointer 1900 400 >/dev/null
for title in Far Away; do client titledCompanion "$title" 400 300; sleep 1; done
probe pointer 600 400 >/dev/null
for title in One Two Three; do client titledCompanion "$title" 400 300; sleep 1; done

for display in Virtual-0 Virtual-1; do
    check "$display shows the one window in view" is "$(shows "$display")" "$(stands "$display")"
done
check "which is one" is "$(shows Virtual-0) $(shows Virtual-1)" "Three Away"
# The other display's view goes by with the keys left where they are.
signals=$(mktemp)
timeout 20 dbus-monitor --session "type='signal',member='workspaceContextChanged'" >"$signals" 2>/dev/null &
sleep .6
before=$(grep -c 'member=workspaceContextChanged' "$signals")
board page Virtual-1 -1 >/dev/null; sleep 1.2
check "the other display paged, the panels are told" test "$(grep -c 'member=workspaceContextChanged' "$signals")" -gt "$before"
check "that it shows the other window" is "$(shows Virtual-1) $(stands Virtual-1)" "Far Far"
rm -f "$signals"

use Two
minimize Two
check "the one in use minimized, one now in view has the keys" is "$(active)" "$(stands Virtual-0)"
next=$(active)
minimize "$next"
check "and again" is "$(active) $(stands Virtual-0)" "$(stands Virtual-0) $([[ $next == One ]] && echo Three || echo One)"
last=$(active)
use Far
minimize "$last"
check "one not in use minimized takes no keys from the one that is" is "$(active)" Far
use Two; use One; use Three
check "called back, the last one called has the keys" is "$(active)" Three
# With Plasma's desktop behind them, which KWin gives the keys to rather than
# to a window parked beyond every display.
client desktopSurface true; sleep 1
use Three
minimize Three
check "with a desktop behind, the one now in view has the keys" is "$(active)" "$(stands Virtual-0)"
minimize "$(active)"
check "and once more" is "$(active)" "$(stands Virtual-0)"
minimize "$(active)"
check "with none left, none has them" test -z "$(stands Virtual-0)$(active)"
use Two; use One; use Three
# A finger up from the desktop, bare beneath a dock, opens Spread, and gives
# the desktop the keys as it lands.
client dockSurface 56 16; sleep 1.2
swipe() { probe down 7 640 799 >/dev/null; sleep .1; for y in 700 600 500 400; do probe motion 7 640 $y >/dev/null; sleep .04; done; probe up 7 >/dev/null; sleep 1.2; }
opened() { board boardState | jq '[.[] | select(.output == "Virtual-0")] | any(.spread)'; }
use Two
swipe
check "a swipe up opens Spread" is "$(opened)" true
probe key 1 0 >/dev/null; sleep 1.2
check "closed as it was, the card has the keys again" is "$(opened) $(active)" "false Two"
swipe
probe key 28 0 >/dev/null; sleep 1.2
check "Enter opens the card that was in use" is "$(opened) $(active) $(stands Virtual-0)" "false Two Two"
# Taken there on purpose, the keys stay with one display's desktop as a card on
# another is minimized.
use Far
probe down 7 640 799 >/dev/null; sleep .05; probe up 7 >/dev/null; sleep .6
check "a tap on the desktop leaves no window in use" test -z "$(active)"
minimize Far
check "minimized on the other display, still none is" test -z "$(active)"
use Far
use Three
client closeTitled Three; sleep 1.4
check "the one in use closed, one now in view has the keys" is "$(active)" "$(stands Virtual-0)"
client titledCompanion Three 400 300; sleep 1
use Two; use One; use Three
kad showCardLine >/dev/null; sleep 1
minimize Three
check "minimized in Spread, Spread stays" is "$(board boardState | jq '[.[] | select(.output == "Virtual-0" and .spread)] | length > 0')" true
probe key 1 0 >/dev/null; sleep 1
use Three

probe spoken >/dev/null
kad showCardLine >/dev/null; sleep 1.2
heard=$(probe spoken)
check "Spread says it opened, and the card chosen" is "$heard" "Spread, unload-client, Three, 3 of 3"
# Where each card stands and which is chosen, for what points at one there, as
# the tour's ring does. Known by where a click on it lands.
told() { kad workspaceContext | jq -r --arg t "$1" "first(.applications[] | select(.title == \$t)) | $2"; }
check "every card says where Spread has it" is "$(kad workspaceContext | jq '[.applications[] | select(.output == "Virtual-0" and .spreadRect.width > 0)] | length')" 3
check "and the chosen one that it is" is "$(kad workspaceContext | jq -r '[.applications[] | select(.selected) | .title] | join(" ")')" Three
probe key 105 0 >/dev/null; sleep .8
heard=$(probe spoken)
check "a step says the next card" grep -Eq '^unload-client, (One|Two), 2 of 3$' <<<"$heard"
sleep .6
check "which is said once" test -z "$(probe spoken)"
probe key 1 0 >/dev/null; sleep 1
check "closed, it says no more of it" test -z "$(probe spoken | grep 'of 3')"
check "and no card says where Spread has it" is "$(kad workspaceContext | jq '[.applications[] | select(has("spreadRect") or has("selected"))] | length')" 0
# On a display that is not the card display, as on a computer with only a monitor.
use Far
probe spoken >/dev/null
probe pointer 1900 400 >/dev/null; sleep .1
probe key 31 125 >/dev/null; sleep 1.2
heard=$(probe spoken)
check "Spread on the other display says so too" grep -Eq '^Spread, unload-client, Far, [0-9] of [0-9]$' <<<"$heard"
probe key 1 0 >/dev/null; sleep 1
use Three
kad showCardLine >/dev/null; sleep 1.2
read -r x y < <(told Two '.spreadRect | "\([[.x + .width / 2, 20] | max, 1260] | min | floor) \(.y + .height / 2 | floor)"')
probe pointer "$x" "$y" >/dev/null; probe button true >/dev/null; sleep .1; probe button false >/dev/null; sleep 1.2
check "a click where it said Two stands opens Two" is "$(active)" Two
# Another workspace used meanwhile, the card come back to is the one in use.
desks() { qdbus6 --literal org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager.desktops | grep -o '[0-9a-f-]\{36\}'; }
goto_() { qdbus6 org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager.current "$1" >/dev/null; sleep 1; }
first=$(desks | head -1)
kscreen-doctor output.Virtual-1.disable >/dev/null 2>&1; sleep 2.5
for title in Far Away; do client closeTitled "$title"; sleep .6; done
qdbus6 org.kde.KWin /VirtualDesktopManager createDesktop 1 Second >/dev/null; sleep .4
second=$(desks | grep -v "$first" | head -1)
probe pointer 600 400 >/dev/null
use One; use Two
goto_ "$second"
client titledCompanion There 400 300; sleep 1
check "a window opened on the other workspace has the keys" is "$(active)" There
python3 "$(dirname "$0")/context-claimer.py" Virtual-0 4 >/dev/null 2>&1 & sleep 1
probe keyHeld 48 1 125 42 >/dev/null; sleep .4
check "with no card to pair it with, Meta+Shift+B says so" is "$(kad workspaceContext | jq -r '.notice.text')" "Nothing to pair it with"
wait $!
goto_ "$first"; sleep 1
check "back on the first, the card has them" is "$(active)" Two
minimize Two
check "and minimized there, the next has them" is "$(active)" Three
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board told: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a Board says which window is in use, in view and chosen'
