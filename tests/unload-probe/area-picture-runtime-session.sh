#!/usr/bin/env bash
# A picture or recording of a chosen area shows what stands there, on whichever
# display the area is. KWin names its first display for every area, so a card of
# another display was left out of it: wallpaper with no windows. Two displays
# each show a card of their own colour, with another waiting unseen on the
# second; areas of each, of both together, and across their shared edge are
# photographed with cards Active and with Spread open.
#
# Needs the tablet fixture. Every check is reported.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
here=$(cd "$(dirname "$0")" && pwd)
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else echo "FAIL: area picture: $name" >&2; failures=$((failures + 1)); fi
}
id_of() { probe windowIdByCaption "$1"; }
# How much of each area is each card's colour: the tablet's, the monitor's, and
# the one waiting behind the monitor's.
shares() { python3 "$here/capture-shares.py" "$@" -- c02020 20a020 2020c0 | jq -c 'map_values({tablet: ."c02020", monitor: ."20a020", waiting: ."2020c0"})'; }
holds() { jq -e "$2" <<<"$1"; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client colouredCompanion 'Tablet card' c02020 700 500
client colouredCompanion 'Waiting card' 2020c0 700 500
client colouredCompanion 'Monitor card' 20a020 700 500
sleep .8
probe sendCaptionToOutput 'Tablet card' Virtual-0
probe sendCaptionToOutput 'Waiting card' Virtual-1
probe sendCaptionToOutput 'Monitor card' Virtual-1
probe minimizeWindow "$(id_of unload-client)" true >/dev/null
sleep .5
probe activateWindowId "$(id_of 'Monitor card')" >/dev/null
sleep .5
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep 1.8
echo "state $(kad workspaceContext | jq -c '[.applications[] | {title, output, hasCard, stage}]')"

# The displays stand side by side, 1280x800 each: the tablet, then the monitor.
seen=$(shares monitor=1480,200,800,400); echo "part of the monitor $seen"
check 'an area of the monitor shows the card the monitor shows' holds "$seen" '.monitor.monitor > .9'
check 'and not the card waiting behind it' holds "$seen" '.monitor.waiting == 0'
seen=$(shares monitor=1280,0,1280,800); echo "the whole monitor as an area $seen"
check 'an area as large as the monitor shows it too' holds "$seen" '.monitor.monitor > .7'
seen=$(shares tablet=200,200,800,400); echo "part of the tablet $seen"
check 'an area of the tablet shows its card' holds "$seen" '.tablet.tablet > .9'
seen=$(shares tablet=200,200,800,400 monitor=1480,200,800,400); echo "both displays $seen"
check 'one picture of both displays shows the card of each' holds "$seen" '.tablet.tablet > .9 and .monitor.monitor > .9'
check 'and neither card on the other display' holds "$seen" '.tablet.monitor == 0 and .monitor.tablet == 0'

# Spread, open on the tablet, draws its card small; the monitor stays as it was.
probe activateWindowId "$(id_of 'Tablet card')" >/dev/null
sleep .6
probe key 31 125 >/dev/null
sleep 1.4
rect=$(kad workspaceContext | jq -r 'first(.applications[] | select(.title == "Tablet card")) | .spreadRect
    | "\(.x + 40 | floor),\(.y + 40 | floor),\(.width - 80 | floor),\(.height - 80 | floor)"')
seen=$(shares tablet="$rect" edge=0,0,1280,20 monitor=1480,200,800,400); echo "Spread at $rect, both displays $seen"
check 'with Spread open the tablet shows its card in the row' holds "$seen" '.tablet.tablet > .9 and .edge.tablet == 0'
check 'and the monitor keeps the card it shows' holds "$seen" '.monitor.monitor > .9 and .monitor.waiting == 0'
before=$(kad workspaceContext | jq -c '[.applications[] | {title, spreadRect}]')
shares monitor=1480,200,800,400 >/dev/null
sleep .3
check 'taking a picture moves no card' test "$before" = "$(kad workspaceContext | jq -c '[.applications[] | {title, spreadRect}]')"

# A display whose Board switch is on shows the window its view has, a view wide
# here, and not the one out of view beside it.
qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board.setBoard Virtual-1 true >/dev/null
sleep 2
seen=$(shares monitor=1280,0,1280,800 tablet=0,0,1280,800); echo "the monitor as a Board $seen"
check 'an area of a Board shows the window in view' holds "$seen" '.monitor.monitor > .7 and .monitor.waiting == 0'
check 'and none of them on the other display' holds "$seen" '.tablet.monitor == 0 and .tablet.waiting == 0'
if ((failures == 0)); then echo 'PASS: an area picture shows the windows of every display in it'; fi
exit "$failures"
