#!/usr/bin/env bash
# CARD-LIFECYCLE.md §4, Apps that size themselves, on a Board: such an app
# stands at its own size in the middle of its place, fills a place that is
# smaller, keeps a new size it gives itself, fills the screen by itself and
# comes back from it, and stands so beside another app.
#
# Needs the tablet fixture. Every check is reported, so a failure does not
# hide the ones after it.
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
        echo "FAIL: board own size: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(board boardState | jq -c '[.[] | {window, id: .id[0:4], output, tier, behind, drawn, frame, fills}]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
of() { board boardState | jq -c --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
frame() { of "$1" '.frame | map(round) | join(" ")' | tr -d '"'; }
# Where a window of that size stands in the whole view, under its title bar.
bar=36
middle() { echo "$((10 + (1260 - $1) / 2)) $((10 + (780 - $2 - bar) / 2)) $1 $(($2 + bar))"; }
use() { probe activateWindowId "$1" >/dev/null; sleep .9; }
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
kad setDisplaySizing Virtual-0 solo; sleep .5

geometry() { probe windowGeometry "$1" | jq -r '[.x, .y, .width] | map(round) | join(" ")'; }
front() { probe drawOrder | jq -r 'last(.[] | select(.caption == "Warning" or .caption == "Later")).caption'; }

# A warning from KDialog at sign-in, with no application behind it, before
# the first app.
client appCompanion org.kde.kdialog Warning 518 200; sleep 1.2; warning=$(idOf Warning)
client appCompanion later.app Later 300 200; sleep 1.6; later=$(idOf Later)
check "before the first app, a warning is no card" is "$(of "$warning" .tier)" ""
check "the first app opened, the warning stands in the middle still" is "$(geometry "$warning")" "381 $(((800 - 200 - bar) / 2)) 518"
check "and in front of the first app" is "$(front)" Warning
client closeTitled Warning; client closeTitled Later; sleep 1

# Smaller than its place, which is 1260 by 780 at 10, 10.
client rememberingCompanion Game 600 400 0; sleep 1.2; game=$(idOf Game); use "$game"
check "an ordinary app fills its place" is "$(frame "$game")" "10 10 1260 780"
check "it is chosen to size itself" is "$(kad setSizesItselfForWindow "$game" true)" true
sleep 1.2
check "chosen to, it stands at its own size in the middle at once" is "$(frame "$game")" "$(middle 600 400)"

# A new size of its own, as a game does when its resolution is changed.
client resizeCompanion Game 800 500; sleep 1.6
check "a size it gives itself is kept, in the middle" is "$(frame "$game")" "$(middle 800 500)"
client resizeCompanion Game 2000 1400; sleep 1.8
check "one larger than its place fills it" is "$(frame "$game")" "10 10 1260 780"
client resizeCompanion Game 800 500; sleep 1.8
check "smaller again, it is in the middle again" is "$(frame "$game")" "$(middle 800 500)"

# Full screen and maximized by itself.
client fullScreenCompanion Game true; sleep 1.5
check "full screen by itself, it has the whole screen" is "$(probe windowGeometry "$game" | jq -r '[.x, .y, .width, .height] | map(round) | join(" ")')" "0 0 1280 800"
client fullScreenCompanion Game false; sleep 1.8
check "out of it, it is back at its own size" is "$(frame "$game")" "$(middle 800 500)"
probe maximizeCaption Game >/dev/null; sleep 1.2
check "maximized, it fills the screen" is "$(of "$game" .fills)" true
probe restoreCaption Game >/dev/null; sleep 1.8
check "restored, it is back at its own size" is "$(frame "$game")" "$(middle 800 500)"

# One opened already larger than its place, and opened in full screen.
client rememberingCompanion Large 2000 1400 0; sleep 1.6; large=$(idOf Large); use "$large"
check "opened larger than its place, it fills it" is "$(frame "$large")" "10 10 1260 780"
use "$game"
check "gone to and back, the first kept its size" is "$(frame "$game")" "$(middle 800 500)"

# Beside another app.
client appCompanion other.app Other 300 200; sleep 1.2; other=$(idOf Other)
kad setSizesItselfForWindow "$other" false >/dev/null; sleep .5
client resizeCompanion Game 400 300; sleep 1.8
use "$other"; use "$game"
probe keyHeld 48 1 125 42 >/dev/null; sleep 1.6
read -r x y w h <<<"$(frame "$game")"
echo "beside: game $x $y $w $h, other $(frame "$other"), large $(frame "$large")"
check "beside another, it has its own size" is "$w $h" "400 $((300 + bar))"
check "in the middle of its half" test "$y" = 232 -a \( "$x" = 122 -o "$x" = 123 -o "$x" = 757 -o "$x" = 758 \)
client resizeCompanion Game 900 500; sleep 1.8
read -r x y w h <<<"$(frame "$game")"
check "wider than its half, it is as wide as that" test "$w" -lt 640 -a "$w" -gt 600 -a "$h" = $((500 + bar))
probe keyHeld 48 1 125 42 >/dev/null; sleep 1.8
check "alone again, it has all of its own size" is "$(frame "$game")" "$(middle 900 500)"

# In a Stack with one that fills its place: each has its own size in front.
use "$other"; use "$game"
probe keyHeld 31 1 125 42 >/dev/null; sleep 1.6
check "it is in a Stack with the other" is "$(of "$game" .stack) $(of "$other" .behind)" "2 true"
check "in front of its Stack, it has its own size" is "$(frame "$game")" "$(middle 900 500)"
check "the one behind it waits at the place's size" is "$(of "$other" '.frame[2:] | map(round) | join(" ")' | tr -d '"')" "1260 780"
probe key 15 125 >/dev/null; sleep 1.6
check "the Stack stepped, the other fills the place" is "$(frame "$other")" "10 10 1260 780"
probe key 15 125 >/dev/null; sleep 1.6
check "stepped back, it has its own size again" is "$(frame "$game")" "$(middle 900 500)"
probe keyHeld 22 1 125 42 >/dev/null; sleep 1.6

# Not chosen any more, it is an app like any other.
check "it is chosen not to" is "$(kad setSizesItselfForWindow "$game" false)" true
sleep 1.4
check "it fills its place again" is "$(frame "$game")" "10 10 1260 780"

# A warning from KDialog, with no application behind it, then another window.
client appCompanion org.kde.kdialog Warning 518 200; sleep 1.2; warning=$(idOf Warning)
check "a warning is no card" is "$(of "$warning" .tier)" ""
client appCompanion later.app Later 300 200; sleep 1.6; later=$(idOf Later)
echo "warning: $(probe windowGeometry "$warning" | tr '\n' ' ')"
check "a window opened after it, the warning stands in the middle still" is "$(geometry "$warning")" "381 $(((800 - 200 - bar) / 2)) 518"
check "and in front of it" is "$(front)" Warning
use "$later"
check "the other one in use, it is in front still" is "$(front)" Warning

# In Spread the one that sizes itself is marked at its card's top right.
mark() {
    local at
    read -ra at < <(kad workspaceContext | jq -r --arg id "$1" 'first(.applications[] | select(.windowId == $id)) | .spreadRect | "\(.x + .width - 34 | floor) \(.y + 4 | floor)"')
    python3 "$(dirname "$0")/capture-band.py" "${at[@]}" 30 30 2e2e2e
}
kad showCardLine >/dev/null; sleep 1.2
use "$later"; kad showCardLine >/dev/null; sleep 1.2
check "in Spread, an ordinary app has no mark" test "$(mark "$later")" = 0.000
probe key 1 0 >/dev/null; sleep .8
check "chosen to size itself" is "$(kad setSizesItselfForWindow "$later" true)" true
kad showCardLine >/dev/null; sleep 1.2
marked=$(mark "$later")
check "in Spread, one that sizes itself is marked" test "${marked:-0.000}" != 0.000
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board own size: $failures checks failed" >&2; exit 1; fi
echo 'PASS: an app that sizes itself has its own size on a Board'
