#!/usr/bin/env bash
# A window from elsewhere over a Board's Spread, an application carried from
# the dock or one carried by its title bar from the other display: the row
# parts for it where it would land, as for a card lifted there, and closes once
# it is gone. Then what a Board does as cards do: the wheel turned in the gap
# beside the cards, a Stack's count, and Meta with the arrows in Spread.
#
# Needs the tablet fixture, for its two displays. Every check is reported, so
# a failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
failures=0 on=Virtual-1
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: board guest: $name: $*" >&2; failures=$((failures + 1))
        echo "row $(row) cards $(cards) rail $(board rail "$on" | jq -c '{offset, view, columns, runs}')"
        echo "stage $(kad workspaceContext | jq -c .cardStage)"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
use() { probe activateWindowId "$1" >/dev/null; sleep .8; }
open() { client titledCompanion "$1" 240 160; sleep 1.2; }
of() { board boardState | jq -c --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
key() { probe keyHeld "$1" 1 "${2:-0}" "${3:-0}" >/dev/null; sleep 1; }
row() { board boardState | jq -r --arg on "$on" --argjson names "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" \
    '[.[] | select(.output == $on and (.behind | not) and $names[.id]) | {name: $names[.id], x: .drawn[0]}] | sort_by(.x) | map(.name) | join("")'; }
cards() { board boardState | jq -c --arg on "$on" '[.[] | select(.output == $on and (.behind | not)) | [.drawn[0], .drawn[0] + .drawn[2]] | map(floor)] | sort_by(.[0])'; }
# Whether two cards stand well apart with `x` between them.
parted() { cards | jq -e --argjson x "$1" '[.[1:], .[:-1]] | transpose | any((.[0][0] - .[1][1]) > 100 and .[1][1] < $x and .[0][0] > $x)'; }
at() { of "$1" .drawn | jq -r --argjson x "$2" --argjson y "$3" '"\(.[0] + .[2] * $x | floor) \(.[1] + .[3] * $y | floor)"'; }
spread() { board boardState | jq --arg on "$on" '[.[] | select(.output == $on)] | length > 0 and all(.spread)'; }
chosen() { kad workspaceContext | jq -r '.cardStage.spreadEntry | "\(.cardId) \(.stackPosition) \(.stackSize)"' | tr -d '{}'; }
carry() { board carryApplication "$app" "$1" >/dev/null; }
aim() { kad aimPlacement "$1" "$2"; }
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
read -r mx my mw mh < <(kad workspaceContext | jq -r --arg on "$on" '.displayContext.displays[] | select(.name == $on) | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
cx=$((mx + mw / 2)) cy=$((my + mh / 2))
board setBoard Virtual-0 true >/dev/null; board setBoard "$on" true >/dev/null; sleep .4
probe pointer 600 400 >/dev/null; open T; probe serverDecorate "$(idOf T)" >/dev/null
probe pointer "$cx" "$cy" >/dev/null
for name in A B C D; do open "$name"; done
a=$(idOf A) b=$(idOf B) c=$(idOf C) d=$(idOf D) t=$(idOf T)
app=$(kad workspaceContext | jq -r --arg id "$a" 'first(.applications[] | select(.windowId == $id)) | .appId')
check "four in a row" is "$(row)" ABCD

# 1. The wheel in the gap beside the cards goes from book to book.
use "$b"; was=$(board rail "$on" | jq .offset)
probe pointer $((mx + mw - 2)) "$cy" >/dev/null; sleep .3
probe wheel 1 >/dev/null; sleep .9
check "the wheel in the gap: the next" test "$(board rail "$on" | jq --argjson was "$was" '.offset > $was')" = true
probe wheel -1 >/dev/null; sleep .9
check "and back" is "$(board rail "$on" | jq .offset)" "$was"
probe pointer "$cx" "$cy" >/dev/null; sleep .2; probe wheel 1 >/dev/null; sleep .9
check "over an app it is the app's" is "$(board rail "$on" | jq .offset)" "$was"

# 2. One from the dock, not open yet.
key 31 125
check "Spread is open" is "$(spread) $(row)" "true ABCD"
closed=$(cards)
carry ''
# Places are told from the row as it is drawn, parted or not.
read -r x y < <(at "$b" .94 .5)
check "from the dock: a side is a place" is "$(aim "$x" "$y")" place; sleep .9
check "and the row parts there" parted "$x"
read -r inside _ < <(at "$b" .5 .5)
aim "$inside" "$y" >/dev/null; sleep .9
check "over a card's middle it closes" jq -en "$(cards | jq '[.[1:], .[:-1]] | transpose | map(.[0][0] - .[1][1]) | max') < 60"
check "that card still under the hand" jq -en "$(of "$b" '.drawn[0]') < $inside and $(of "$b" '.drawn[0] + .drawn[2]') > $inside"
read -r x y < <(at "$b" .94 .5)
aim "$x" "$y" >/dev/null; sleep .9
check "and parts again" parted "$x"
kad clearPlacementAim >/dev/null; sleep .9
check "carried no more, it closes" is "$(cards)" "$closed"
carry ''; read -r x y < <(at "$b" .94 .5)
aim "$x" "$y" >/dev/null; sleep .9
kad placeApplication "$app" '' "$x" "$y" "drop-$RANDOM" >/dev/null
client titledCompanion N 240 160; sleep 1.6
check "let go, it opens there" is "$(row) $(spread)" "ABNCD false"

# 3. One carried from the other display by its title bar.
use "$b"; key 31 125
read -r x y < <(probe titleBarOf "$t" | jq -r '"\(.x | floor) \(.y | floor)"')
probe pointer "$x" "$y" >/dev/null; sleep .2
probe contactButton true >/dev/null; sleep .15
probe contactMotion $((x + 40)) $((y + 20)) >/dev/null; sleep .15
read -r x y < <(at "$(idOf N)" .06 .5)
probe contactMotion $((x - 30)) "$y" >/dev/null; sleep .2
probe contactMotion "$x" "$y" >/dev/null; sleep .9
check "from the other display: the row parts" parted "$x"
probe contactButton false >/dev/null; sleep 2
check "let go, it stands there" is "$(row) $(kad ownershipViolations)" "ABTNCD "

# 4. A Stack's count, the same while it is stepped through.
use "$a"; key 31 125 42; sleep .4
check "stacked by the keys" is "$(of "$a" .stack)" 2
key 31 125
first=$(chosen); check "Spread counts it" test "${first#* }" = "1 2" -o "${first#* }" = "2 2"
key 15 125; second=$(chosen)
check "stepped, it is the other one of the two" test "${second#* }" != "${first#* }" -a "${second##* }" = 2

# 5. Meta with an arrow is the arrow; with Shift too the card moves along.
was=$(row)
key 106 125; one=$(chosen)
check "Meta+Right goes on by a card" is "$(spread) $([[ ${one%% *} != "${second%% *}" ]] && echo moved)" "true moved"
key 106 125 42
check "Meta+Shift+Right moves that card, Spread open" test "$(spread)" = true -a "$(row)" != "$was"
check "and it stays the chosen one" is "$(chosen)" "$one"
key 105 125 42
check "Meta+Shift+Left moves it back" is "$(row)" "$was"
key 1
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board guest: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a Board parts its Spread for a window from elsewhere, and answers the wheel and the keys as cards do'
