#!/usr/bin/env bash
# What opens over a Board's Spread, and what it puts away: a finger pulled
# down from the display's top edge brings Table over it as over cards, and
# leaves Spread as it was once it goes back up; the same finger over a card
# still slides the row and no finger on a panel is taken. Closing, Spread
# keeps a card's notes on it until Gooseberry's own are there.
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
        echo "FAIL: board over: $name: $*" >&2; failures=$((failures + 1))
        echo "table $(kad tableState) state $(board boardState | jq -c '[.[] | {window, spread, drawn}]')"
    fi
}
is() { test "$1" = "$2"; }
table() { kad tableState | jq -r .open; }
spread() { board boardState | jq -r 'length > 0 and all(.[]; .spread)'; }
# A finger down at the top edge, pulled so far, and what shows by then.
pull() {
    local x=$1 y
    probe down 90 "$x" 3 >/dev/null
    for y in 14 28 44 56 70; do probe motion 90 "$x" "$y" >/dev/null; sleep .03; done
    sleep .4; pulled=$(table)
}
back() { for y in 40 20 4; do probe motion 90 "$1" "$y" >/dev/null; sleep .05; done; probe up 90 >/dev/null; sleep .8; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
probe pointer 600 400 >/dev/null
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client hideMain; sleep .4
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .8
for title in One Two Three; do client titledCompanion "$title" 400 300; sleep 1; done
pull 640
check "a pull down from the top edge brings Table" is "$pulled" true
back 640
check "which goes with it" is "$(table)" false

kad showCardLine >/dev/null; sleep 1.2
check "Spread is open" is "$(spread)" true
for x in 640 300 60; do
    pull "$x"
    check "over Spread too, at $x" is "$pulled" true
    back "$x"
    check "and goes, with Spread as it was" is "$(table) $(spread)" "false true"
done
before=$(board boardState | jq -c '[.[].drawn[0]] | sort')
probe down 90 700 400 >/dev/null
for x in 740 800 860 920; do probe motion 90 "$x" 400 >/dev/null; sleep .03; done
check "a finger on the row still slides it" test "$(board boardState | jq -c '[.[].drawn[0]] | sort')" != "$before"
check "and brings no Table" is "$(table)" false
probe up 90 >/dev/null; sleep 1
client panelSurface Virtual-0 top 32; sleep 1
pull 640
check "from over a panel along the top too" is "$pulled" true
back 640
probe down 90 640 3 >/dev/null; sleep .05; probe up 90 >/dev/null; sleep .6
check "a tap on the panel leaves Spread" is "$(table) $(spread)" "false true"
probe key 1 0 >/dev/null; sleep 1
check "Escape still closes Spread" is "$(spread)" false

# Its notes stay drawn on a card Spread closes onto, until Gooseberry's own
# stand there; the stand-in has none, so for as long as they are waited for.
two=$(probe windowIdByCaption Two)
stays() { board boardState | jq -r --arg id "$two" 'first(.[] | select(.id == $id)) | .notesStay'; }
# The note's own colour, where its card's corner is on the way and at rest.
noted() { python3 "$(dirname "$0")/capture-band.py" 640 480 640 320 f7d774 "$@"; }
client stickNote "$two" >/dev/null; sleep .5
kad showCardLine >/dev/null; sleep 1.2
# Photographed all the way; in Spread the card stands left of there.
photographs=$(mktemp)
noted 1.6 >"$photographs" &
photographer=$!
sleep .5
probe activateWindowId "$two" >/dev/null
wait "$photographer"
seen=$(<"$photographs"); rm -f "$photographs"
check "Spread closing on a card with notes keeps them drawn on it" awk -v seen="$seen" 'BEGIN { exit !(seen > 0.005) }'
sleep 1.4
check "and lets go of them in time" is "$(spread) $(noted) $(stays)" "false 0.000 false"
echo "  notes seen $seen"
if ((failures)); then echo "FAIL: board over: $failures checks failed" >&2; exit 1; fi
echo 'PASS: Table comes down over a Board in Spread'
