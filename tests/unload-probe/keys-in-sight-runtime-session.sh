#!/usr/bin/env bash
# The keys never go to a window on a workspace that is not shown, whoever asks
# for it: Search by its name, KWin for the dock or a link, an application
# raising itself, or a move to another workspace taking the window in use away.
# The answer to Search says whether the window is in sight. With single cards,
# and again with a Board. Needs the tablet fixture, for its cards.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
vdm() { qdbus6 org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager."$@"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $way: $name"; else
        echo "FAIL: keys in sight: $way: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(probe windowFacts | jq -c '[.[] | select(.class | startswith("scene-")) | [.caption, .active, .attention, .desktops]]')"
    fi
}
is() { test "$1" = "$2"; }
fact() { probe windowFacts | jq -r --arg c "$1" "first(.[] | select(.caption == \$c)) | $2"; }
hasKeys() { probe windowFacts | jq -r 'first(.[] | select(.active) | .caption) // "none"'; }
on() { fact "$1" '.desktops | join(",")'; }
idOf() { probe windowIdByCaption "$1"; }
byName() { kad activateApplicationWindow "$(idOf "$1")"; }
# As the dock, a link or the application itself has KWin do.
byKwin() { probe activateWindowId "$(idOf "$1")" >/dev/null; sleep .6; }
shows() { qdbus6 org.kde.KWin /VirtualDesktopManager org.freedesktop.DBus.Properties.Set org.kde.KWin.VirtualDesktopManager current "$1" >/dev/null; sleep .8; }
spread() { kad workspaceContext | jq -r '.cardStage.presentation'; }
policy() { kwriteconfig6 --file kwinrc --group Windows --key ActivationDesktopPolicy "$1"; probe reloadEdgeOptions >/dev/null; sleep .3; }
clicks() {
    local x y
    read -r x y < <(probe windowFacts | jq -r --arg c "$1" 'first(.[] | select(.caption == $c)) | "\(.x + .width / 2 | floor) \(.y + .height / 2 | floor)"')
    probe pointer "$x" "$y" >/dev/null; probe contactButton true >/dev/null; probe contactButton false >/dev/null; sleep .3
}
# A key of the desktop's own, so the person asks and no window does: Spread
# opened and closed again.
shortcut() { probe key 31 125 >/dev/null; sleep .8; probe key 31 125 >/dev/null; sleep .8; }
mkdir -p "$XDG_DATA_HOME/applications"
{ printf '[Desktop Entry]\nType=Application\nName=Many\nExec=true\nActions=new-window;\n\n'
  printf '[Desktop Action new-window]\nName=New Window\nExec=true\n'; } >"$XDG_DATA_HOME/applications/scene-many.desktop"
for name in one here sent; do
    printf '[Desktop Entry]\nType=Application\nName=%s\nExec=true\n' "$name" >"$XDG_DATA_HOME/applications/scene-$name.desktop"
done
kbuildsycoca6 >/dev/null 2>&1
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client hideMain; sleep .4
first=$(vdm current)
vdm createDesktop 1 Second >/dev/null; vdm createDesktop 2 Empty >/dev/null; sleep .4
read -r second empty < <(qdbus6 --literal org.kde.KWin /VirtualDesktopManager org.freedesktop.DBus.Properties.Get \
    org.kde.KWin.VirtualDesktopManager desktops | grep -oE '[0-9a-f]{8}-[0-9a-f-]{27}' | grep -v "$first" | tr '\n' ' ')
