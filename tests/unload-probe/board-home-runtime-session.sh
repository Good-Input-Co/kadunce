#!/usr/bin/env bash
# A window that goes from one display's Board to another's and comes home has
# its old side and width again; the view it left closes up meanwhile. A place
# chosen by hand wins over the old one.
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
        echo "FAIL: board home: $name: $*" >&2; failures=$((failures + 1))
        echo "views $(views) rail $(board rail $at | jq -c '{offset, view, width, columns}')"
        echo "state $(board boardState | jq -c '[.[] | {window, id: .id[0:4], tier, behind, stack, drawn, frame, active}]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
app() { kad workspaceContext | jq -r --arg id "$1" "first(.applications[] | select(.windowId == \$id)) | $2"; }
of() { board boardState | jq -c --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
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
# Where the view is, counted from 0: at every book of a run with others beside
# it to fill the screen; null between two of those.
shown() {
    board rail $at | jq '. as $r | [.runs | foreach .[] as $n (0; . + $n; [. - $n, .])]
        | [.[] | $r.columns[.[0]:.[1]] as $run | if ($run | length) == 1 then $run[0][0] + $run[0][1] / 2 - $r.view / 2
               else $run[][0] | select(. == $run[0][0] or . + $r.view <= $run[-1][0] + $run[-1][1] + 3) end]
        | map((. - $r.offset | fabs) < 3) | index(true)'
}
# The widths of the books, as shares of the screen.
widths() { board rail $at | jq -c '.view as $v | [.columns[] | .[1] / $v * 100 | round]'; }
whole() { test "$(shown)" != null; }
open() { client titledCompanion "$1" 240 160; sleep 1.2; }
carry() { board carryApplication "$app" "$1" >/dev/null; }
drop() { carry "$1"; kad aimPlacement "$2" "$3" >/dev/null; sleep .1; kad placeApplication "$app" "$1" "$2" "$3" "drop-$RANDOM"; sleep 1.4; }
spot() { of "$1" .drawn | jq -r --argjson x "$2" --argjson y "$3" '"\(.[0] + .[2] * $x | floor) \(.[1] + .[3] * $y | floor)"'; }
send() { probe sendCaptionToOutput "$1" "$2" >/dev/null; sleep 1.6; }
there() { at=Virtual-0; views; at=Virtual-1; }
kwriteconfig6 --file kaduncerc --group Board --key WholeViews true
kwriteconfig6 --file kaduncerc --group Board --key AnyDisplay true
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
read -r mx my mw mh < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-1") | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
probe minimizeWindow "$(probe windowFacts | jq -r 'first(.[] | select(.class == "unload-client")) | .id')" true >/dev/null; sleep .6
for output in Virtual-0 Virtual-1; do check "$output takes a Board" is "$(board setBoard "$output" true)" on; done
cx=$((mx + mw / 2)) cy=$((my + mh / 2))
probe pointer "$cx" "$cy"
for title in A B C; do open "$title"; done
a=$(idOf A) b=$(idOf B) c=$(idOf C); app=$(app "$a" .appId)
for title in A B C; do [[ $(app "$(idOf "$title")" .output) == Virtual-1 ]] || send "$title" Virtual-1; done
# This size opens one to a view, so the pair is made by hand.
use "$a"; drop "$b" $((mx + mw - 4)) "$cy"
check "a pair, and one alone" is "$(views)" "A,B|C"
use "$a"; read -r x y < <(spot "$a" 1 .5)
probe pointer $((x + 5)) "$y" >/dev/null; sleep .3
probe contactButton true >/dev/null; sleep .2
probe contactMotion $((x + mw / 20)) "$y" >/dev/null; sleep .2
probe contactMotion $((x + mw / 8)) "$y" >/dev/null; sleep .4
probe contactButton false >/dev/null; sleep 1
sized=$(widths)
check "the pair is uneven" jq -en --argjson w "$sized" '$w[0] > 55 and $w[0] + $w[1] > 98'

# 1. Away, its view closes up; there it has a view of its own.
send A Virtual-0
echo "sent: here $(views) $(widths), there $(there)"
check "gone: the one left fills the view" is "$(views) $(widths)" "B|C [100,100]"
check "gone: it is there, at that display's size" is "$(there)" "A"
# 2. Home again, its old side and width.
send A Virtual-1
echo "home: $(views) $(widths)"
check "home: its side and its width" is "$(views) $(widths)" "A,B|C $sized"
check "home: none is left there" is "$(there)" ""
# 3. Both gone, each home in the other order.
send A Virtual-0; send B Virtual-0
echo "both: here $(views), there $(there)"
check "both gone: their view is gone" is "$(views)" "C"
send B Virtual-1; send A Virtual-1
check "both home: as they were" is "$(views) $(widths)" "A,B|C $sized"
# 4. A place chosen by hand wins.
send A Virtual-0
use "$c"; read -r x y < <(spot "$c" .95 .5)
drop "$a" "$x" "$y"
echo "chosen: $(views)"
check "a chosen place wins over the old one" is "$(views)" "B|C,A"
# 5. Carried home by hand, its old place is offered first; carried on, others.
title_carry() {
    local x y at_x at_y
    read -r x y <<<"$(probe titleBarOf "$1" | jq -r '[.x, .y] | map(floor) | @tsv')"
    probe pointer "$x" "$y" >/dev/null; sleep .1
    probe contactButton true >/dev/null; sleep .15
    probe contactMotion $((x + 40)) $((y + 20)) >/dev/null; sleep .1
    shift
    for spot in "$@"; do read -r at_x at_y <<<"$spot"; probe contactMotion "$at_x" "$at_y" >/dev/null; sleep .3; done
    probe contactButton false >/dev/null; sleep 1.6
}
use "$b"; drop "$a" $((mx + 4)) "$cy"
if [[ $(views) != "A,B|C" ]]; then echo "FAIL: board home: the pair is not back: $(views)" >&2; failures=$((failures + 1)); fi
use "$a"; read -r x y < <(spot "$a" 1 .5)
probe pointer $((x + 5)) "$y" >/dev/null; sleep .3
probe contactButton true >/dev/null; sleep .2
probe contactMotion $((x + mw / 20)) "$y" >/dev/null; sleep .2
probe contactMotion $((x + mw / 8)) "$y" >/dev/null; sleep .4
probe contactButton false >/dev/null; sleep 1
sized=$(widths)
send A Virtual-0; use "$b"; use "$a"
title_carry "$a" "$((mx + 60)) $cy"
echo "let go as it came: $(views) $(widths), was $sized"
check "let go as it comes home: its old place and width" is "$(views) $(widths)" "A,B|C $sized"
send A Virtual-0; use "$b"; use "$a"
title_carry "$a" "$((mx + 60)) $cy" "$((mx + mw * 9 / 10)) $cy"
echo "carried on: $(views)"
check "carried on: the place under the hand" is "$(views)" "B,A|C"
# 6. Carried over the monitor, the wheel sizes it for the place there, be it
# empty or beside another; brought back over its own display it is as it was.
for name in A B C; do send "$name" Virtual-0; done
on_there() { of "$1" '[.output, (.frame[2] / '"$mw"' * 100 | round)]' | jq -r 'map(tostring) | join(" ")'; }
hold_over() { # window x y notches
    local x y i
    use "$1"; read -r x y <<<"$(probe titleBarOf "$1" | jq -r '[.x, .y] | map(floor) | @tsv')"
    probe pointer "$x" "$y" >/dev/null; sleep .1
    probe contactButton true >/dev/null; sleep .15
    probe contactMotion $((x + 40)) $((y + 20)) >/dev/null; sleep .1
    probe contactMotion "$2" "$3" >/dev/null; sleep .5
    for ((i = 0; i < $4; ++i)); do probe wheel 1 >/dev/null; sleep .2; done
}
echo "before: here $(views), there $(there)"
check "the monitor is empty" is "$(views)" ""
hold_over "$c" "$cx" "$cy" 6
probe contactButton false >/dev/null; sleep 1.6
read -r on w < <(on_there "$c"); echo "sized across, onto an empty display: $on $w"
check "sized across: on the empty display" is "$on" Virtual-1
check "sized across: narrower there" test "$w" -lt 80
check "sized across: no less than a third" test "$w" -gt 30
use "$b"; was=$(of "$b" '[.output, .frame]')
hold_over "$b" $((mx + 12)) "$cy" 3
probe contactMotion $((mx - mw / 2)) "$cy" >/dev/null; sleep .4
probe contactButton false >/dev/null; sleep 1.2
check "sized there and brought back: as it was" is "$(of "$b" '[.output, .frame]')" "$was"
hold_over "$b" $((mx + 12)) "$cy" 3
probe contactButton false >/dev/null; sleep 1.6
read -r on w < <(on_there "$b"); echo "sized across, beside another: $on $w, with $(on_there "$c")"
check "sized across: beside the one there" is "$on $(views)" "Virtual-1 B,C"
check "sized across: narrower than half" test "$w" -lt 48
# Carried over again, its old place there is offered first, and sized too.
was=$w; send B Virtual-0
hold_over "$b" $((mx + 40)) "$cy" 0
for i in 1 2 3; do probe wheel -1 >/dev/null; sleep .2; done
probe contactButton false >/dev/null; sleep 1.6
read -r on w < <(on_there "$b"); echo "sized at its old place: $on $w, was $was; $(views) $(widths)"
check "sized at its old place: there" is "$on $(views)" "Virtual-1 B,C"
check "sized at its old place: wider than it was" test "$w" -gt "$was"
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board home: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a window come home to its Board has its old place'
