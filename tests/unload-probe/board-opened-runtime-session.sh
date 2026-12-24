#!/usr/bin/env bash
# What a card opens in another application, on a Board: in front of the card,
# beside it or apart from it, as the person chose for the two (kaduncerc
# [Stacks] Opened and Pairs), and as any window where nothing was chosen. And
# a card made narrower by hand leaves the rest of its view to the next app.
#
# Needs the tablet fixture. Every check is reported.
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
        echo "FAIL: board opened: $name: $*" >&2; failures=$((failures + 1))
        echo "books $(books) rail $(board rail Virtual-1)"
        echo "state $(board boardState | jq -c '[.[] | {window, id: .id[0:4], tier, behind, stack, drawn, frame, active}]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
app() { kad workspaceContext | jq -r --arg id "$1" "first(.applications[] | select(.windowId == \$id)) | $2"; }
of() { board boardState | jq -c --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
use() { probe activateWindowId "$1" >/dev/null; sleep .8; }
# How many cards each book is told to the dock as holding, by view: "1,1|2".
books() { board rail Virtual-1 | jq -r '[.books | map(length)] as [$n] | [(.runs | if length == 0 then [$n | length] else . end) | foreach .[] as $r (0; . + $r; $n[. - $r:.] | map(tostring) | join(","))] | join("|")'; }
share() { of "$1" .frame | jq --argjson w "$mw" '.[2] / $w * 100 | round'; }
about() { test "$(jq -n "($1 - $2 | fabs) <= $3")" = true; }
kwriteconfig6 --file kaduncerc --group Board --key WholeViews true
kwriteconfig6 --file kaduncerc --group Board --key AnyDisplay true
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
read -r mx my mw mh < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-1") | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true; pkill -P "$client_pid" 2>/dev/null || true' EXIT
sleep 1
board setBoard Virtual-1 true >/dev/null
cx=$((mx + mw / 2)) cy=$((my + mh / 2))
probe pointer "$cx" "$cy"
kad setDisplaySizing Virtual-1 solo >/dev/null
# A press in the middle of a card opens a window of another application.
press() {
    local x y
    client opensOnPress "$1" "$2" "$3" >/dev/null; sleep .2
    read -r x y < <(of "$(idOf "$1")" .frame | jq -r '"\(.[0] + .[2] / 2 | floor) \(.[1] + .[3] / 2 | floor)"')
    probe pointer "$x" "$y" >/dev/null; sleep .2
    probe contactButton true >/dev/null; sleep .05; probe contactButton false >/dev/null; sleep 2.5
}
client titledCompanion A 240 160; sleep 1.2
a=$(idOf A); own=$(app "$a" .appId); echo "A is $own on $(app "$a" .display)"
check "one card" is "$(books)" 1

# 1. Nothing chosen: as any window, a view of its own after the card's.
press A org.example.plain Plain
check "nothing chosen: a view of its own" is "$(books)" "1|1"
check "the new one is in use" is "$(app "$(idOf Plain)" .focused)" true

# 2. Every one in front: a Stack, which the dock's bookend counts whole.
kad setOpenedWindows every '' >/dev/null
use "$a"; press A org.example.front Front
f=$(idOf Front)
check "in front: a Stack in the card's place" is "$(books)" "2|1"
check "the new one in front" is "$(of "$f" .stack) $(of "$a" .behind)" "2 true"
check "and in use" is "$(app "$f" .focused)" true
check "the bookend names both" is "$(board rail Virtual-1 | jq '.books[0] | length')" 2

# 3. A pair chosen: beside the card, though new ones open alone.
kad setOpenedWindows pairs "$own>org.example.beside=beside" >/dev/null
client titledCompanion B 240 160; sleep 1.2; b=$(idOf B)
echo "with B: $(books)"
press B org.example.beside Beside
check "a pair chosen: the two share the view" about "$(share "$b")" 50 2
check "and it is in use" is "$(app "$(idOf Beside)" .focused)" true
echo "beside: $(books)"

# 4. The rest of a view a card was made narrower in.
client titledCompanion C 240 160; sleep 1.2; c=$(idOf C)
kad setOpenedWindows pairs "$own>org.example.apart=alone" >/dev/null
check "a card alone fills its view" about "$(share "$c")" 99 1
# Its place, walked to the left half by the keys: Meta+Shift+Left.
probe keyHeld 105 1 125 42 >/dev/null; sleep 1.2
echo "C now $(of "$c" .frame)"
check "at the left half" about "$(share "$c")" 50 2
check "against the left edge" about "$(of "$c" '.frame[0]')" "$mx" 20
stood=$(of "$c" .frame); had=$(books)
press C org.example.apart Apart
check "one chosen to stand apart leaves the empty half" is "$(books | tr -cd '|' | wc -c)" "$(($(tr -cd '|' <<<"$had" | wc -c) + 1))"
use "$c"; sleep .4
check "and the card stays" is "$(of "$c" .frame)" "$stood"
client titledCompanion D 240 160; sleep 1.5; d=$(idOf D)
check "a new app takes the empty half" is "$(of "$d" '.frame[1]') $(share "$d")" "$(of "$c" '.frame[1]') $(share "$c")"
check "and the card stays there too" is "$(of "$c" .frame)" "$stood"
check "the new one in use" is "$(app "$d" .focused)" true

# 5. One whose ticket comes only once it stands: moved to where it was chosen.
for lands in beside front alone; do
    kad setOpenedWindows pairs "$own>org.example.$lands.late=$lands" >/dev/null
    client titledCompanion "E$lands" 240 160; sleep 1.2; e=$(idOf "E$lands")
    press "E$lands" "org.example.$lands.late" "Late $lands"
    late=$(idOf "Late $lands"); echo "late $lands: $(books) $(of "$late" .frame)"
    case $lands in
    beside) check "late, beside: the two share the view" about "$(share "$e")" 50 2
        check "late, beside: and the new one takes the other half" about "$(share "$late")" 50 2 ;;
    front) check "late, in front: one Stack" is "$(of "$late" .stack) $(of "$e" .behind)" "2 true" ;;
    alone) check "late, apart: a view of its own" about "$(share "$late")" 99 1 ;;
    esac
    check "late, $lands: in use" is "$(app "$late" .focused)" true
done
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board opened: $failures checks failed" >&2; exit 1; fi
echo 'PASS: what a card opens lands where it was chosen, and a new app takes an empty half'
