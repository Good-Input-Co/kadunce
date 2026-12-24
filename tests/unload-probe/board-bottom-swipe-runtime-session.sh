#!/usr/bin/env bash
# A finger down at the touchscreen's bottom edge and up opens Spread there,
# whatever window it lands by: one that draws its own frame has an unseen
# resize border beyond it, and an edge of its own within, and would answer the
# swipe with a resize. With one display and with two, whichever is primary.
#
# Needs the tablet fixture, whose Virtual-0 is the touchscreen's. Every check
# is reported, so a failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
log="$(dirname "$XDG_RUNTIME_DIR")/session.log"
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: bottom swipe: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(board boardState | jq -c '[.[] | {window, output, tier, spread, drawn, frame}]')"
    fi
}
is() { test "$1" = "$2"; }
frame() { probe windowFacts | jq -c --arg c "$1" 'first(.[] | select(.caption == $c)) | [.x, .y, .width, .height]'; }
spread() { board boardState | jq --arg at "$1" '[.[] | select(.output == $at)] | any(.spread)'; }
under() { probe windowAt "$1" "$2" | jq -r '.target.caption'; }
send() { probe sendCaptionToOutput "$1" "$2" >/dev/null; sleep 1.4; }
use() { probe activateWindowId "$(probe windowIdByCaption "$1")" >/dev/null; sleep .9; }
# A swipe up from `y`, slow enough at first for the app to ask for its resize.
finger=100
swipe() {
    finger=$((finger + 1))
    probe down $finger 640 "$1"; sleep .12
    for up in 6 14 24 34 60 110 170 240 320; do probe motion $finger 640 $(($1 - up)); sleep .05; done
    probe up $finger; sleep .9
}
shut() { [[ $(spread Virtual-0) == true ]] && { probe key 1 0 >/dev/null; sleep 1; }; }
ended() { grep -c 'ends a resize of .* that began under a swipe' "$log" || true; }
# Each swipe on that window: beyond its frame, and on its own bottom edge.
swipes() {
    local when=$1 title=$2 before
    use "$title"; before=$(frame "$title")
    local bottom; bottom=$(jq -r '(.[1] + .[3]) | floor' <<<"$before")
    echo "$when: $title $before, under the edge: $(under 640 799), its last pixel: $(under 640 $((bottom - 2)))"
    check "$when, $title: its frame ends in the bottom edge's band" test "$bottom" -ge 782 -a "$bottom" -le 800
    for y in 799 $((bottom - 2)); do
        [[ $y -ge 780 ]] || continue
        local asked; asked=$(ended)
        swipe "$y"
        # The edge within is the app's to answer; the border beyond is not.
        if [[ $title != Framed ]]; then
            check "$when, $title: from $y the app was $([[ $y == 799 ]] && echo never asked || echo answered over)" \
                is $(($(ended) - asked)) $([[ $y == 799 ]] && echo 0 || echo 1)
        fi
        check "$when, $title: from $y Spread opens" is "$(spread Virtual-0)" true
        shut
        check "$when, $title: from $y it keeps its size" is "$(frame "$title")" "$before"
    done
}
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
for output in Virtual-0 Virtual-1; do board setBoard "$output" true >/dev/null; done
client borderedCompanion Bordered 700 500 12 8; sleep 1.2; send Bordered Virtual-0
client titledCompanion Framed 400 300; sleep 1.2; send Framed Virtual-0
client borderedCompanion Beyond 700 500 12 8; sleep 1.2; send Beyond Virtual-1

swipes "two displays" Bordered
swipes "two displays" Framed
kad setSpreadDisplay Virtual-1 >/dev/null; sleep 2
echo "primary: $(kad workspaceContext | jq -c '[.displayContext.displays[] | select(.primary) | .name]')"
swipes "the monitor primary" Bordered
swipes "the monitor primary" Framed
kscreen-doctor output.Virtual-1.disable >/dev/null 2>&1; sleep 2.5
swipes "one display" Bordered
swipes "one display" Beyond
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: bottom swipe: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a swipe from the bottom edge opens Spread over any window'