walk() {
    policy BringToCurrentDesktop
    shows "$first"
    client appCompanion scene-many Many 420 320; sleep .8
    client appCompanion scene-one One 420 320; sleep .8
    shows "$second"
    client appCompanion scene-here Here 420 320; sleep 1
    # The person is working in it.
    clicks Here
    check 'the window here has the keys' is "$(hasKeys)" Here

    check 'an app that opens new windows, by name: refused' is "$(byName Many)" false; sleep .5
    check 'it stays on its workspace' is "$(on Many)" "$first"
    check 'the keys stay here' is "$(hasKeys)" Here
    byKwin Many
    check 'the same, asked of KWin: it stays there' is "$(on Many)" "$first"
    check 'the same, asked of KWin: the keys come back' is "$(hasKeys)" Here
    kad showCardLine >/dev/null; sleep .7
    shown=$(spread)
    check 'Spread is open' is "$shown" cardLine
    byKwin Many
    check 'with Spread open: Spread stays as it was' is "$(spread)" "$shown"
    check 'with Spread open: the keys come back' test "$(hasKeys)" != Many
    kad showActive >/dev/null; sleep .8

    byKwin One
    check 'an app raising itself stays there' is "$(on One)" "$first"
    check 'an app raising itself gets no keys' is "$(hasKeys)" Here
    check 'an app raising itself asks for attention' is "$(fact One .attention)" true

    check 'an app with one window, by name: brought here' is "$(byName One)" true; sleep .8
    check 'it stands here alone' is "$(on One)" "$second"
    check 'and has the keys' is "$(hasKeys)" One
    probe sendToDesktop One "$first" >/dev/null; sleep .8
    check 'sent back, it leaves the keys here' is "$(hasKeys)" Here
    # Minimized there, it has no place there to be called from.
    for title in One Many; do
        shows "$first"; byKwin "$title"; probe minimizeWindow "$(idOf "$title")" true >/dev/null; sleep .8
        shows "$second"; clicks Here
        if [[ $title == Many ]]; then
            check 'minimized there, one that opens new windows, by name: refused' is "$(byName Many)" false; sleep .8
            check 'it stays there' is "$(on Many)" "$first"
        else
            check 'minimized there, by name: brought here' is "$(byName One)" true; sleep .8
            check 'it stands here alone, not on both, and awake' is "$(on One) $(probe windowMinimized "$(idOf One)")" "$second false"
            check 'and has the keys here' is "$(hasKeys)" One
            shows "$first"; check 'it is not there any more' test "$(hasKeys)" != One; shows "$second"
        fi
        probe sendToDesktop "$title" "$first" >/dev/null; sleep .8
    done
    # Seen there once, it is no longer a window arriving there.
    shows "$first"; byKwin Many; shows "$second"

    # Sent to a workspace not shown since: none holds it yet.
    client appCompanion scene-sent Sent 420 320; sleep .8
    probe sendToDesktop Sent "$empty" >/dev/null; sleep .8
    check 'sent to a workspace not visited, by name: brought here' is "$(byName Sent)" true; sleep .8
    check 'it stands here alone, not on both' is "$(on Sent)" "$second"
    check 'and has the keys here' is "$(hasKeys)" Sent
    probe sendToDesktop Sent "$empty" >/dev/null; sleep .8
    shortcut; byKwin Sent
    check 'the same, asked of KWin by the person: not on both' is "$(on Sent)" "$second"
    probe sendToDesktop Sent "$empty" >/dev/null; sleep .8
    clicks Here; byKwin Sent
    check 'the same, raising itself: it stays there' is "$(on Sent)" "$empty"
    check 'the same, raising itself: no keys' is "$(hasKeys)" Here
    client appCompanion scene-many Sent2 420 320; sleep .8
    probe sendToDesktop Sent2 "$empty" >/dev/null; sleep .8
    check 'one that opens new windows, not visited: refused' is "$(byName Sent2)" false; sleep .4
    check 'it stays there' is "$(on Sent2)" "$empty"
    client closeCompanion Sent; client closeCompanion Sent2; sleep .8; clicks Here

    policy DoNothing
    check "Don't change, by name: refused" is "$(byName One)" false; sleep .5
    check "Don't change, by name: the keys stay here" is "$(hasKeys)" Here
    byKwin One
    check "Don't change, asked of KWin: the keys come back" is "$(hasKeys)" Here

    shows "$empty"
    byKwin One
    check 'on an empty workspace: no window has the keys' is "$(hasKeys)" none
    shows "$second"
    check 'back on the workspace, its window has them' is "$(hasKeys)" Here
    probe sendToDesktop Here "$first" >/dev/null; sleep .8
    check 'the window in use, moved away, leaves the keys behind' is "$(hasKeys)" none
    probe sendToDesktop Here "$second" >/dev/null; sleep .8; byKwin Here
    check 'moved back and asked for, it has them' is "$(hasKeys)" Here

    policy SwitchToOtherDesktop
    check 'taken to the app: answered so' is "$(byName Many)" true; sleep .8
    check 'taken to the app: its workspace is shown' is "$(vdm current)" "$first"
    check 'taken to the app: it has the keys' is "$(hasKeys)" Many
    check 'no window had two owners' test -z "$(kad ownershipViolations)"
    for title in Many One Here; do client closeCompanion "$title"; sleep .3; done
    sleep .5
}
for way in cards board; do
    boards=$([[ $way == board ]] && echo true || echo false)
    kwriteconfig6 --file kaduncerc --group Board --key AnyDisplay "$boards"
    kwriteconfig6 --file kaduncerc --group Board --key Always "$boards"
    qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce; sleep .8
    walk
    qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.unloadEffect kwin4_effect_kadunce; sleep .8
done
((failures == 0)) || exit 1
echo 'PASS: the keys never go to a window on a workspace that is not shown'
