#!/usr/bin/env bash
# Every key of Kadunce's on a Board (INPUT.md § Bento): each does what it says
# or nothing, and after each every window still has its place on the Board,
# none turned into a card of the row Cards kept before there was one.
#
# Needs the tablet fixture, for its two displays. Every check is reported, so
# a failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
effects() { qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects."$@"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $on: $name"; else
        echo "FAIL: board keys: $on: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(board boardState | jq -c '[.[] | {id: .id[1:5], output, tier, behind, stack, drawn}]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
use() { probe activateWindowId "$(idOf "$1")" >/dev/null; sleep .8; }
names() { kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries'; }
order() { board boardState | jq -r --arg on "$on" --argjson names "$(names)" '[.[] | select(.output == $on and (.behind | not))] | sort_by(.drawn[0], .drawn[1]) | map($names[.id]) | join("")'; }
front() { probe windowFacts | jq -r 'first(.[] | select(.active)) | .caption'; }
facts() { probe windowFacts | jq -r --arg id "$(idOf "$1")" "first(.[] | select(.id == \$id)) | $2"; }
cards() { kad workspaceContext | jq '[.applications[] | select(.hasCard)] | length'; }
held() { board boardState | jq --arg on "$on" '[.[] | select(.output == $on)] | length'; }
key() { probe keyHeld "$1" 1 "${2:-0}" "${3:-0}" >/dev/null; sleep 1.1; }
keeps() { check "$1: every window has its place" is "$(held) $(cards)" "$count 0"; }
Up=103 Down=108 Left=105 Right=106 Tab=15 B=48 S=31 U=22 Open=26 Close=27 PgUp=104 PgDown=109 Meta=125 Shift=42
for attempt in {1..40}; do
    if effects loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
effects loadEffect kwin4_effect_kadunce; sleep .5
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client hideMain; sleep .5
for on in Virtual-0 Virtual-1; do board setBoard "$on" true >/dev/null; done; sleep .4
for on in Virtual-0 Virtual-1; do
    read -r mx my mw mh < <(kad workspaceContext | jq -r --arg on "$on" '.displayContext.displays[] | select(.name == $on) | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
    probe pointer $((mx + mw / 2)) $((my + mh / 2)) >/dev/null
    set -- A B C; [[ $on == Virtual-1 ]] && set -- E F G
    for name in "$1" "$2" "$3"; do client titledCompanion "$name" 240 160; sleep .8; done
    a=$1 b=$2 c=$3 count=3
    # A pair and one alone.
    kad setDisplaySizing "$on" connected >/dev/null; sleep .4
    client titledCompanion "$on-P" 240 160; sleep 1; count=4
    paired=$(order)
    echo "$on: stands $paired $(board rail "$on" | jq -c '{columns, runs, offset}')"
    use "$b"; keeps "to begin with"

    # The whole screen, and back. On a monitor one alone in its view has all of
    # that already, and stays a card.
    fw=$mw fh=$mh; [[ $on == Virtual-1 ]] && read -r fw fh < <(facts "$b" '"\(.width) \(.height)"' | tr -d '"')
    key $Up $Meta $Shift
    check "Meta+Shift+Up fills the screen, or stays a card" is "$(facts "$b" '"\(.width) \(.height)"' | tr -d '"')" "$fw $fh"
    keeps "filled"
    key $Up $Meta $Shift; check "again, nothing more" is "$(facts "$b" .width)" "$fw"
    key $Down $Meta $Shift
    check "Meta+Shift+Down gives it back" test "$(facts "$b" .width)" -lt "$mw"
    check "with the others where they were" is "$(order)" "$paired"
    key $Down $Meta $Shift; keeps "Down with nothing to give back"
    check "and nothing moved" is "$(order) $(front)" "$paired $b"

    # From card to card.
    use "$b"; key $Right $Meta; check "Meta+Right" is "$(front)" "$c"
    key $Left $Meta; check "Meta+Left" is "$(front)" "$b"
    key $Up $Meta; key $Down $Meta; check "Meta+Up and Down with none above or below" is "$(front)" "$b"
    keeps "walked"

    # The line between two, and the key that evens them.
    use "$on-P"
    was=$(facts "$on-P" .width); key $Close $Meta; now=$(facts "$on-P" .width)
    echo "$on: line $was $now"
    check "Meta+] moves the line" test "$was" != "$now"
    key $B $Meta; check "Meta+B evens them" is "$(facts "$on-P" .width)" "$was"
    keeps "evened"

    # Side by side, or apart, and back as it was.
    was=$(facts "$on-P" .width); stood=$(order)
    key $B $Meta $Shift
    check "Meta+Shift+B parts the pair" test "$(facts "$on-P" .width)" -gt "$((was + was / 2))"
    keeps "parted"; check "the one parted stays in use" is "$(front)" "$on-P"
    key $B $Meta $Shift
    check "again, side by side" is "$(facts "$on-P" .width) $(order)" "$was $stood"
    keeps "side by side"

    # One of a pair taken whole is a full card, with the display's gaps round
    # it, and goes back to the half it had, however wide that was.
    size() { facts "$1" '"\(.width) \(.height)"' | tr -d '"'; }
    key $Close $Meta
    whole=$(size "$b"); mate=$(order); mate=${mate%"$on-P"*}; mate=${mate: -1}
    for half in "$on-P" "$mate"; do
        use "$half"; was=$(size "$half"); stood=$(order)
        key $Up $Meta $Shift
        check "$half of a pair, Meta+Shift+Up makes it a full card" is "$(size "$half") $(front)" "$whole $half"
        check "beside the one it left" is "$(order)" "$stood"
        keeps "$half whole"
        key $Down $Meta $Shift
        check "$half, Meta+Shift+Down gives back its half" is "$(size "$half") $(order) $(front)" "$was $stood $half"
        keeps "$half a half again"
    done
    use "$on-P"; key $B $Meta

    # With no Stack, a Stack's keys do nothing.
    stood=$(order)
    for k in $Tab; do key $k $Meta; done
    for k in $U $PgUp $PgDown; do key $k $Meta $Shift; done
    check "a Stack's keys with no Stack do nothing" is "$(order) $(front)" "$stood $on-P"
    keeps "no Stack"
    # A Stack made, stepped through and undone.
    use "$a"; use "$b"; key $S $Meta $Shift
    check "Meta+Shift+S makes a Stack" is "$(board boardState | jq --arg on "$on" '[.[] | select(.output == $on and .behind)] | length')" 1
    at=$(front); key $Tab $Meta; check "Meta+Tab steps it" test "$(front)" != "$at"
    key $Tab $Meta; check "and round again" is "$(front)" "$at"
    key $Up $Meta $Shift; check "so does a Stack's front" is "$(facts "$at" .width)" "$fw"
    keeps "a Stack filled"
    key $Down $Meta $Shift; check "and goes back" test "$(facts "$at" .width)" -lt "$mw"
    # A Stack that has a half takes all of the view, and goes back with
    # whichever of its cards is in front by then.
    use "$on-P"; key $B $Meta $Shift; use "$at"; key $B $Meta $Shift
    was=$(size "$at"); behind=$(board boardState | jq --arg on "$on" '[.[] | select(.output == $on and .behind)] | length')
    check "a Stack has a half" test "$was" != "$whole"
    key $Up $Meta $Shift
    check "a Stack in a half, Meta+Shift+Up makes it a full card" is "$(size "$at") $(front)" "$whole $at"
    key $Tab $Meta; key $Down $Meta $Shift; next=$(front)
    check "stepped, and back to its half" is "$(size "$next") $behind $([[ $next != "$at" ]] && echo stepped)" "$was 1 stepped"
    keeps "a Stack in a half"
    key $Tab $Meta; key $U $Meta $Shift
    check "Meta+Shift+U takes it out" is "$(board boardState | jq --arg on "$on" '[.[] | select(.output == $on and .behind)] | length')" 0
    keeps "out of its Stack"

    # In Spread the size keys rest, and Spread stays.
    key $S $Meta; stood=$(order)
    key $Up $Meta $Shift; key $Down $Meta $Shift
    check "in Spread, Meta+Shift+Up and Down rest" is "$(board boardState | jq --arg on "$on" '[.[] | select(.output == $on)] | all(.spread)') $(order)" "true $stood"
    key $B $Meta
    check "in Spread, Meta+B rests" is "$(board boardState | jq --arg on "$on" '[.[] | select(.output == $on)] | all(.spread)') $(order)" "true $stood"
    key 1 0; keeps "Spread left"
done
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board keys: $failures checks failed" >&2; exit 1; fi
echo 'PASS: every key on a Board does what it says and leaves every window its place'
