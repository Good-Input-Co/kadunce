#!/usr/bin/env bash
# The mouse wheel on a long Board, in Spread and out of it, on both displays:
# notches turned apart move one book each, and a quick spin moves the books
# its count and the Board's length say (WheelSpin.h). It stops at each end.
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
        echo "FAIL: board wheel: $name: $*" >&2; failures=$((failures + 1))
        echo "rail $(board rail "$on" | jq -c '{offset, view, columns: [.columns[][0]], runs}')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
# The book at the left of the view, from 0; null between two.
first() { board rail "$on" | jq '. as $r | [.columns[][0]] | map((. - $r.offset | fabs) < 3) | index(true)'; }
# The books left of the middle in Spread, whichever way it is pulled back.
before() { board boardState | jq --arg on "$on" --argjson c "$cx" '[.[] | select(.output == $on and .drawn[0] + .drawn[2] / 2 < $c)] | length'; }
back() { for i in {1..5}; do probe wheel -5 >/dev/null; sleep .45; done; sleep .5; }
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
client hideMain; sleep .5
for on in Virtual-0 Virtual-1; do board setBoard "$on" true >/dev/null; kad setDisplaySizing "$on" connected >/dev/null; done
for on in Virtual-1 Virtual-0; do
    read -r mx my mw mh < <(kad workspaceContext | jq -r --arg on "$on" '.displayContext.displays[] | select(.name == $on) | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
    cx=$((mx + mw / 2)) cy=$((my + mh / 2))
    probe pointer "$cx" "$cy" >/dev/null
    for n in {01..12}; do client titledCompanion "$on-$n" 240 160; sleep .5; done; sleep 1
    check "$on: twelve books" is "$(board rail "$on" | jq '.columns | length')" 12
    # Beside the cards no key is needed.
    probe pointer $((mx + 2)) "$cy" >/dev/null; sleep .2
    back
    check "$on: a spin back ends at the first book" is "$(first)" 0
    # The last view shows the last two books, so ten is the end.
    for spin in "1 1" "2 1" "3 3" "4 6" "5 8" "9 10"; do
        read -r notches books <<<"$spin"
        probe wheel "$notches" >/dev/null; sleep 1
        check "$on: $notches quick notches move $books" is "$(first)" "$books"
        back
    done
    for i in 1 2 3 4 5; do probe wheel 1 >/dev/null; sleep .32; done; sleep .6
    check "$on: five apart move five" is "$(first)" 5
    probe wheel 4 >/dev/null; probe wheel -1 >/dev/null; sleep 1
    check "$on: turned back in the middle of it, one back" is "$(first)" 9
    probe pointer "$cx" "$cy" >/dev/null; probe key 31 125 >/dev/null; sleep 1.2
    back; start=$(before)
    for spin in "1 1" "2 1" "3 3" "4 6" "9 10"; do
        read -r notches books <<<"$spin"
        probe wheel "$notches" >/dev/null; sleep 1
        check "$on: in Spread, $notches quick notches move $books" is "$(($(before) - start))" "$books"
        back
    done
    probe key 1 0 >/dev/null; sleep .8
done
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board wheel: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a notch of the wheel moves a Board one book, and a long quick spin across it all'
