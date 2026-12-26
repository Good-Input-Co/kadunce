#!/usr/bin/env bash
# CARD-LIFECYCLE.md §3 for a dialog whose application is on a Board. Out of
# view, or behind in a Stack, the dialog waits hidden, takes no press and has
# no keys; back in view it stands where it stood on its card and has the keys.
# In Spread it is drawn on its card at the card's scale. One that opens while
# its card is out of view waits too, and called it brings its card with it.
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
        echo "FAIL: board dialogs: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(board boardState | jq -c '[.[] | {window, id: .id[0:4], tier, spread, behind, drawn, frame}]')"
        echo "facts $(probe windowFacts | jq -c '[.[] | select(.normal or .dialog) | [.caption, .hidden, .active, .x, .y, .width, .height]]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
fact() { probe windowFacts | jq -r --arg c "$1" "first(.[] | select(.caption == \$c)) | $2"; }
active() { probe windowFacts | jq -r 'first(.[] | select(.active)) | .caption'; }
under() { probe windowAt "$1" "$2" | jq -r '.target.caption'; }
asks() { probe windowFacts | jq --arg id "$owner" 'any(.[]; .id == $id and .attention)'; }
use() { probe activateWindowId "$1" >/dev/null; sleep 1.2; }
# How a dialog's corner stands from its application's.
apart() { jq -nc --argjson a "$(probe windowGeometry "$(idOf "$1")")" --argjson b "$(probe windowGeometry "$owner")" '[$a.x - $b.x, $a.y - $b.y] | map(round)'; }
picture() { if [[ -n ${KADUNCE_DIALOG_PICTURES:-} ]]; then python3 "$(dirname "$0")/capture-png.py" 0 0 1280 800 "$KADUNCE_DIALOG_PICTURES-$1.png"; fi; }
tint=c03a8a
box='Tinted dialog probe'
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
probe pointer 600 400 >/dev/null
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .8
# Plasma's desktop, which KWin gives the keys to when it finds no window.
client desktopSurface true; sleep .4
owner=$(idOf unload-client)
kad setDisplaySizing Virtual-0 solo >/dev/null; sleep .4
client colouredCompanion Beside 2e8b57 500 400; sleep 1.2
use "$owner"
client tintedDialog; sleep 1
check "over its card the dialog shows, with the keys" is "$(fact "$box" .hidden) $(active)" "false $box"
stood=$(apart "$box")
check "a press on it is its own" is "$(under 640 400)" "$box"

board page Virtual-0 1 >/dev/null; sleep 1.2
beside=$(board boardState | jq -r --arg id "$(idOf Beside)" 'first(.[] | select(.id == $id)) | .tier')
[[ $beside == live ]] || { board page Virtual-0 -1 >/dev/null; sleep 1.2; }
picture away
check "its card out of view, the dialog waits hidden" is "$(fact "$box" .hidden)" true
check "a press there is the card's in view" is "$(under 640 400)" Beside
check "which has the keys" is "$(active)" Beside
use "$owner"
check "the application called, the dialog shows with the keys" is "$(fact "$box" .hidden) $(active)" "false $box"
check "where it stood on its card" is "$(apart "$box")" "$stood"

