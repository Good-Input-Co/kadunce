#!/usr/bin/env bash
# What a person meets who never chose anything: every display has its Board as
# Kadunce starts, one that was switched off while there was a switch too, and
# windows already open have places on it. Nothing switches one off.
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
        echo "FAIL: board fresh: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(board boardState | jq -c '[.[] | {window, output, tier, behind, stack}]')"
    fi
}
is() { test "$1" = "$2"; }
on() { board boardState | jq --arg on "$1" '[.[] | select(.output == $on and (.behind | not))] | length'; }
# As someone left it who had tried the switch, before there was none.
kwriteconfig6 --file kaduncerc --group Board --key Virtual-1 false
kwriteconfig6 --file kaduncerc --group Board --key WholeViews false
kwriteconfig6 --file kaduncerc --group Board --key AnyDisplay false
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
for n in 1 2 3; do client titledCompanion "L$n" 500 400; sleep .5; probe sendCaptionToOutput "L$n" Virtual-0 >/dev/null; done
for n in 1 2 3; do client titledCompanion "R$n" 500 400; sleep .5; probe sendCaptionToOutput "R$n" Virtual-1 >/dev/null; done
sleep .5
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep 2.5
for output in Virtual-0 Virtual-1; do
    check "$output has a Board" is "$(board board "$output")" true
    check "$output: it holds the windows that were open" test "$(on "$output")" -ge 3
    check "$output: every view is whole, one window to each" is "$(board rail "$output" | jq '.view as $v | all(.columns[]; (.[1] - $v | fabs) < 2)')" true
done
check "it cannot be switched off" is "$(board setBoard Virtual-1 false | cut -d: -f1) $(board board Virtual-1)" "refused true"
probe key 31 125 >/dev/null; sleep 1
check "Spread is its Board pulled back" is "$(board boardState | jq '[.[] | select(.spread)] | length > 2')" true
probe key 1 0 >/dev/null; sleep .8
client lateMaximizedCompanion 'Restores maximized' 2e8b57 500; sleep 2.2
check "an app that maximizes itself as it opens keeps to its place" is "$(board boardState | jq '[.[] | select(.fills)] | length')" 0
there=$(on Virtual-1)
kscreen-doctor output.Virtual-1.disable >/dev/null 2>&1; sleep 2.5
check "one unplugged: the other holds them all" test "$(on Virtual-0)" -ge 6
kscreen-doctor output.Virtual-1.enable >/dev/null 2>&1; sleep 3.5
check "plugged in: both have a Board again" is "$(on Virtual-1) $(board board Virtual-1)" "$there true"
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board fresh: $failures checks failed" >&2; exit 1; fi
echo 'PASS: every display has its Board from the start, with nothing chosen'
