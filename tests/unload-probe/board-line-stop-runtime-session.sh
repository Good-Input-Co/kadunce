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
printf '[Desktop Entry]\nType=Application\nName=Claude\nExec=true\n' > "$XDG_DATA_HOME/applications/scene-claude.desktop" 2>/dev/null \
    || { mkdir -p "$XDG_DATA_HOME/applications"; printf '[Desktop Entry]\nType=Application\nName=Claude\nExec=true\n' > "$XDG_DATA_HOME/applications/scene-claude.desktop"; }
client appCompanion scene-claude 'A chat about tides' 900 400; sleep 1.2
client titledCompanion Narrow 300 200; sleep 1.2
# Side by side, as Meta+Shift+B puts them.
probe keyHeld 48 1 125 42 >/dev/null; sleep 1.2
left=$(probe windowIdByCaption 'A chat about tides') right=$(probe windowIdByCaption Narrow)
if (($(of "$left" '.drawn[0] | round') > $(of "$right" '.drawn[0] | round'))); then held=$right least=-1; else held=$left least=1; fi
line=$(of "$held" '.drawn[0] + .drawn[2] + 5 | round') high=$((my + mh / 3))
# Toward the one that is wide at its least.
past=$((line - least * mw * 2 / 5))
echo "line $line, pressed to $past"
python3 "$(dirname "${BASH_SOURCE[0]}")/context-claimer.py" Virtual-1 60 >/dev/null 2>&1 &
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
kill "$claimer" 2>/dev/null
if ((failures)); then echo "FAIL: line stop: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a line stopped at an app'"'"'s least size says whose it is'