# As much of the card as the dialog has of its application, in its middle.
kad showCardLine >/dev/null; sleep 1.2
picture spread
check "in Spread it waits hidden" is "$(fact "$box" .hidden)" true
read -r cx cy cw ch < <(board boardState | jq -r --arg id "$owner" 'first(.[] | select(.id == $id)) | .drawn | map(round) | join(" ")')
share=$(jq -n --argjson a "$(probe windowGeometry "$(idOf "$box")")" --argjson b "$(probe windowGeometry "$owner")" '$a.width * $a.height / ($b.width * $b.height)')
seen=$(python3 "$(dirname "$0")/capture-band.py" "$cx" "$cy" "$cw" "$ch" "$tint")
middle=$(python3 "$(dirname "$0")/capture-band.py" $((cx + cw / 2 - 10)) $((cy + ch / 2 - 10)) 20 20 "$tint")
whole=$(python3 "$(dirname "$0")/capture-band.py" 0 0 1280 800 "$tint")
echo "card $cx $cy $cw $ch share $share seen $seen middle $middle whole $whole"
check "in Spread it is drawn on its card at the card's scale" awk -v d="$seen" -v s="$share" 'BEGIN { exit !(d > s * .6 && d < s * 1.4) }'
check "in the card's middle, as it stands" awk -v m="$middle" 'BEGIN { exit !(m > .95) }'
check "and nowhere else" awk -v w="$whole" -v d="$seen" -v a="$((cw * ch))" 'BEGIN { exit !(w * 1280 * 800 < d * a * 1.05 + 40) }'
probe key 1 0 >/dev/null; sleep 1.2
check "Spread closed as it was, it shows with the keys" is "$(fact "$box" .hidden) $(active)" "false $box"
check "where it stood" is "$(apart "$box")" "$stood"

# In a Stack behind another card.
use "$(idOf Beside)"
probe keyHeld 31 1 125 42 >/dev/null; sleep 1.5
use "$(idOf Beside)"
check "they are one Stack" is "$(board boardState | jq -r --arg id "$owner" 'first(.[] | select(.id == $id)) | .behind')" true
picture stack
check "its card behind in a Stack, it waits hidden" is "$(fact "$box" .hidden) $(under 640 400) $(active)" "true Beside Beside"
use "$(idOf "$box")"
check "called by itself, it comes forward on its card" is "$(fact "$box" .hidden) $(active) $(under 40 760)" "false $box unload-client"
check "where it stood on it" is "$(apart "$box")" "$stood"
client closeDialogs; sleep .8
probe keyHeld 22 1 125 42 >/dev/null; sleep 1.5

# Opened by its application while that is out of view.
use "$(idOf Beside)"
check "apart again, and the application out of view" is "$(board boardState | jq -r --arg id "$owner" 'first(.[] | select(.id == $id)) | "\(.behind) \(.tier)"')" "false parked"
client plainDialog; sleep 1.2
check "one that opens out of view waits, and takes no keys" is "$(fact 'Dialog probe' .hidden) $(active)" "true Beside"
use "$(idOf 'Dialog probe')"
check "called, it shows on its card" is "$(fact 'Dialog probe' .hidden) $(active) $(under 40 760)" "false Dialog probe unload-client"
check "in the middle of it" jq -ne --argjson a "$(probe windowGeometry "$(idOf 'Dialog probe')")" --argjson b "$(probe windowGeometry "$owner")" \
    '(($a.x + $a.width / 2 - $b.x - $b.width / 2) | fabs < 3) and (($a.y + $a.height / 2 - $b.y - $b.height / 2) | fabs < 24)'
client closeDialogs; sleep .6

# A modal one, to which KWin gives its application's keys. Come back to from
# another card, it has them again after Spread.
use "$owner"; client saveDialog; sleep 1.2
check "a Save dialog has the keys" is "$(active)" 'Save probe'
use "$(idOf Beside)"
check "with its card out of view it waits" is "$(fact 'Save probe' .hidden) $(active)" "true Beside"
check "left knowingly, it asks for no attention" is "$(asks)" false
use "$owner"
check "back at its application, it has the keys" is "$(fact 'Save probe' .hidden) $(active)" "false Save probe"
kad showCardLine >/dev/null; sleep 1.2
probe key 1 0 >/dev/null; sleep 1.4
check "and again as Spread closes" is "$(fact 'Save probe' .hidden) $(active)" "false Save probe"
# Its application minimized, it goes too, and comes back with it.
probe minimizeWindow "$owner" true >/dev/null; sleep 1.4
check "its application minimized, it is not left alone" is "$(fact 'Save probe' .hidden) $(active)" "true Beside"
check "put away on purpose, it asks for no attention" is "$(asks)" false
use "$owner"
check "and is there again with its application" is "$(fact 'Save probe' .hidden) $(active)" "false Save probe"
client closeDialogs; sleep .6
# One that opens while its application is minimized is news, so that one asks.
use "$(idOf Beside)"
probe minimizeWindow "$owner" true >/dev/null; sleep 1.2
client plainDialog; sleep 1.2
check "one that opens for a minimized application asks for attention" is "$(fact 'Dialog probe' .hidden) $(asks)" "true true"
use "$owner"
client closeDialogs; sleep .6

