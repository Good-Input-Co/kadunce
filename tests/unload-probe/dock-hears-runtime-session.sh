#!/usr/bin/env bash
# Every panel goes on hearing its presses after an app comes from another
# workspace onto a display with two or more windows: the card stage that took
# it in for the Board does not stay on behind it, and neither a panel nor a
# window parked off the display counts as a gap between panes. By pointer and
# finger, on each display, and on one display alone.
#
# Needs the tablet fixture, for its two displays and its cards.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
vdm() { qdbus6 org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager."$@"; }
failures=0
way=board
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $way: $name"; else
        echo "FAIL: dock hears: $way: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(kad workspaceContext | jq -c '[.cardStage.presentation, [.applications[] | [.title, .output, .hasCard]]]') $(probe windowFacts | jq -c '[.[] | select(.normal) | [.caption, .x, .y, .width, .height, .desktops]]')"
    fi
}
is() { test "$1" = "$2"; }
mkdir -p "$XDG_DATA_HOME/applications"
for name in far near; do
    printf '[Desktop Entry]\nType=Application\nName=%s\nExec=true\n' "$name" >"$XDG_DATA_HOME/applications/scene-$name.desktop"
done
kbuildsycoca6 >/dev/null 2>&1
kwriteconfig6 --file kaduncerc --group Board --key AnyDisplay true
kwriteconfig6 --file kaduncerc --group Board --key Always true
kwriteconfig6 --file kwinrc --group Windows --key ActivationDesktopPolicy BringToCurrentDesktop
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
probe reloadEdgeOptions >/dev/null
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client hideMain; sleep .4
first=$(vdm current)
vdm createDesktop 1 Second >/dev/null; sleep .4
second=$(qdbus6 --literal org.kde.KWin /VirtualDesktopManager org.freedesktop.DBus.Properties.Get \
    org.kde.KWin.VirtualDesktopManager desktops | grep -oE '[0-9a-f]{8}-[0-9a-f-]{27}' | grep -v "$first" | head -1)
shows() { qdbus6 org.kde.KWin /VirtualDesktopManager org.freedesktop.DBus.Properties.Set org.kde.KWin.VirtualDesktopManager current "$1" >/dev/null; sleep .8; }
declare -A at
measure() { read -r x y w h < <(kad workspaceContext | jq -r --arg d "$1" '.displayContext.displays[] | select(.name == $d) | .geometry | "\(.x) \(.y) \(.width) \(.height)"'); }
panels() {
    measure "$1"
    for edge in bottom top left right; do client panelSurface "$1" "$edge" $([[ $edge == bottom ]] && echo 56 || echo 24); sleep .3; done
    sleep .6
}
# Where each panel is pressed: away from its corners, and under the panes.
spot() { case $1 in bottom) echo $((x + w / 2)) $((y + h - 20));; top) echo $((x + w / 2)) $((y + 12));; left) echo $((x + 12)) $((y + h / 2));; right) echo $((x + w - 12)) $((y + h / 2));; esac; }
presses() {
    if [[ $1 == finger ]]; then probe down 71 "$2" "$3" >/dev/null; sleep .05; probe up 71 >/dev/null
    else probe pointer "$2" "$3" >/dev/null; sleep .1; probe contactButton true >/dev/null; sleep .05; probe contactButton false >/dev/null; fi
    sleep .25
}
# hears DISPLAY HAND EDGE: the press reaches that panel.
hears() {
    local before px py; before=$(client panelPresses "$1" "$3"); read -r px py < <(spot "$3")
    presses "$2" "$px" "$py"
    test "$(client panelPresses "$1" "$3")" -gt "$before"
}
all_hear() {
    for edge in bottom top left right; do check "$2: the $edge panel hears a click" hears "$1" pointer "$edge"; done
    for edge in bottom top; do check "$2: the $edge panel hears a tap" hears "$1" finger "$edge"; done
}
opens() { probe pointer $((x + w / 2)) $((y + h / 2)) >/dev/null; client appCompanion "$1" "$2" 420 320; sleep .9; }
walk() {
    local display=$1; measure "$display"; way="$2 on $display"
    shows "$second"; opens scene-far Far
    shows "$first"; for n in 1 2 3; do opens scene-near "Near $n"; done
    all_hear "$display" 'before'
    # Asked for from the dock or Search: the latest press is on a panel.
    hears "$display" pointer bottom
    check 'the app is asked for' is "$(kad activateApplicationWindow "$(probe windowIdByCaption Far)")" true; sleep 1.6
    check 'it is here' is "$(probe windowFacts | jq -r 'first(.[] | select(.caption == "Far")) | .desktops | join(",")')" "$first"
    all_hear "$display" 'after it came'
    check 'no card stage stays on behind the Board' test "$(kad workspaceContext | jq -r .cardStage.presentation)" != bento
    shows "$second"; shows "$first"
    all_hear "$display" 'after a look at the other workspace'
    check 'no window had two owners' test -z "$(kad ownershipViolations)"
    for title in Far 'Near 1' 'Near 2' 'Near 3'; do client closeCompanion "$title"; sleep .2; done; sleep .6
}
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce; sleep .8
panels Virtual-1; panels Virtual-0
walk Virtual-1 board
walk Virtual-0 board
kscreen-doctor output.Virtual-1.disable >/dev/null 2>&1; sleep 1.5
walk Virtual-0 'board, alone'
((failures == 0)) || exit 1
echo 'PASS: every panel hears its presses after an app comes from another workspace'
