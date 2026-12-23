#!/usr/bin/env bash
# A window that opens while a pair stands, on the Board or in its Spread,
# leaves the pair as it was: both at the widths they had, side by side.
# Whatever the window asks for, and however new windows open on that display.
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
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: board arrive: $name: $*" >&2; failures=$((failures + 1))
    fi
}
is() { test "$1" = "$2"; }
# The same, but for the pixel a line rounds to.
same() { jq -en --argjson a "[$1]" --argjson b "[$2]" '[$a, $b] | map(flatten) | transpose | all(.[0] - .[1] | fabs <= 1)'; }
idOf() { probe windowIdByCaption "$1"; }
place() { board boardState | jq -c --arg id "$(idOf "$1")" 'first(.[] | select(.id == $id)) | [.frame[2], .frame[3]]'; }
runs() { board rail "$on" | jq -c '[.columns, .runs]'; }
# Whether the two stand side by side in one view.
beside() { board boardState | jq --arg a "$(idOf "$1")" --arg b "$(idOf "$2")" '[.[] | select(.id == $a or .id == $b) | .drawn] | sort_by(.[0]) | (.[1][0] - .[0][0] - .[0][2]) | . >= 0 and . < 30'; }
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
number=0
for on in Virtual-1 Virtual-0; do
    read -r mx my mw mh < <(kad workspaceContext | jq -r --arg on "$on" '.displayContext.displays[] | select(.name == $on) | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
    probe pointer $((mx + mw / 2)) $((my + mh / 2)) >/dev/null
    kad setDisplaySizing "$on" connected >/dev/null
    client titledCompanion "$on-a" 240 160; sleep 1; client titledCompanion "$on-b" 240 160; sleep 1.2
    check "$on: a pair" is "$(beside "$on-a" "$on-b")" true
    for sizing in connected solo; do
        kad setDisplaySizing "$on" "$sizing" >/dev/null
        for from in board spread; do
            for kind in small wide full; do
                probe activateWindowId "$(idOf "$on-b")" >/dev/null; sleep .8
                a=$(place "$on-a") b=$(place "$on-b")
                [[ $from == spread ]] && { probe key 31 125 >/dev/null; sleep .8; }
                name=n$((++number))
                case $kind in
                    small) client titledCompanion "$name" 240 160 ;;
                    wide) client titledCompanion "$name" $((mw * 3 / 4)) 400 ;;
                    full) client lateMaximizedCompanion "$name" 336699 60 ;;
                esac
                sleep 1.6
                check "$on, new apps $sizing, from $from, a $kind one: the pair is as it was" same "$(place "$on-a"),$(place "$on-b"),$(beside "$on-a" "$on-b" | sed 's/true/1/;s/false/9/')" "$a,$b,1"
                echo "   $name $(place "$name") among $(runs)"
                client closeTitled "$name"; sleep .8
                check "   and once it is closed" same "$(place "$on-a"),$(place "$on-b"),$(beside "$on-a" "$on-b" | sed 's/true/1/;s/false/9/')" "$a,$b,1"
            done
        done
    done
done
if ((failures)); then echo "FAIL: board arrive: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a window that opens leaves a pair standing as it was'
