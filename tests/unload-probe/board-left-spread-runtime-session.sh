#!/usr/bin/env bash
# TABLE.md § Workspaces: a workspace left with Spread open is come back to as
# its cards stand, on a Board as in the card book; left through Table or by a
# switch from elsewhere, with cards on it or none.
#
# Needs the tablet fixture, whose touchscreen gives Kadunce the direct edges.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
vdm() { qdbus6 org.kde.KWin /VirtualDesktopManager "$@"; }
current() { vdm org.kde.KWin.VirtualDesktopManager.current; }
go() { vdm org.freedesktop.DBus.Properties.Set org.kde.KWin.VirtualDesktopManager current "$1" >/dev/null; sleep 1.5; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: board left spread: $name: $*" >&2; failures=$((failures + 1))
        echo "context $(kad workspaceContext | jq -c '.displayContext.displays')"
        echo "state $(board boardState | jq -c '[.[] | {window, id: .id[0:4], drawn, frame, spread, active}]')"
    fi
}
is() { test "$1" = "$2"; }
in_spread() { kad workspaceContext | jq -e 'first(.displayContext.displays[] | select(.name == "Virtual-0")) | .cardStage.spreadOpen' >/dev/null; }
# Drawn where it stands, at its own size.
stands() { board boardState | jq -e --arg id "$1" 'first(.[] | select(.id == $id)) | [.drawn, .frame] | transpose | all(.[]; (.[0] - .[1] | fabs) < 2)'; }
spread() { probe key 31 125 >/dev/null; sleep 1.2; }
# Out through Table by its keys, to the tab beside.
by_table() { probe key 17 125 >/dev/null; sleep 1; probe key 103 0 >/dev/null; sleep .5; probe key "$1" 0 >/dev/null; sleep .5; probe key 28 0 >/dev/null; sleep 1.8; }
by_switch() { go "$one"; }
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
client hideMain; sleep .5
board setBoard Virtual-0 true >/dev/null
probe pointer 600 400
one=$(current)
vdm createDesktop 1 Two >/dev/null; sleep .4
two=$(qdbus6 --literal org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager.desktops | grep -o '[0-9a-f-]\{36\}' | grep -v "$one" | head -1)
client titledCompanion Home 240 160; sleep 1.2
go "$two"
leave() { # what how
    spread
    check "$1: Spread is open there" in_spread
    "${@:2}"
    check "$1: the other workspace is shown" is "$(current)" "$one"
    check "$1: and not in Spread" is "$(in_spread && echo spread)" ""
    go "$two"
    check "$1: come back to, no Spread is open" is "$(in_spread && echo spread)" ""
}
leave "empty, by Table" by_table 105
leave "empty, by a switch" by_switch
client titledCompanion A 240 160; sleep 1.2
client titledCompanion B 240 160; sleep 1.2
b=$(probe windowIdByCaption B)
leave "cards, by Table" by_table 105
check "cards, by Table: the one in use stands in its place" stands "$b"
leave "cards, by a switch" by_switch
check "cards, by a switch: the one in use stands in its place" stands "$b"
spread
check "one press of the key opens Spread again" in_spread
if ((failures)); then echo "FAIL: board left spread: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a workspace left in Spread is come back to as its cards stand'