# Beside another card, and moved within view by the keys.
kad setDisplaySizing Virtual-0 connected >/dev/null; sleep 1
use "$owner"
half() { probe windowGeometry "$owner" | jq -r 'if .width > 900 then "whole" elif .x < 300 then "left" else "right" end'; }
if [[ $(half) == whole ]]; then probe keyHeld 48 1 125 42 >/dev/null; sleep 1.4; fi
was=$(half)
check "it has half the view" grep -Eq 'left|right' <<<"$was"
client plainDialog; sleep 1
stood=$(apart 'Dialog probe')
check "a dialog opens over it" is "$(fact 'Dialog probe' .hidden) $(active)" "false Dialog probe"
other=right key=106; [[ $was == right ]] && other=left key=105
probe keyHeld "$key" 1 125 42 >/dev/null; sleep 1.4
check "with the dialog in use, the keys move its card" is "$(half)" "$other"
check "the dialog goes with it" is "$(apart 'Dialog probe')" "$stood"
check "and keeps the keys" is "$(fact 'Dialog probe' .hidden) $(active)" "false Dialog probe"
# Back from the card beside it, and Spread opened and closed as it was.
use "$(idOf Beside)"; use "$(idOf 'Dialog probe')"
kad showCardLine >/dev/null; sleep 1.2
probe key 1 0 >/dev/null; sleep 1.4
check "the card beside it used in between, it has the keys again after Spread" is "$(fact 'Dialog probe' .hidden) $(active)" "false Dialog probe"
use "$(idOf Beside)"
key=$((211 - key))
probe keyHeld "$key" 1 125 42 >/dev/null; sleep 1.4
probe keyHeld $((211 - key)) 1 125 42 >/dev/null; sleep 1.4
middles() { probe windowFacts | jq -c --arg c "$(probe windowFacts | jq -r --arg id "$owner" 'first(.[] | select(.id == $id)) | .caption')" '[.[] | select(.caption == $c or .caption == "Dialog probe") | [.x + .width / 2, .y + .height / 2]] | length == 2 and (.[0][0] - .[1][0] | abs) <= 2 and (.[0][1] - .[1][1] | abs) <= 2'; }
check "however the card beside it moves, it stands in its card's middle" is "$(middles) $(fact 'Dialog probe' .hidden)" "true false"
client closeDialogs; sleep .6

# One that names its application only once it is shown, so came as a card.
GDK_BACKEND=wayland python3 "$(dirname "$0")/gtk-late-parent.py" 300 &
gtk_pid=$!
trap 'kill "$client_pid" "$gtk_pid" 2>/dev/null || true' EXIT
sleep 2
kill -USR1 "$gtk_pid"; sleep 1.8
probe windowFacts | jq -c '[.[] | select(.normal or .dialog) | [.caption, .parent, .hidden, .active, .x, .y, .width, .height]]'
check "one named late has the keys over its application" is "$(fact 'Late parent box' '"\(.hidden) \(.parent)"') $(active)" "false Late parent probe Late parent box"
check "which is in view" jq -e '.x >= 0 and .y >= 0' <<<"$(probe windowGeometry "$(idOf 'Late parent probe')")"
check "and is no card" is "$(board boardState | jq --arg id "$(idOf 'Late parent box')" 'any(.[]; .id == $id)')" false
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board dialogs: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a dialog goes where its card on a Board goes'
