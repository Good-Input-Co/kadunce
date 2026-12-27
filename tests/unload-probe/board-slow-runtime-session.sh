#!/usr/bin/env bash
# A card whose place grows while its application is slow to draw, or has
# stopped: it stays where it is for a moment, goes to its place no larger than
# it is, and grows from there once its window has, however late. One set down in
# front of its neighbour does the same, and that one never stretches behind it.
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
        echo "FAIL: board slow: $on: $name: $*" >&2; failures=$((failures + 1))
        echo "row $(row) drawn $(others '') rail $(board rail "$on" | jq -c '{offset, view, columns, runs}')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
use() { probe activateWindowId "$1" >/dev/null; sleep .8; }
open() { client titledCompanion "$1" 240 160; sleep 1.2; }
# The cards from the left, by name.
row() { board boardState | jq -r --arg on "$on" --argjson names "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" \
    '[.[] | select(.output == $on and (.behind | not) and $names[.id]) | {name: $names[.id], x: .drawn[0]}] | sort_by(.x) | map(.name) | join("")'; }
# Left and right of every card but one, from the left.
others() { board boardState | jq -c --arg on "$on" --arg but "$1" '[.[] | select(.output == $on and (.behind | not) and .id != $but) | [.drawn[0], .drawn[0] + .drawn[2]]] | sort_by(.[0])'; }
at() { board boardState | jq -r --arg id "$1" 'first(.[] | select(.id == $id)) | .drawn | "\(.[0] + .[2] / 2 | floor) \(.[1] + .[3] / 2 | floor)"'; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill -CONT ${slow_pid:-} 2>/dev/null; kill "$client_pid" ${slow_pid:-} 2>/dev/null || true' EXIT
sleep 1
client hideMain; sleep .6

# Each place and width it is drawn at, for a time, and where its window takes
# its clicks: "[ms, left, width, window left, window width]" a line.
watch() {
    local began now; began=$(date +%s%3N)
    while now=$(($(date +%s%3N) - began)); ((now < $2)); do
        board boardState | jq -c --arg id "$1" --argjson t "$now" 'first(.[] | select(.id == $id)) | [$t, (.drawn[0] | round), (.drawn[2] | round), (.frame[0] | round), (.frame[2] | round)]'
    done
}
# Whether it was seen between the two widths on its way from one to the other,
# or no look can have fallen there: each is stamped as it is asked for, and has
# been answered by the next.
grows() {
    jq -e --argjson least "$1" --argjson most "$2" '. as $s | any(.[2] > $least and .[2] < $most)
        or (last[2] >= $most and all(range(1; length - 1);
            $s[. - 1][2] > $least or $s[.][2] < $most or $s[. + 1][0] - $s[. - 1][0] > 120))' <<<"$way"
}
for on in Virtual-0 Virtual-1; do
    read -r mx my mw mh < <(kad workspaceContext | jq -r --arg on "$on" '.displayContext.displays[] | select(.name == $on) | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
    probe pointer $((mx + mw / 2)) $((my + mh / 2)) >/dev/null
    check "it takes a Board" is "$(board setBoard "$on" true)" on; sleep .4
    for pause in 0.2 2.2; do
        open Near
        "${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" --opened slow.app Slow &
        slow_pid=$!; sleep 1.6
        id=$(idOf Slow) near=$(idOf Near)
        # Set beside the other, on its right.
        probe activateWindowId "$near" >/dev/null; sleep .8
        read -r x y < <(board boardState | jq -r --arg id "$near" 'first(.[] | select(.id == $id)) | .drawn | "\(.[0] + .[2] * .92 | floor) \(.[1] + .[3] / 2 | floor)"')
        app=$(kad workspaceContext | jq -r --arg id "$id" 'first(.applications[] | select(.windowId == $id)) | .appId')
        board carryApplication "$app" "$id" >/dev/null; kad aimPlacement "$x" "$y" >/dev/null; sleep .1
        kad placeApplication "$app" "$id" "$x" "$y" "drop-$RANDOM" >/dev/null; sleep 1.4
        read -r left wide < <(board boardState | jq -r --arg id "$id" 'first(.[] | select(.id == $id)) | .drawn | "\(.[0] | round) \(.[2] | round)"')
        check "two halves, the slow one on the right" test "$left" -gt $((mx + mw / 3)) -a "$wide" -lt $((mw * 2 / 3))
        kill -STOP "$slow_pid"
        client closeCompanion Near
        (sleep "$pause"; kill -CONT "$slow_pid") &
        waits=$!
        way=$(watch "$id" 3600 | jq -sc .)
        wait "$waits"
        echo "$on: stopped for $pause s: $(jq -c 'reduce .[] as $s ([]; if last[1:] == $s[1:] then . else . + [$s] end)' <<<"$way")"
        check "while it stays, its window is where it is drawn" jq -e --argjson x "$left" 'map(select(.[0] < 300 and .[1] == $x and .[4] == .[2])) | length > 0 and all(.[3] == $x)' <<<"$way"
        check "and is at its place in the end" jq -e --argjson x "$mx" 'last | .[3] == .[1] and .[3] < $x + 30' <<<"$way"
        check "it never narrows as it grows" jq -e '. as $s | [range(1; length)] | all($s[.][2] >= $s[. - 1][2] - 1)' <<<"$way"
        check "it grows, and does not jump" grows $((wide + 20)) $((mw * 9 / 10))
        check "and has all of the view" jq -e --argjson w "$mw" 'last[2] > $w * .9' <<<"$way"
        if [[ $pause == 0.2 ]]; then
            check "it stays until its window has drawn" jq -e --argjson x "$left" --argjson w "$wide" 'map(select(.[4] == $w)) | length > 0 and all(.[1] == $x)' <<<"$way"
        else
            check "its application stopped, it goes to its place as it is" jq -e --argjson x "$left" --argjson w "$wide" 'map(select(.[0] > 1000 and .[0] < 1900)) | length > 0 and all(.[1] < $x - 100 and (.[2] - $w | fabs) < 3)' <<<"$way"
        fi
        kill "$slow_pid"; wait "$slow_pid" 2>/dev/null; slow_pid=; sleep .8
        for hand in Slow Near; do
            other=Near; [[ $hand == Slow ]] || other=Slow
            open Near
            "${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" --opened slow.app Slow &
            slow_pid=$!; sleep 1.6
            id=$(idOf Slow) near=$(idOf Near)
            probe activateWindowId "$near" >/dev/null; sleep .8
            read -r x y < <(board boardState | jq -r --arg id "$near" 'first(.[] | select(.id == $id)) | .drawn | "\(.[0] + .[2] * .92 | floor) \(.[1] + .[3] / 2 | floor)"')
            app=$(kad workspaceContext | jq -r --arg id "$id" 'first(.applications[] | select(.windowId == $id)) | .appId')
            board carryApplication "$app" "$id" >/dev/null; kad aimPlacement "$x" "$y" >/dev/null; sleep .1
            kad placeApplication "$app" "$id" "$x" "$y" "drop-$RANDOM" >/dev/null; sleep 1.4
            read -r x y < <(probe titleBarOf "$(idOf "$hand")" | jq -r '"\(.x | floor) \(.y | floor)"')
            read -r ox oy < <(at "$(idOf "$other")")
            probe pointer "$x" "$y" >/dev/null; sleep .2
            probe contactButton true >/dev/null; sleep .15
            probe contactMotion $((x + 40)) $((y + 20)) >/dev/null; sleep .15
            probe contactMotion $(((x + ox) / 2)) $(((y + oy) / 2)) >/dev/null; sleep .1
            probe contactMotion "$ox" "$oy" >/dev/null; sleep .05
            probe contactMotion $((ox + 2)) "$oy" >/dev/null; sleep 1
            kill -STOP "$slow_pid"
            (sleep "$pause"; kill -CONT "$slow_pid") &
            waits=$!
            probe contactButton false >/dev/null
            began=$(date +%s%3N)
            while now=$(($(date +%s%3N) - began)); ((now < 3600)); do
                board boardState | jq -c --arg id "$id" --argjson t "$now" 'first(.[] | select(.id == $id)) | [$t, (.drawn[0] | round), (.drawn[2] | round), (.frame[2] | round), .behind]'
            done >"$XDG_RUNTIME_DIR/under"
            wait "$waits"
            way=$(jq -sc . "$XDG_RUNTIME_DIR/under")
            echo "$on: $hand set down in front, stopped for $pause s: $(jq -c 'reduce .[] as $s ([]; if last[1:] == $s[1:] then . else . + [$s] end)' <<<"$way")"
            check "$hand set down: the slow one is drawn no wider than its window" jq -e 'map(select(.[4] | not)) | all(.[2] <= .[3] + 2)' <<<"$way"
            [[ $hand == Slow ]] || check "set down in front of, it slides under as it is" jq -e --argjson x "$mx" --argjson w "$mw" 'map(select(.[1] > $x + 12)) | length > 0 and all(.[2] < $w * .55)' <<<"$way"
            check "$hand set down: and has all of the view in the end" jq -e --argjson w "$mw" --arg hand "$hand" 'last | .[2] > $w * .9 and .[4] == ($hand != "Slow")' <<<"$way"
            [[ $hand == Near ]] || check "set down, it grows once drawn, and does not jump" grows $((mw * 11 / 20)) $((mw * 9 / 10))
            client closeCompanion Near
            kill "$slow_pid"; wait "$slow_pid" 2>/dev/null; slow_pid=; sleep .8
        done
    done
done
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board slow: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a card grows once its window has drawn the size, from where it is'
