#!/usr/bin/env bash
# No window's title reaches the drive or the journal. Two windows of one
# application come back at sign-in, last one first, to a Board a Kadunce from
# before saved with their titles: each has its own place, and the titles are
# cleared, on every workspace's Board. Then they are stacked, minimized, kept
# in a layout, retitled and left, and nothing written names them.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
kwriteconfig6 --file kaduncerc --group Board --key Always true
one='Quince letter 9083' two='Walrus ledger 4417'
place() { jq -nc --arg title "$1" '{app: "Writer", title: $title, minWidth: 240, minHeight: 160}'; }
old=$(for title in "$one" "$two"; do place "$title"; done | jq -sc '{root: {axis: "across", children: ., weights: [1, 1]}, stacks: [], extent: 1280, view: 0, runs: [2]}')
kwriteconfig6 --file kaduncerc --group BoardSaved --key "Virtual-1@$desktop" "$old"
kwriteconfig6 --file kaduncerc --group BoardSaved --key "Virtual-1@another" \
    "$(jq -c '.stacks = [.root.children]' <<<"$old")"
# Every file of the session but what the test itself wrote, and the journal.
named() { grep -rlaiE 'quince|walrus|9083|4417|"title"' "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_STATE_HOME"; }
clean() { test -z "$(named)" || { named >&2; return 1; }; }
check "the old Boards do name them" grep -q Quince "$XDG_CONFIG_HOME/kaduncerc"
remembered Writer Virtual-1 pane left; remembered Writer Virtual-1 pane right active
sign_in
check "as it starts, the titles saved before are gone" clean
check "and the Boards are still there" test "$(grep -c '"app":"Writer"\|\\"app\\":\\"Writer\\"' "$XDG_CONFIG_HOME/kaduncerc")" -ge 2
point_at Virtual-0
comes_back Writer "$two"; comes_back Writer "$one"
sleep 3
shown() { board boardState | jq -r --argjson names "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" \
    '[.[] | select(.output == "Virtual-1")] | sort_by(.drawn[0]) | map($names[.id]) | join(", ")'; }
check "each is in its own place" is "$(shown)" "$one, $two"
id() { probe windowIdByCaption "$1"; }
probe activateWindowId "$(id "$two")" >/dev/null; sleep .6
probe keyHeld 31 1 125 42 >/dev/null; sleep 1
check "in a Stack: nothing names them" clean
check "in a Stack, they are saved as one" grep -qE 'stacks[^A-Za-z]*\[\[' "$XDG_CONFIG_HOME/kaduncerc"
kad showCardLine >/dev/null; sleep .8; kad showActive >/dev/null; sleep .8
probe minimizeWindow "$(id "$two")" true >/dev/null; sleep 1
probe minimizeWindow "$(id "$two")" false >/dev/null; sleep 1
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.unloadEffect kwin4_effect_kadunce; sleep 1
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce; sleep 1.5
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.unloadEffect kwin4_effect_kadunce; sleep .5
check "and at the end: nothing names them" clean
log="${XDG_RUNTIME_DIR%/runtime}/session.log"
check "the journal has its lines" grep -aq '^Kadunce .*keeps no window titles' "$log"
check "and none names a window by its title" test "$(grep -aicE '^Kadunce.*(quince|walrus)' "$log")" = 0
finish "no title is written"
