#!/usr/bin/env bash
# What Settings offers for cards, chosen while every display has its Board as
# it comes: each choice changes what it says it changes.
#
# Needs the tablet fixture with three displays. Every check is reported, so a
# failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
source "$(dirname "${BASH_SOURCE[0]}")/carry-waits.bash"
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: board settings: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(board boardState | jq -c '[.[] | {window, id: .id[0:4], output, tier, behind, frame, fills}]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
of() { board boardState | jq -c --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
# Waits until the check given holds, fifteen seconds at most: a slow machine
# takes its time over what a fast one has done at once. What it waited for is
# checked by the check that follows.
until_so() { local end=$((SECONDS + 15)); until "$@" >/dev/null 2>&1 || (( SECONDS >= end )); do sleep .1; done; }
wide() { of "$1" '.frame[2] | round'; }
narrower() { test "$(wide "$1")" -le "$2"; }
as_wide() { is "$(wide "$1")" "$2"; }
there() { test -n "$(idOf "$1")"; }
stands() { is "$(of "$(idOf "$1")" .output)" "\"$2\""; }
open() {
    client titledCompanion "$1" 500 400; sleep .8; until_so there "$1"
    probe sendCaptionToOutput "$1" "$2" >/dev/null; sleep 1.2; until_so stands "$1" "$2"
}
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

# Space between.
open 'Set A' Virtual-1; a=$(idOf 'Set A')
narrow=$(of "$a" '.frame[2] | round')
set_gutter 30; sleep .5
until_so narrower "$a" $((narrow - 36))
check "the space between: 20 px more at each side" test "$(of "$a" '.frame[2] | round')" -le $((narrow - 36))
set_gutter 10; sleep .5
until_so as_wide "$a" "$narrow"

# New apps open.
kad setDisplaySizing Virtual-1 solo; sleep .5
open 'Set B' Virtual-1; b=$(idOf 'Set B')
until_so as_wide "$b" "$narrow"
check "Single: the next one has the whole display" is "$(of "$b" '.frame[2] | round')" "$narrow"
kad setDisplaySizing Virtual-1 connected; sleep .5
probe activateWindowId "$b" >/dev/null; sleep .8
open 'Set C' Virtual-1; c=$(idOf 'Set C')
until_so narrower "$c" $((narrow * 2 / 3 - 1))
check "Side by side: the next one stands beside it" test "$(of "$c" '.frame[2] | round')" -lt $((narrow * 2 / 3))
kad setDisplaySizing Virtual-1 ''; sleep .5

# Where cards go, each display in turn while the third is unplugged: a pair
# and a Stack there go to the one chosen, still a pair and a Stack.
kad setDisplaySizing Virtual-2 connected; sleep .5
for title in 'Set E' 'Set F' 'Set G'; do open "$title" Virtual-2; done
e=$(idOf 'Set E'); f=$(idOf 'Set F'); g=$(idOf 'Set G')
probe activateWindowId "$g" >/dev/null; sleep .7
probe keyHeld 31 1 125 42 >/dev/null; sleep 1.2
shape() { board boardState | jq -c --arg e "$e" --arg f "$f" --arg g "$g" '
    [.[] | select(.id == $e or .id == $f or .id == $g)] | [([.[].output] | unique | join(" ")), ([.[] | select(.behind)] | length)]'; }
check "a Stack beside a card there" is "$(shape)" '["Virtual-2",1]'
for chosen in Virtual-1 Virtual-0; do
    kad setSpreadDisplay $chosen; sleep .8
    kscreen-doctor output.Virtual-2.disable >/dev/null 2>&1; sleep 3
    check "unplugged: all three are on $chosen, the Stack whole" is "$(shape)" "[\"$chosen\",1]"
    kscreen-doctor output.Virtual-2.enable >/dev/null 2>&1; sleep 4
    check "plugged in: they are back, the Stack whole" is "$(shape)" '["Virtual-2",1]'
done
# Moved on to the third display by hand, a card stays there when a display
# changes later.
kad setSpreadDisplay Virtual-0; sleep .8
kscreen-doctor output.Virtual-2.disable >/dev/null 2>&1; sleep 3
probe sendCaptionToOutput 'Set E' Virtual-1 >/dev/null; sleep 1.5
check "one is moved on to the third display" is "$(of "$e" .output)" '"Virtual-1"'
kscreen-doctor output.Virtual-1.scale.1.25 >/dev/null 2>&1; sleep 2.5
check "and stays there as that display changes" is "$(of "$e" .output)" '"Virtual-1"'
kscreen-doctor output.Virtual-1.scale.1 >/dev/null 2>&1; sleep 2
kscreen-doctor output.Virtual-2.enable >/dev/null 2>&1; sleep 4
for title in 'Set E' 'Set F'; do [[ $(of "$(idOf "$title")" .output) == '"Virtual-2"' ]] || { probe sendCaptionToOutput "$title" Virtual-2 >/dev/null; sleep 1.2; }; done
# The one chosen, unplugged itself: its cards go to one of the others.
kad setSpreadDisplay Virtual-2; sleep .8
kscreen-doctor output.Virtual-2.disable >/dev/null 2>&1; sleep 3
check "the one chosen unplugged: they are together on another" is "$(shape | sed 's/Virtual-[01]/other/')" '["other",1]'
kscreen-doctor output.Virtual-2.enable >/dev/null 2>&1; sleep 4
check "plugged in: they are back there too" is "$(shape)" '["Virtual-2",1]'
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board settings: $failures checks failed" >&2; exit 1; fi
echo 'PASS: each choice Settings offers for cards does what it says on a Board'
