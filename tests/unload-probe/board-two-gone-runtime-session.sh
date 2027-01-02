#!/usr/bin/env bash
# A Stack is sent to another display's Board, and the workspace it left is
# removed while that display still waits to see whether it all went: everything
# goes on, and the Stack is whole where it was sent.
#
# Needs the tablet fixture with three displays: the first is the card
# display, which never takes a Board.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
vdm() { qdbus6 org.kde.KWin /VirtualDesktopManager "$@"; }
current() { vdm org.kde.KWin.VirtualDesktopManager.current; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: workspace gone: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(board boardState | jq -c '[.[] | {window, id: .id[0:4], output, tier, behind, stack, drawn}]')"
    fi
}
is() { test "$1" = "$2"; }
of() { board boardState | jq -c --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
id_of() { probe windowIdByCaption "$1"; }
until_so() { local until=$((SECONDS + 10)); until "$@"; do ((SECONDS < until)) || return 1; sleep .05; done; }
on() { kad workspaceContext | jq -e --arg title "$1" --arg on "$2" 'first(.applications[] | select(.title == $title)) | .output == $on' >/dev/null; }
exists() { test -n "$(id_of "$1")"; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
for attempt in {1..100}; do qdbus6 co.goodinput.UnloadClient /Client >/dev/null 2>&1 && break; sleep .1; done
sleep 1
for output in Virtual-1 Virtual-2; do check "$output takes a Board" is "$(board setBoard "$output" true)" on; done
one=$(current)
vdm createDesktop 1 Two; sleep .3
two=$(qdbus6 --literal org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager.desktops | grep -o '[0-9a-f-]\{36\}' | grep -v "$one" | head -1)
qdbus6 org.kde.KWin /KWin setCurrentDesktop 2 >/dev/null; sleep 1
check "the second workspace is shown" is "$(current)" "$two"
for title in 'Gone A' 'Gone B' 'Gone C'; do
    client titledCompanion "$title" 500 400
    until_so exists "$title"; sleep .5
    on "$title" Virtual-1 || probe sendCaptionToOutput "$title" Virtual-1 >/dev/null
    until_so on "$title" Virtual-1; sleep .7
done
a=$(id_of 'Gone A') b=$(id_of 'Gone B') c=$(id_of 'Gone C')
stack_key() { probe activateWindowId "$1" >/dev/null; sleep .7; probe keyHeld 31 1 125 42 >/dev/null; sleep .9; }
probe activateWindowId "$a" >/dev/null; sleep .7
stack_key "$b"; stack_key "$c"
check "a Stack of three there" is "$(of "$c" .stack)" 3
probe sendCaptionToOutput 'Gone C' Virtual-2 >/dev/null; sleep .7
vdm removeDesktop "$two"; sleep 1
check "the workspace is gone" is "$(current)" "$one"
# Three seconds after it was sent, what stayed behind is looked for.
sleep 3.5
check "the desktop goes on" kad workspaceContext
for title in 'Gone A' 'Gone B' 'Gone C'; do check "$title stands where it was sent" on "$title" Virtual-2; done
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: workspace gone: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a workspace removed just after its Stack was sent takes nothing with it'
