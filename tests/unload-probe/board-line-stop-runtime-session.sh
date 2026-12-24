#!/usr/bin/env bash
# A line between two cards pressed past an app's least size says whose it is
# on the top bar's line, on that display, until the hand comes back to where
# the line moves or lets go.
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
        echo "FAIL: line stop: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(board boardState | jq -c '[.[] | {window, tier, drawn, frame}]')"
    fi
}
is() { test "$1" = "$2"; }
of() { board boardState | jq -r --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
notice() { kad workspaceContext | jq -c '.notice'; }
kwriteconfig6 --file kaduncerc --group Board --key WholeViews true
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
client hideMain; sleep .4
board setBoard Virtual-1 true >/dev/null; kad setDisplaySizing Virtual-1 connected >/dev/null
read -r mx my mw mh < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-1") | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
probe pointer $((mx + mw / 2)) $((my + mh / 2)) >/dev/null
mkdir -p "$XDG_DATA_HOME/applications"
for name in Claude Notes Music; do printf '[Desktop Entry]\nType=Application\nName=%s\nExec=true\n' "$name" > "$XDG_DATA_HOME/applications/scene-${name,,}.desktop"; done
client appCompanion scene-claude 'A chat about tides' 900 400; sleep 1.2
client appCompanion scene-notes Narrow 300 200; sleep 1.2
# Side by side, as Meta+Shift+B puts them.
probe keyHeld 48 1 125 42 >/dev/null; sleep 1.2
left=$(probe windowIdByCaption 'A chat about tides') right=$(probe windowIdByCaption Narrow)
if (($(of "$left" '.drawn[0] | round') > $(of "$right" '.drawn[0] | round'))); then held=$right least=-1; else held=$left least=1; fi
line=$(of "$held" '.drawn[0] + .drawn[2] + 5 | round') high=$((my + mh / 3))
# Toward the one that is wide at its least.
past=$((line - least * mw * 2 / 5))
echo "line $line, pressed to $past"
python3 "$(dirname "${BASH_SOURCE[0]}")/context-claimer.py" Virtual-1 120 >/dev/null 2>&1 &
claimer=$!
sleep 1
probe pointer "$line" "$high"; sleep .3
probe button true; sleep .1
# It stands at its least already, so the line follows only the other way.
probe pointer $((line + least * 30)) "$high"; sleep .3
check "a line that follows says nothing" is "$(notice)" null
probe pointer "$past" "$high"; sleep .4
echo "stopped: $(notice)"
check "stopped, it says so on its own display" is "$(notice | jq -r '"\(.kind) \(.output)"')" "stopped Virtual-1"
check "in the app's name, not its title's" is "$(notice | jq -r .text)" "Claude can't go any narrower"
check "and which window stops it" is "$(notice | jq -r .windowId)" "$left"
probe pointer $((line + least * 30)) "$high"; sleep .4
check "back where it moves, it is quiet" is "$(notice)" null
probe pointer "$past" "$high"; sleep .3
probe button false; sleep .8
check "let go, it is quiet" is "$(notice)" null
check "and the app is as wide as it asks" test "$(of "$left" '.frame[2] | round')" -ge 900 -a "$(of "$left" '.frame[2] | round')" -le 903

# The line between the two, wherever it stands now, and a point past what the
# app on either side allows: past `Claude`, or past the other way.
where() { line=$(of "$held" '.drawn[0] + .drawn[2] + 5 | round'); toward=$((line - least * mw * 2 / 5)); away=$((line + least * mw * 2 / 5)); }
said() { notice | jq -r '.text // "nothing"'; }

# The other way it is the neighbour that stops it, though Claude was the one
# at its least before.
where; probe pointer "$line" "$high"; sleep .2; probe button true; sleep .1
probe pointer "$away" "$high"; sleep .4
check "pressed the other way, it names the neighbour" is "$(said) $(notice | jq -r .windowId)" "Notes can't go any narrower $right"
probe pointer "$toward" "$high"; sleep .4
check "swept across, it names the one on that side" is "$(said)" "Claude can't go any narrower"
probe key 1 1; probe key 1 0; sleep .3
check "let go of with Escape, it is quiet" is "$(said)" nothing
probe button false; sleep .6

# By finger.
where; probe down 71 "$line" "$high"; sleep .1
for step in 1 2 3 4 5; do probe motion 71 $((line - least * mw * 2 / 25 * step)) "$high"; sleep .05; done; sleep .3
check "a finger is told the same" is "$(said)" "Claude can't go any narrower"
probe up 71; sleep .8
check "and lifted, it is quiet" is "$(said)" nothing

# A size changed by the keys, or a window opened, says nothing.
probe activateWindowId "$left" >/dev/null; sleep .3
probe keyHeld 13 1 125 >/dev/null; probe keyHeld 12 3 125 >/dev/null; sleep .4
check "sized by the keys, it is quiet" is "$(said)" nothing

# A Stack stops where the one of its cards that needs most does, in view or not.
client appCompanion scene-music Broad 330 200; sleep 1.2; broad=$(probe windowIdByCaption Broad)
probe activateWindowId "$right" >/dev/null; sleep .8; probe keyHeld 31 1 125 42 >/dev/null; sleep 1.2
echo "stack $(of "$right" .stack) of $(board boardState | jq -c '[.[] | {window, stack, behind, drawn}]')"
check "the two are a Stack" is "$(of "$right" .stack)" 2
where; probe pointer "$line" "$high"; sleep .2; probe button true; sleep .1; probe pointer "$away" "$high"; sleep .4
check "of a Stack it names the one that needs the room" is "$(said) $(notice | jq -r .windowId)" "Music can't go any narrower $broad"
client closeTitled Broad; sleep .8
echo "closed while held: $(said)"
check "one that has closed is not named" test "$(said)" != "Music can't go any narrower"
probe button false; sleep .6
check "and it ends quiet" is "$(said)" nothing
kill "$claimer" 2>/dev/null
if ((failures)); then echo "FAIL: line stop: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a line stopped at an app'"'"'s least size says whose it is'
