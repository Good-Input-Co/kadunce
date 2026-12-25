#!/usr/bin/env bash
# A card carried by its title bar to a view its own place is not in: held at the
# side edge the view turns, and let go beside, under or on a card there, it
# stands next to that card, which is where it was on the screen.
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
        echo "FAIL: board far: $name: $*" >&2; failures=$((failures + 1))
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
for title in A B C D E; do open "$title"; probe serverDecorate "$(idOf "$title")" >/dev/null; done
sleep .6
a=$(idOf A) c=$(idOf C) d=$(idOf D) e=$(idOf E)
left() { of "$1" '.drawn[0] | round'; }
# Taken up in the first view, held at the right edge until the third and the
# fourth are in view, and let go there. Every step of the way can be sampled.
start() { use "$a"; probe pointer "$cx" "$cy" >/dev/null; sleep .3; }
turn_to() {
    carry_to "$a" $((mx + mw - 6)) "$cy" .3 held
    for attempt in {1..60}; do [[ $(shown) -ge $1 ]] && break; sleep .05; done
    probe contactMotion "$cx" "$cy" >/dev/null; sleep .6
}
# And back the same way, to the left of the first.
home() {
    use "$a"; carry_to "$a" $((mx + 6)) "$cy" .3 held
    for attempt in {1..60}; do [[ $(shown) == 0 ]] && break; sleep .05; done
    probe contactMotion "$cx" "$cy" >/dev/null; sleep .6
    read -r x y < <(at "$(idOf B)" .05 .5); let_go "$x" "$y" .5
}
let_go() { probe contactMotion "$1" "$2" >/dev/null; sleep "$3"; probe contactButton false >/dev/null; sleep 1.2; }
start
check "five in a row, the first view" is "$(views) $(shown)" "A,B,C,D,E 0"

# On the way there each card only goes the way the view turns: none makes way in
# a view that is going by, nor sways as it leaves one where it had.
b=$(idOf B)
carry_to "$a" $((mx + mw - 6)) "$cy" .35 held
for attempt in {1..70}; do
    board boardState | jq -c --arg b "$b" --arg c "$c" '[(.[] | select(.id == $b) | .seen[0]), (.[] | select(.id == $c) | .seen[0])]'
    [[ $attempt -lt 12 || $(shown) -lt 2 ]] || break
done > "$XDG_RUNTIME_DIR/way"
check "turning, no card goes back the other way" jq -es 'length > 8 and (. as $s | [range(1; length)] | all(. as $i | [0, 1] | all($s[$i][.] <= $s[$i - 1][.] + 4)))' "$XDG_RUNTIME_DIR/way"
probe key 1 0 >/dev/null; sleep .3; probe contactButton false >/dev/null; sleep 1.2
check "and Escape brings it home" is "$(views) $(shown)" "A,B,C,D,E 0"

# 1. Beside the left one of the two in view.
start; turn_to 2
check "the view turned to the third and the fourth" is "$(shown)" 2
stood=$(left "$c")
read -r x y < <(at "$c" .95 .5); let_go "$x" "$y" .5
check "beside it" is "$(views)" "B,C,A,D,E"
check "which stays where it was" is "$(left "$c")" "$stood"
check "and the view is whole" whole

# 2. Under the right one of the two in view.
home
check "home by hand" is "$(views) $(shown)" "A,B,C,D,E 0"
start; turn_to 2
stood="$(left "$c") $(left "$d")"
read -r x y < <(at "$d" .5 .93); let_go "$x" "$y" .5
check "under it" is "$(views)" "B,C,D/A,E"
check "and neither of the two moves" is "$(left "$c") $(left "$d")" "$stood"

# 3. On the right one, rested on: a Stack.
home
check "home again" is "$(views) $(shown)" "A,B,C,D,E 0"
start; turn_to 2
stood=$(left "$c")
read -r x y < <(at "$d" .5 .5); let_go "$x" "$y" 1.6
check "on it: a Stack in its place" is "$(views) $(of "$a" .stack)" "B,C,A,E 2"
check "and the one beside it stays" is "$(left "$c")" "$stood"

check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board far: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a card set down in another view stands beside the card it was let go by'
