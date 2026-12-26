#!/usr/bin/env bash
# Two windows nearly as wide as a display of a fractional scale, stepped apart
# as Cards goes off: each ends short of the whole points KWin remembers of that
# display, so both get smaller for the one left as it is unplugged, and come
# back as they stood.
#
# Needs the tablet fixture, for its two displays.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
effects() { qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects."$@"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: board edge: $name: $*" >&2; failures=$((failures + 1))
        echo "stand $(frames)"
    fi
}
frames() { probe windowFacts | jq -c '[.[] | select(.caption == "One" or .caption == "Two") | [.caption, .output, .x, .y, .width, .height]] | sort'; }
# As they stood, to a point.
is_as() { jq -e -n --argjson was "$1" --argjson now "$(rest)" '[$was, $now] | transpose | all(.[0][:2] == .[1][:2] and ([.[0][2:], .[1][2:]] | transpose | all(.[0] - .[1] | fabs <= 1)))'; }
# Where they stand once they have stood there for a while.
rest() {
    local was="" now until=$((SECONDS + 10))
    while ((SECONDS < until)); do now=$(frames); [[ $now == "$was" ]] && break; was=$now; sleep .6; done
    echo "$now"
}
kwriteconfig6 --file kaduncerc --group Board --key Always true
for attempt in {1..40}; do
    if effects loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
kscreen-doctor output.Virtual-0.scale.2 output.Virtual-1.scale.1.2 output.Virtual-1.position.640,0 >/dev/null 2>&1; sleep 1.5
effects loadEffect kwin4_effect_kadunce; sleep .8
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client hideMain; sleep .5
probe pointer 1200 300 >/dev/null
for title in One Two; do client colouredCompanion "$title" 336699 1066 666; sleep 1.2; done
effects unloadEffect kwin4_effect_kadunce; sleep 1
stood=$(rest); echo "Cards off: $stood on $(probe displays)"
check "both stand on the display, apart" jq -e '.[0][1] == "Virtual-1" and .[1][1] == "Virtual-1" and .[0][2:4] != .[1][2:4]' <<<"$stood"
for turn in 1 2; do
    kscreen-doctor output.Virtual-1.disable >/dev/null 2>&1; sleep 1.5
    check "unplugged, $turn: each is whole on the one left" jq -e 'all(.[1] == "Virtual-0" and .[2] >= -1 and .[2] + .[4] <= 641 and .[3] >= -1 and .[3] + .[5] <= 401)' <<<"$(rest)"
    kscreen-doctor output.Virtual-1.enable >/dev/null 2>&1; sleep 2
    check "plugged in, $turn: each is back as it stood" is_as "$stood"
done
((failures == 0)) || exit 1
echo 'PASS: windows stepped to the edge of a display get smaller when it goes, and come back'
