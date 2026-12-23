#!/usr/bin/env bash
# A Board whose views are always whole ([Board] WholeViews), rearranged by
# hand: a window carried by its title bar to a side edge pairs with the view
# there, held there it turns the view, over a card's middle it trades places
# or stacks, and Spread and an application let go over the Board do the same.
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
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: board books by hand: $name: $*" >&2; failures=$((failures + 1))
        echo "views $(views) rail $(board rail Virtual-1 | jq -c '{offset, view, width, columns}')"
        echo "state $(board boardState | jq -c '[.[] | {window, id: .id[0:4], tier, behind, stack, drawn, frame, active}]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
app() { kad workspaceContext | jq -r --arg id "$1" "first(.applications[] | select(.windowId == \$id)) | $2"; }
of() { board boardState | jq -c --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
use() { probe activateWindowId "$1" >/dev/null; sleep .8; }
# Every run from the left, "A,B,C|D/E": books apart by commas, and the windows
# of one book, from the top, by strokes.
views() {
    board boardState | jq -r --argjson rail "$(board rail Virtual-1)" --argjson x "$mx" \
        --argjson names "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" '
        [.[] | select(.output == "Virtual-1" and (.behind | not))
            | {name: $names[.id], at: (.drawn[0] + .drawn[2] / 2 - $x + $rail.offset), top: .drawn[1]}] as $all
        | [$rail.columns[] | . as $c | [$all[] | select(.at >= $c[0] and .at < $c[0] + $c[1])] | sort_by(.top) | map(.name) | join("/")] as $books
        | [$rail.runs | foreach .[] as $n (0; . + $n; $books[. - $n:.] | join(","))] | join("|")'
}
# Where the view is, counted from 0: at every book of a run with others beside
# it to fill the screen; null between two of those.
shown() {
    board rail Virtual-1 | jq '. as $r | [.runs | foreach .[] as $n (0; . + $n; [. - $n, .])]
        | [.[] | $r.columns[.[0]:.[1]] as $run | if ($run | length) == 1 then $run[0][0] + $run[0][1] / 2 - $r.view / 2
               else $run[][0] | select(. == $run[0][0] or . + $r.view <= $run[-1][0] + $run[-1][1] + 3) end]
        | map((. - $r.offset | fabs) < 3) | index(true)'
}
# The widths of the books, as shares of the screen.
widths() { board rail Virtual-1 | jq -c '.view as $v | [.columns[] | .[1] / $v * 100 | round]'; }
whole() { test "$(shown)" != null; }
open() { client titledCompanion "$1" 240 160; sleep 1.2; }
carry() { board carryApplication "$app" "$1" >/dev/null; }
aim() { kad aimPlacement "$1" "$2"; }
drop() { carry "$1"; aim "$2" "$3" >/dev/null; sleep .1; kad placeApplication "$app" "$1" "$2" "$3" "drop-$RANDOM"; sleep 1.2; }
at() { of "$1" .drawn | jq -r --argjson x "$2" --argjson y "$3" '"\(.[0] + .[2] * $x | floor) \(.[1] + .[3] * $y | floor)"'; }
kwriteconfig6 --file kaduncerc --group Board --key WholeViews true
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
open T
board setBoard Virtual-1 true >/dev/null
cx=$((mx + mw / 2)) cy=$((my + mh / 2))
probe pointer "$cx" "$cy"

title_of() { probe titleBarOf "$1" | jq -r '"\(.x | floor) \(.y | floor)"'; }
# Carried by its title bar to a point, and let go after $4 s there.
carry_to() {
    local x y
    read -r x y < <(title_of "$1")
    probe pointer "$x" "$y" >/dev/null; sleep .2
    probe contactButton true >/dev/null; sleep .15
    probe contactMotion $((x + 40)) $((y + 20)) >/dev/null; sleep .15
    probe contactMotion $(((x + $2) / 2)) $(((y + $3) / 2)) >/dev/null; sleep .1
    probe contactMotion "$2" "$3" >/dev/null; sleep "$4"
    [[ ${5:-} == held ]] && return
    probe contactButton false >/dev/null; sleep 1.2
}
for title in A B C D; do open "$title"; probe serverDecorate "$(idOf "$title")" >/dev/null; done
sleep .6
t=$(idOf T) a=$(idOf A) b=$(idOf B) c=$(idOf C) d=$(idOf D); app=$(app "$a" .appId)
check "four in a row" is "$(views)" "A,B,C,D"

# Held low over the left book of the end of the row, which would close up
# without the one in hand, that book keeps its place under it.
stood=$(of "$c" '.seen[0] | round'); full=$(of "$c" '.drawn[3]')
read -r x y < <(at "$c" .5 .85)
carry_to "$d" "$x" "$y" .7 held
check "held low over a book, that one gives half" test "$(jq -n "$(of "$c" '.seen[3]') < $full * .7")" = true
check "and stays where it stood" is "$(of "$c" '.seen[0] | round')" "$stood"
probe contactMotion $((mx + mw - 6)) "$cy" >/dev/null; sleep .1
probe contactButton false >/dev/null; sleep 1.2
check "let go at the edge it came from: four in a row" is "$(views)" "A,B,C,D"

# 1. Let go soon at a side edge, it takes that side of the view.
carry_to "$d" $((mx + 6)) "$cy" .15
check "edge, let go soon: that side of the view" is "$(views) $(shown)" "A,B,D,C 2"
check "and whole" whole

# 2. Held there, the view turns; a full one turned to gives it its own.
carry_to "$d" $((mx + 6)) "$cy" .75 held
check "edge, held: the view turns by one" is "$(shown)" 1
probe contactMotion $((mx + mw / 2)) $((my + 1)) >/dev/null; sleep .2
probe contactButton false >/dev/null; sleep 1.2
check "let go at the top there: a view of its own, after it" is "$(views) $(shown)" "A,B,C|D 2"

# 3. A side of a card, a middle let go soon, and a middle rested on.
use "$c"; probe pointer "$cx" "$cy" >/dev/null
carry_to "$c" $((mx + 6)) "$cy" .75 held
read -r x y < <(at "$a" .95 .5)
probe contactMotion "$x" "$y" >/dev/null; sleep .3
probe contactButton false >/dev/null; sleep 1.2
check "turned to, then a card's side: beside it" is "$(views)" "A,C,B|D"
read -r x y < <(at "$a" .5 .5)
carry_to "$c" "$x" "$y" .1
check "a middle, let go soon: they trade places" is "$(views)" "C,A,B|D"
read -r x y < <(at "$a" .5 .5)
carry_to "$c" "$x" "$y" 1.6
check "a middle, rested on: a Stack, in its place" is "$(views) $(of "$c" .stack)" "C,B|D 2"
probe keyHeld 22 1 125 42 >/dev/null; sleep 1.2
check "pulled out of it: both in the view again" is "$(views) $(of "$c" .stack)" "A,C,B|D 1"
check "and whole" whole

# 4. One of two books is minimized and brought back.
use "$a"; stood=$(views)
probe minimizeWindow "$a" true >/dev/null; sleep 1
check "one minimized: the next two fill the view" is "$(views) $(widths)" "C,B|D [50,50,100]"
probe minimizeWindow "$a" false >/dev/null; sleep 1.2
check "back" is "$(views)" "$stood"

# 5. In Spread a card let go at another's side is beside it.
probe pointer "$cx" "$cy" >/dev/null; probe key 31 125 >/dev/null; sleep 1
check "Spread shows the Board" is "$(board boardState | jq 'all(.[]; .output != "Virtual-1" or .spread)')" true
read -r x y < <(at "$b" .5 .5); read -r tx ty < <(at "$d" .95 .5)
probe pointer "$x" "$y" >/dev/null; sleep .2
probe contactButton true >/dev/null; sleep .8
probe contactMotion $((x + 30)) $((y + 10)) >/dev/null; sleep .15
probe contactMotion $(((x + tx) / 2)) "$ty" >/dev/null; sleep 2.5
# The row has slid along to its end: the outer side of the last card.
read -r tx ty < <(at "$d" .84 .5)
# Let go at once: that near the left side, the row slides for a hand that stays.
probe contactMotion "$tx" "$ty" >/dev/null; sleep .1
probe contactButton false >/dev/null; sleep 1
probe key 1 0 >/dev/null; sleep 1.2
echo "after Spread: $(views)"
check "carried in Spread: nothing is lost" is "$(views | tr ',/|' '\n\n\n' | sort | tr -d '\n')" ABCD
check "it stands beside the other" is "$(views)" "A,C|D,B"
check "out of Spread, whole" whole

# 6. A view goes or comes back somewhere else: this one stays on the screen.
use "$b"
check "in the last view" is "$(shown)" 1
for id in "$a" "$c"; do probe minimizeWindow "$id" true >/dev/null; sleep 1; done
check "the first view gone, the last stays on the screen" is "$(views) $(shown)" "D,B 0"
for id in "$a" "$c"; do probe minimizeWindow "$id" false >/dev/null; sleep 1.2; done
check "and comes back to its own place" is "$(views)" "A,C|D,B"

# 7. An application let go at a card's side opens there.
use "$a"; stood=$(views)
read -r x y < <(at "$a" .95 .5)
carry ''; aim "$x" "$y" >/dev/null; sleep .6
check "the card there makes the room it will give" jq -en --argjson s "$(of "$a" .seen)" --argjson all "$mw" '($s[2] / $all - .5 | fabs) < .02'
kad placeApplication "$app" '' "$x" "$y" "drop-1" >/dev/null
client titledCompanion N 240 160; sleep 1.6
check "opened where it was let go" is "$(views)" "${stood/A/A,N}"
check "in use" is "$(app "$(idOf N)" .focused)" true
echo "opened: $(views)"

# 8. An app comes to need more than its book.
use "$d"
client companionMinimumSize D $((mw * 6 / 10)) 400 >/dev/null; sleep 1.5
check "needs more: the wider part" is "$(views) $(widths | jq -c '.[3] >= 60 and .[3] + .[4] == 100')" "A,N,C|D,B true"
client companionMinimumSize B $((mw * 6 / 10)) 400 >/dev/null; sleep 1.5
check "both need more: a view each" is "$(views)" "A,N,C|D|B"
check "the one in use is still on the screen" is "$(of "$d" .tier) $(app "$d" .focused)" '"live" true'

# 9. One from the other display takes its place, and nothing else moves.
use "$a"; read -r x y < <(at "$a" 1 .5)
probe pointer $((x + 5)) "$y" >/dev/null; sleep .3
probe contactButton true >/dev/null; sleep .2
probe contactMotion $((x + mw / 10)) "$y" >/dev/null; sleep .2
probe contactMotion $((x + mw / 6)) "$y" >/dev/null; sleep .4
probe contactButton false >/dev/null; sleep 1
sized=$(widths | jq -c '.[:3]')
check "a line moved" test "$(jq '.[0]' <<<"$sized")" -gt 60
drop "$t" "$cx" $((my + 1)); sleep 1
check "sent to the top edge: a view after this one" is "$(views)" "A,N,C|T|D|B"
check "and the view it passed kept its widths" is "$(widths | jq -c '.[:3]')" "$sized"

# 10. One too big for the display stands at its own size from the corner.
open Big; big=$(idOf Big)
client companionMinimumSize Big $((mw + 200)) 400 >/dev/null; sleep 1.5
echo "big: $(of "$big" '{tier, drawn, frame}') $(views)"
check "too big: in a view by itself" grep -qE "(^|\|)Big(\||$)" <<<"$(views)"
check "too big: at its own size, from the left" is "$(of "$big" "(.tier == \"live\") and .frame[2] >= $mw + 200 and .frame[0] >= $mx and .frame[0] < $mx + 40")" true
check "too big: every view is still whole" whole

check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board books by hand: $failures checks failed" >&2; exit 1; fi
echo 'PASS: rearranged by hand, the views of a Board stay whole'
