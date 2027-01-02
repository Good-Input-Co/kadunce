#!/usr/bin/env bash
set -euo pipefail
project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
case ${KADUNCE_PROBE_SESSION:-session.sh} in
    guest-drawer-runtime-session.sh|guest-beside-runtime-session.sh|guest-float-runtime-session.sh|provenance-runtime-session.sh|active-launch-runtime-session.sh|placement-runtime-session.sh|placement-display-runtime-session.sh|companion-guest-runtime-session.sh|companion-focus-runtime-session.sh|adopt-reach-runtime-session.sh|signin-reach-runtime-session.sh|late-maximize-runtime-session.sh|late-maximize-active-runtime-session.sh|late-maximize-signin-runtime-session.sh|fill-return-runtime-session.sh|notes-focus-runtime-session.sh) ;;
    side-runtime-session.sh|escape-carry-runtime-session.sh|touch-after-carry-runtime-session.sh|sleeping-pane-runtime-session.sh|settle-runtime-session.sh|bento-motion-runtime-session.sh) ;;
    stack-runtime-session.sh|start-cards-runtime-session.sh|minimized-start-runtime-session.sh|minimized-only-runtime-session.sh|sleeping-spread-runtime-session.sh|closing-sleeper-runtime-session.sh|ring-popup-runtime-session.sh|solo-offer-runtime-session.sh|switcher-hidden-runtime-session.sh|gap-runtime-session.sh|active-slide-runtime-session.sh|bento-top-runtime-session.sh|bento-gap-runtime-session.sh|bento-hidden-gap-runtime-session.sh|shadow-runtime-session.sh) ;;
    keyboard-runtime-session.sh|keyboard-minimized-runtime-session.sh|keyboard-chosen-runtime-session.sh|keyboard-dock-runtime-session.sh|keyboard-roll-runtime-session.sh|keyboard-focus-runtime-session.sh|keyboard-search-runtime-session.sh|keyboard-tap-runtime-session.sh|keyboard-table-runtime-session.sh|board-table-stack-runtime-session.sh|board-left-spread-runtime-session.sh|board-home-runtime-session.sh|board-unplug-runtime-session.sh|board-big-runtime-session.sh|board-settings-runtime-session.sh|board-chosen-gone-runtime-session.sh|board-shadow-runtime-session.sh|board-own-size-runtime-session.sh|board-edge-runtime-session.sh|board-sent-slow-runtime-session.sh|board-sent-quick-runtime-session.sh|board-single-runtime-session.sh) ;;
    keyboard-offscreen-runtime-session.sh|keyboard-spread-runtime-session.sh|keyboard-click-runtime-session.sh|keyboard-first-runtime-session.sh|keyboard-board-runtime-session.sh) ;;
    membership-runtime-session.sh|no-touch-runtime-session.sh|spread-display-runtime-session.sh|connected-runtime-session.sh|connected-stacks-runtime-session.sh|stacks-stress-runtime-session.sh|every-display-runtime-session.sh|every-display-wake-runtime-session.sh|every-display-plug-runtime-session.sh|every-display-carry-runtime-session.sh|every-display-pane-runtime-session.sh|every-display-full-runtime-session.sh|every-display-dragout-runtime-session.sh|connected-keys-runtime-session.sh|connected-bento-key-runtime-session.sh|connected-desk-keys-runtime-session.sh|desktop-bezel-runtime-session.sh|output-unplug-runtime-session.sh|monitor-overflow-runtime-session.sh|monitor-unplug-layout-runtime-session.sh|monitor-lone-runtime-session.sh|monitor-full-runtime-session.sh|monitor-grid-runtime-session.sh|monitor-sent-runtime-session.sh|monitor-flee-runtime-session.sh|monitor-side-runtime-session.sh|first-entry-runtime-session.sh|bottom-release-runtime-session.sh|divider-tablet-runtime-session.sh|monitor-return-runtime-session.sh|monitor-bottom-runtime-session.sh|board-gutter-runtime-session.sh|board-line-runtime-session.sh|board-panel-runtime-session.sh|board-stack-return-runtime-session.sh|board-return-runtime-session.sh|card-rail-runtime-session.sh|board-spread-runtime-session.sh|board-gather-runtime-session.sh|board-safety-runtime-session.sh|board-placement-runtime-session.sh|board-tab-runtime-session.sh|board-top-runtime-session.sh|board-off-runtime-session.sh|board-sent-runtime-session.sh|board-books-runtime-session.sh|board-books-wide-runtime-session.sh|board-books-tall-runtime-session.sh|board-any-runtime-session.sh|board-wheel-runtime-session.sh|board-share-runtime-session.sh|board-layout-runtime-session.sh|board-layout-displays-runtime-session.sh|board-bottom-swipe-runtime-session.sh|board-hand-runtime-session.sh|board-bars-runtime-session.sh|board-asleep-runtime-session.sh|board-edges-runtime-session.sh|board-fresh-runtime-session.sh|board-guest-runtime-session.sh|board-arrive-runtime-session.sh|board-day-runtime-session.sh|board-reach-runtime-session.sh|board-reach-hidden-runtime-session.sh|board-keys-runtime-session.sh|board-update-runtime-session.sh|board-leave-runtime-session.sh|board-notes-runtime-session.sh|board-release-runtime-session.sh|board-table-runtime-session.sh|board-table-stack-runtime-session.sh|board-left-spread-runtime-session.sh|board-home-runtime-session.sh|board-unplug-runtime-session.sh|board-big-runtime-session.sh|board-single-runtime-session.sh|board-books-switch-runtime-session.sh|board-books-deal-runtime-session.sh|board-books-hand-runtime-session.sh|board-stack-runtime-session.sh|board-two-runtime-session.sh|board-two-gone-runtime-session.sh|board-alone-runtime-session.sh|carried-icon-runtime-session.sh|board-opened-runtime-session.sh|board-far-runtime-session.sh|signin-displays-runtime-session.sh|signin-displays-back-runtime-session.sh|signin-displays-cards-runtime-session.sh|signin-displays-late-runtime-session.sh|signin-displays-late-cards-runtime-session.sh|board-put-back-runtime-session.sh|board-line-stop-runtime-session.sh|board-turn-runtime-session.sh|board-slow-runtime-session.sh|board-workspaces-runtime-session.sh|signin-again-runtime-session.sh|signin-quiet-runtime-session.sh|signin-quiet-bring-runtime-session.sh|signin-workspaces-runtime-session.sh|signin-books-runtime-session.sh|titles-off-drive-runtime-session.sh|signin-elsewhere-runtime-session.sh|signin-touched-runtime-session.sh|signin-touched-cards-runtime-session.sh|signin-opened-runtime-session.sh|signin-removed-runtime-session.sh|signin-start-runtime-session.sh|signin-start-cards-runtime-session.sh|signin-start-first-runtime-session.sh|signin-start-new-runtime-session.sh|table-sheet-runtime-session.sh|lid-runtime-session.sh|signin-workspaces-cards-runtime-session.sh|lid-monitor-runtime-session.sh|board-settings-runtime-session.sh|board-chosen-gone-runtime-session.sh|board-shadow-runtime-session.sh|board-own-size-runtime-session.sh|board-edge-runtime-session.sh|board-sent-slow-runtime-session.sh|board-sent-quick-runtime-session.sh|unseen-size-runtime-session.sh|board-close-runtime-session.sh|signin-restores-runtime-session.sh|signin-restores-never-runtime-session.sh|board-lift-runtime-session.sh|board-whole-runtime-session.sh|board-empty-runtime-session.sh|card-side-over-runtime-session.sh|carry-interrupted-runtime-session.sh|carry-interrupted-cards-runtime-session.sh|card-turn-back-runtime-session.sh|keys-in-sight-runtime-session.sh|signin-restores-none-runtime-session.sh|lid-blink-runtime-session.sh|lid-socket-runtime-session.sh|lid-other-monitor-runtime-session.sh|signin-docked-runtime-session.sh|signin-docked-silent-runtime-session.sh|signin-docked-fills-runtime-session.sh|signin-placed-runtime-session.sh|signin-placed-cards-runtime-session.sh|lid-cards-runtime-session.sh|lid-socket-cards-runtime-session.sh|signin-placed-by-dock-runtime-session.sh|signin-placed-by-keys-cards-runtime-session.sh|signin-placed-by-keys-runtime-session.sh|signin-placed-by-layout-runtime-session.sh|signin-placed-by-line-runtime-session.sh|signin-placed-by-menu-runtime-session.sh|signin-placed-by-nobody-runtime-session.sh|signin-placed-by-put-back-runtime-session.sh|signin-placed-by-size-runtime-session.sh|signin-placed-by-stack-runtime-session.sh|dock-hears-runtime-session.sh|board-dialogs-runtime-session.sh|board-told-runtime-session.sh|board-over-runtime-session.sh|board-room-runtime-session.sh) ;;
    lifetime-runtime-session.sh|ownership-session.sh|ownership-transition-session.sh) ;;
    spread-fingers-runtime-session.sh|flick-ask-runtime-session.sh|stack-still-runtime-session.sh) ;;
    active-admission-session.sh) ;;
    settings-frost-runtime-session.sh|area-picture-runtime-session.sh) ;;
    session-end-glass-runtime-session.sh) ;;
    connected-sizes-runtime-session.sh) ;;
    launch-runtime-session.sh) ;;
    native-entry-runtime-session.sh|x11-native-entry-runtime-session.sh|x11-tablet-runtime-session.sh|x11-fill-return-runtime-session.sh|x11-repeat-move-runtime-session.sh) ;;
    card-exit-runtime-session.sh|bento-exit-partner-runtime-session.sh|spread-bento-top-runtime-session.sh|spread-pair-close-runtime-session.sh|spread-pair-drop-runtime-session.sh|solo-stack-halves-runtime-session.sh|bento-key-sleeper-runtime-session.sh|first-carry-runtime-session.sh|dialog-runtime-session.sh|dialog-late-runtime-session.sh|dialog-electron-runtime-session.sh|dialog-card-runtime-session.sh|dialog-waiting-runtime-session.sh|desktop-switch-runtime-session.sh|desktop-switch-bento-runtime-session.sh) ;;
    table-preview-runtime-session.sh|table-multidisplay-runtime-session.sh|table-runtime-session.sh|table-pointer-runtime-session.sh|table-stack-runtime-session.sh|table-stack-layout-runtime-session.sh|table-spread-runtime-session.sh|spread-signal-runtime-session.sh|empty-spread-runtime-session.sh|context-line-runtime-session.sh|desktop-settings-runtime-session.sh|caller-fence-runtime-session.sh) ;;
    x11-client-runtime-session.sh|x11-baseline-runtime-session.sh|x11-action-runtime-session.sh|x11-exit-runtime-session.sh) ;;
    session.sh|bento-session.sh|snap-session.sh|contact-session.sh|runtime-session.sh|tablet-runtime-session.sh|line-runtime-session.sh|local-runtime-session.sh|desktop-runtime-session.sh|x11-runtime-session.sh|exit-runtime-session.sh|trace-runtime-session.sh) ;;
    *) echo 'Unknown isolated probe session' >&2; exit 1 ;;
esac
unload_root=$(mktemp -d /tmp/kadunce-unload-test.XXXXXX)
output_count=1
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == ownership-transition-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == ownership-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == bento-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == contact-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == active-admission-session.sh ]]; then output_count=2; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == *runtime-session.sh ]]; then output_count=2; test -d "${KADUNCE_RUNTIME_BUILD:?runtime build required}/bin"; fi
# The Bento key goes to a monitor while one is attached, so its scene runs
# the tablet alone.
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == bento-key-sleeper-runtime-session.sh ]]; then output_count=1; fi
# Two Boards beside the card display, which never takes one.
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == board-two-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-two-gone-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-settings-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-chosen-gone-runtime-session.sh ]]; then output_count=3; fi
# Connected is proven on one monitor, which holds Spread for want of a touchscreen.
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == connected-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == connected-stacks-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == stacks-stress-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == connected-sizes-runtime-session.sh ]]; then output_count=1; fi
if [[ -n ${KADUNCE_TEST_OUTPUT_COUNT:-} ]]; then
    [[ $KADUNCE_TEST_OUTPUT_COUNT == 1 || $KADUNCE_TEST_OUTPUT_COUNT == 2 ]] || exit 2
    output_count=$KADUNCE_TEST_OUTPUT_COUNT
fi
# A layout reaches its full pane count only on a monitor-sized display.
output_width=1280 output_height=800
export KADUNCE_DAY_SHAPE=${KADUNCE_DAY_SHAPE:-1280x800}
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == monitor-full-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == monitor-grid-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == connected-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == connected-stacks-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == stacks-stress-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == every-display-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == every-display-wake-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == every-display-plug-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == every-display-carry-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == every-display-pane-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == every-display-full-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == every-display-dragout-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == connected-keys-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == connected-bento-key-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == connected-desk-keys-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-spread-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-gather-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-safety-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-stack-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-placement-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-tab-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-top-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-off-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-sent-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-books-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-books-hand-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-far-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-two-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-two-gone-runtime-session.sh ]]; then
    output_width=2560 output_height=1440
fi
case ${KADUNCE_PROBE_SESSION:-session.sh} in
    board-layout-runtime-session.sh|board-layout-displays-runtime-session.sh) output_width=2195 output_height=1463 ;;
    board-arrive-runtime-session.sh|board-day-runtime-session.sh|board-reach-runtime-session.sh|board-reach-hidden-runtime-session.sh) output_width=${KADUNCE_DAY_SHAPE%x*} output_height=${KADUNCE_DAY_SHAPE#*x} ;;
    board-books-wide-runtime-session.sh) output_width=3440 output_height=1440 ;;
    board-books-deal-runtime-session.sh) output_width=2195 output_height=1463 ;;
    board-books-tall-runtime-session.sh) output_width=1440 output_height=2560 ;;
esac
# A 1080p monitor is Connected, though its panels leave less room than that.
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == connected-sizes-runtime-session.sh ]]; then
    output_width=1920 output_height=1080
fi
scale_args=()
case ${KADUNCE_PROBE_SESSION:-session.sh} in
    spread-fingers-runtime-session.sh|spread-bento-top-runtime-session.sh|spread-pair-close-runtime-session.sh|spread-pair-drop-runtime-session.sh|solo-stack-halves-runtime-session.sh|flick-ask-runtime-session.sh) scalable=1 ;;
    keyboard-runtime-session.sh|keyboard-offscreen-runtime-session.sh) scalable=1 ;;
    *) scalable=0 ;;
esac
session_script="$project_dir/tests/unload-probe/${KADUNCE_PROBE_SESSION:-session.sh}"
scaled_env=()
if ((scalable)) && [[ -n ${KADUNCE_TEST_SCALE:-} ]]; then
    # The Z13 panel at its own scale, where logical and device pixels differ.
    output_width=2560 output_height=1600
    if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == spread-fingers-runtime-session.sh ]]; then
        scale_args=(--scale "$KADUNCE_TEST_SCALE")
    else
        scaled_env=(KADUNCE_TEST_SCALE="$KADUNCE_TEST_SCALE" KADUNCE_SCALED_SESSION="$session_script")
        session_script="$project_dir/tests/unload-probe/scale-tablet.bash"
    fi
fi
echo "Isolated unload evidence: $unload_root"
kwin_binary=${KADUNCE_TEST_KWIN:-kwin_wayland}
if [[ -n ${KADUNCE_TEST_KWIN:-} ]]; then
    # An opt-in, disposable compositor build only; never replace the live KWin.
    [[ $kwin_binary == /tmp/* && -x $kwin_binary ]] || {
        echo 'KADUNCE_TEST_KWIN must name an executable disposable /tmp build' >&2
        exit 1
    }
fi
resolved_kwin=$(command -v -- "$kwin_binary")
sha256sum "$resolved_kwin" >"$unload_root/compositor.sha256"
ldd "$resolved_kwin" >"$unload_root/compositor-libraries.txt"
kwin_library=$(awk '$1 == "libkwin.so.6" && $2 == "=>" {print $3}' "$unload_root/compositor-libraries.txt")
if [[ -n $kwin_library && -r $kwin_library ]]; then
    sha256sum "$kwin_library" >>"$unload_root/compositor.sha256"
fi
# A caller running many sessions builds the probe once and names it here; the
# build is identical for every session, so rebuilding it per session only adds time.
if [[ -n ${KADUNCE_PROBE_BUILD:-} ]]; then
    test -d "$KADUNCE_PROBE_BUILD/bin"
    ln -s "$KADUNCE_PROBE_BUILD" "$unload_root/build"
else
    cmake -S "$project_dir/tests/unload-probe" -B "$unload_root/build" -DBUILD_TESTING=OFF >"$unload_root/build.log" 2>&1
    cmake --build "$unload_root/build" -j2 >>"$unload_root/build.log" 2>&1
fi
mkdir -p "$unload_root/runtime" "$unload_root/config" "$unload_root/data" "$unload_root/state"
chmod 700 "$unload_root/runtime"
# With no touchscreen, Kadunce puts Spread on the largest display. The scenes
# were written for virtual outputs that hold no cards unless the tablet
# fixture's touchscreen drives one, so each keeps cards to a touchscreen,
# except the ones that prove the choice itself and Connected on a monitor.
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} != spread-display-runtime-session.sh && ${KADUNCE_PROBE_SESSION:-session.sh} != connected-runtime-session.sh && ${KADUNCE_PROBE_SESSION:-session.sh} != connected-stacks-runtime-session.sh && ${KADUNCE_PROBE_SESSION:-session.sh} != stacks-stress-runtime-session.sh && ${KADUNCE_PROBE_SESSION:-session.sh} != connected-sizes-runtime-session.sh ]]; then
    kwriteconfig6 --file "$unload_root/config/kaduncerc" --group Spread --key WithoutTouchscreen false
fi
# Every scene runs what a person gets by default: every display holds its own
# cards, each sized by its room. Only the scenes about a display kept as
# ordinary windows (CARD-LIFECYCLE.md § 11, `OtherDisplays=windows`) keep the
# monitor that way: its own layout, the windows it organizes, what it hands
# back, and Spread taking every card along when it moves, where by default
# the display it leaves keeps its own.
case ${KADUNCE_PROBE_SESSION:-session.sh} in
    monitor-*-runtime-session.sh|desktop-runtime-session.sh|spread-display-runtime-session.sh|first-entry-runtime-session.sh|placement-display-runtime-session.sh|line-runtime-session.sh|tablet-runtime-session.sh|output-unplug-runtime-session.sh|table-multidisplay-runtime-session.sh)
        kwriteconfig6 --file "$unload_root/config/kaduncerc" --group Spread --key OtherDisplays windows ;;
esac
# What came with the Board to a display of cards is on once any display has
# one. These scenes are about that; the rest run without it, as by default.
case ${KADUNCE_PROBE_SESSION:-session.sh} in
    spread-pair-*-runtime-session.sh|solo-stack-halves-runtime-session.sh|bento-hidden-gap-runtime-session.sh|card-rail-runtime-session.sh|sleeping-pane-runtime-session.sh|side-runtime-session.sh|bento-motion-runtime-session.sh|spread-bento-top-runtime-session.sh)
        kwriteconfig6 --file "$unload_root/config/kaduncerc" --group Board --key Elsewhere true ;;
esac
# Every display has a Board. The scenes begin with one switch for each, off, so
# each says which it is about; only those about the default leave it as it is.
case ${KADUNCE_PROBE_SESSION:-session.sh} in
    board-fresh-runtime-session.sh|board-settings-runtime-session.sh|board-chosen-gone-runtime-session.sh|board-shadow-runtime-session.sh|board-table-stack-runtime-session.sh|board-own-size-runtime-session.sh|board-edge-runtime-session.sh|board-sent-slow-runtime-session.sh|board-sent-quick-runtime-session.sh|board-dialogs-runtime-session.sh|board-told-runtime-session.sh|board-over-runtime-session.sh|board-room-runtime-session.sh|keyboard-board-runtime-session.sh) ;;
    *) kwriteconfig6 --file "$unload_root/config/kaduncerc" --group Board --key Always false ;;
esac
# A Board's views fill the screen, on any display, by default. The Board's own
# scenes begin without either; those about them turn on what they are about,
# and Table's and the hand's run as a person has it, with neither named.
case ${KADUNCE_PROBE_SESSION:-session.sh} in
    board-dialogs-runtime-session.sh|board-told-runtime-session.sh|board-over-runtime-session.sh|board-room-runtime-session.sh|board-bottom-swipe-runtime-session.sh|board-put-back-runtime-session.sh|board-table-runtime-session.sh|board-table-stack-runtime-session.sh|board-left-spread-runtime-session.sh|board-wheel-runtime-session.sh|board-share-runtime-session.sh|board-layout-runtime-session.sh|board-layout-displays-runtime-session.sh|board-hand-runtime-session.sh|board-bars-runtime-session.sh|board-asleep-runtime-session.sh|board-edges-runtime-session.sh|board-fresh-runtime-session.sh|board-guest-runtime-session.sh|board-arrive-runtime-session.sh|board-day-runtime-session.sh|board-reach-runtime-session.sh|board-reach-hidden-runtime-session.sh|board-keys-runtime-session.sh|board-update-runtime-session.sh|board-leave-runtime-session.sh|board-notes-runtime-session.sh|board-release-runtime-session.sh|board-turn-runtime-session.sh|board-slow-runtime-session.sh|board-settings-runtime-session.sh|board-chosen-gone-runtime-session.sh|board-shadow-runtime-session.sh|board-own-size-runtime-session.sh|board-edge-runtime-session.sh|board-sent-slow-runtime-session.sh|board-sent-quick-runtime-session.sh|unseen-size-runtime-session.sh) ;;
    board-*-runtime-session.sh)
        kwriteconfig6 --file "$unload_root/config/kaduncerc" --group Board --key WholeViews false
        kwriteconfig6 --file "$unload_root/config/kaduncerc" --group Board --key AnyDisplay false ;;
esac
xwayland_args=()
xwayland_launcher=()
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == x11*runtime-session.sh ]]; then
    xwayland_args=(--xwayland)
    xwayland_launcher=(python3 "$project_dir/tests/private-xwayland.py")
fi
input_method_args=()
session_env=()
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == desktop-switch*-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == dialog-card-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == output-unplug-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == monitor-overflow-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == sleeping-spread-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == ring-popup-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == card-exit-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == bento-exit-partner-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == stack-still-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == settings-frost-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == session-end-glass-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == area-picture-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == shadow-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-@(close|whole|dialogs|over)-runtime-session.sh ]]; then
    session_env=(KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1)
fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == table-*runtime-session.sh ]]; then
    # Software rendering switches KWin's animations off; the slide must run
    # for the session to prove a Table switch stays out of it.
    session_env=(KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1 KWIN_EFFECTS_FORCE_ANIMATIONS=1)
fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == @(line|tablet|exit)-runtime-session.sh ]]; then
    # The same, for a session that sees a card on its way to its place.
    session_env=(KWIN_EFFECTS_FORCE_ANIMATIONS=1)
fi
shortcut_args=(--no-global-shortcuts)
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == table-pointer-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == spread-fingers-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-gutter-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == card-turn-back-runtime-session.sh ]]; then
    # Table's own key, a push into a top-left corner, and Meta tapped by itself. KWin serves both only with
    # global shortcuts on; this compositor's input is its own either way.
    shortcut_args=()
fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == card-turn-back-runtime-session.sh ]]; then
    # KWin's key for the next display, on one Cards leaves to it.
    kwriteconfig6 --file "$unload_root/config/kglobalshortcutsrc" --group kwin --key "Window to Next Screen" "Meta+F9,none,Move Window to Next Screen"
fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == desktop-settings-runtime-session.sh ]]; then
    # The person's own settings: per-display switching and the pop-up both on.
    kwriteconfig6 --file "$unload_root/config/kwinrc" --group Windows --key PerOutputVirtualDesktops true
    kwriteconfig6 --file "$unload_root/config/kwinrc" --group Plugins --key desktopchangeosdEnabled true
fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == keyboard-*runtime-session.sh ]]; then
    # Lets the session photograph its own private outputs.
    session_env=(KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1)
    # A real input-method client, started by this private compositor only.
    input_method=$(command -v -- "${KADUNCE_TEST_INPUT_METHOD:-shuffle-keyboard}") || {
        echo 'keyboard-runtime needs an input method; name one in KADUNCE_TEST_INPUT_METHOD' >&2
        exit 1
    }
    input_method_args=(--inputmethod "$input_method")
    keyboard_mode=2
    case ${KADUNCE_PROBE_SESSION:-session.sh} in
        # Plasma's touch-only setting, as the tablet has it, from the first
        # moment: what a touch unlocks is part of what these scenes measure.
        keyboard-offscreen-runtime-session.sh|keyboard-spread-runtime-session.sh|keyboard-board-runtime-session.sh|keyboard-click-runtime-session.sh|keyboard-first-runtime-session.sh) keyboard_mode=1 ;;
    esac
    kwriteconfig6 --file "$unload_root/config/kwinrc" --group Wayland --key VirtualKeyboardMode "$keyboard_mode"
fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == contact-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == connected-stacks-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == stacks-stress-runtime-session.sh || ${#xwayland_args[@]} != 0 ]]; then
    kwriteconfig6 --file "$unload_root/config/kwinrc" --group org.kde.kdecoration2 --key library org.kde.breeze
fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == board-*runtime-session.sh && ${KADUNCE_PROBE_SESSION:-session.sh} != board-share-runtime-session.sh ]]; then
    # A short hold, as those scenes rest a hand only briefly. board-share has
    # the one Shuffle comes with, and changes it while Kadunce runs.
    kwriteconfig6 --file "$unload_root/config/kwinrc" --group Effect-kadunce --key StackPauseMs 200
fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == @(shadow|board-shadow)-runtime-session.sh ]]; then
    # No title bar of KWin's, as Shuffle's windows have none that casts its
    # own shadow, so Kadunce trims the window and casts the card's.
    kwriteconfig6 --file "$unload_root/config/kwinrc" --group org.kde.kdecoration2 --key NoPlugin true
fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == gap-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == divider-tablet-runtime-session.sh ]]; then
    # Breeze with no borders keeps an invisible resize border outside a
    # window's frame, as an application drawing its own title bar does.
    kwriteconfig6 --file "$unload_root/config/kwinrc" --group org.kde.kdecoration2 --key library org.kde.breeze
    kwriteconfig6 --file "$unload_root/config/kwinrc" --group org.kde.kdecoration2 --key BorderSize None
fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == gap-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == divider-tablet-runtime-session.sh ]]; then
    # A cursor theme with the shapes the gutters hold, so the scene reads the
    # shape KWin shows rather than an image no theme drew.
    python3 - "$unload_root/data/icons/kadunce-test/cursors" <<'XCURSOR'
import pathlib, struct, sys
target = pathlib.Path(sys.argv[1])
target.mkdir(parents=True)
size = 24
pixels = struct.pack('<' + 'I' * size * size, *([0xff000000] * size * size))
image = struct.pack('<9I', 36, 0xfffd0002, size, 1, size, size, 0, 0, 0) + pixels
data = struct.pack('<4sIII', b'Xcur', 16, 0x10000, 1) + struct.pack('<3I', 0xfffd0002, size, 28) + image
for name in ('default', 'col-resize', 'row-resize', 'kadunce-page-left', 'kadunce-page-right'):
    (target / name).write_bytes(data)
XCURSOR
    kwriteconfig6 --file "$unload_root/config/kcminputrc" --group Mouse --key cursorTheme kadunce-test
    kwriteconfig6 --file "$unload_root/config/kcminputrc" --group Mouse --key cursorSize 24
    session_env+=(XCURSOR_THEME=kadunce-test XCURSOR_SIZE=24)
fi
# Slowed so that a film has every stage of a card's leaving.
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} =~ ^board-(close|whole)-runtime-session.sh$ ]]; then
    kwriteconfig6 --file "$unload_root/config/kdeglobals" --group KDE --key AnimationDurationFactor 6
    # What is freed is written over, so a use of it later shows.
    session_env+=(MALLOC_PERTURB_=165)
fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == board-two-gone-runtime-session.sh ]]; then
    # The same: the workspace's own records are gone by the time it is asked.
    session_env+=(MALLOC_PERTURB_=165)
fi
# Table's touch scene walks every gesture Table has, renaming included.
session_timeout=40s
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == table-runtime-session.sh ]]; then session_timeout=70s; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == session-end-glass-runtime-session.sh ]]; then session_timeout=70s; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == line-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == first-entry-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == spread-display-runtime-session.sh ]]; then session_timeout=60s; fi
# Each bottom-edge exit on the card display, by pointer and by touch.
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == card-exit-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == guest-float-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == connected-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == every-display-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == every-display-wake-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == every-display-plug-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == every-display-carry-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == every-display-pane-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == every-display-full-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == every-display-dragout-runtime-session.sh ]]; then session_timeout=120s; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == connected-stacks-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == stacks-stress-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == connected-keys-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == connected-bento-key-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == connected-desk-keys-runtime-session.sh ]]; then session_timeout=240s; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == keyboard-offscreen-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == keyboard-spread-runtime-session.sh ]]; then session_timeout=180s; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == keyboard-tap-runtime-session.sh ]]; then session_timeout=90s; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == @(spread-fingers|lid-other-monitor)-runtime-session.sh ]]; then session_timeout=180s; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == @(connected-sizes|unseen-size)-runtime-session.sh ]]; then session_timeout=180s; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == stacks-stress-runtime-session.sh ]]; then session_timeout=480s; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == board-*-runtime-session.sh ]]; then session_timeout=90s; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == board-hand-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-close-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-turn-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-bars-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-arrive-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-release-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == board-leave-runtime-session.sh ]]; then session_timeout=150s; fi
# A card carried by hand takes both its displays and a Stack: some 160 s on GitHub.
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == board-hand-runtime-session.sh ]]; then session_timeout=210s; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == board-@(wheel|slow|sent-quick|settings|own-size)-runtime-session.sh ]]; then session_timeout=180s; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == dock-hears-runtime-session.sh ]]; then session_timeout=240s; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == board-put-back-runtime-session.sh ]]; then session_timeout=600s; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == @(connected-stacks|every-display-carry)-runtime-session.sh ]]; then session_timeout=420s; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == @(board-line-stop|board-empty|board-dialogs|board-told|board-over|card-side-over)-runtime-session.sh ]]; then session_timeout=150s; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == @(card-turn-back|keys-in-sight)-runtime-session.sh ]]; then session_timeout=180s; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == carry-interrupted*-runtime-session.sh ]]; then session_timeout=400s; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == board-keys-runtime-session.sh ]]; then session_timeout=180s; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == board-@(share|layout-displays)-runtime-session.sh ]]; then session_timeout=300s; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == board-@(day|reach|reach-hidden|workspaces)-runtime-session.sh ]]; then session_timeout=${KADUNCE_DAY_TIME:-400s}; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == solo-stack-halves-runtime-session.sh ]]; then session_timeout=150s; fi
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == guest-beside-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == table-spread-runtime-session.sh || ${KADUNCE_PROBE_SESSION:-session.sh} == spread-bento-top-runtime-session.sh ]]; then session_timeout=120s; fi
# Scenes drive Kadunce with bus tools, which it refuses outside a private
# compositor. The scene that proves the refusal keeps it, in a home of its own.
caller_env=(KADUNCE_NO_CALLER_CHECKS=1)
if [[ ${KADUNCE_PROBE_SESSION:-session.sh} == caller-fence-runtime-session.sh ]]; then
    mkdir -p "$unload_root/home"
    caller_env=(HOME="$unload_root/home")
fi
# Every log line, Kadunce's included, goes to this session's log, not the
# journal of the person whose machine runs the test.
timeout "$session_timeout" env "${caller_env[@]}" "${session_env[@]}" "${scaled_env[@]}" QT_FORCE_STDERR_LOGGING=1 XDG_RUNTIME_DIR="$unload_root/runtime" \
    XDG_CONFIG_HOME="$unload_root/config" XDG_DATA_HOME="$unload_root/data" \
    XDG_STATE_HOME="$unload_root/state" QT_PLUGIN_PATH="$unload_root/build/bin:${KADUNCE_RUNTIME_BUILD:-/nonexistent}/bin" \
    KADUNCE_UNLOAD_PROBE_BUILD="$unload_root/build" KWIN_COMPOSE=O2 \
    LIBGL_ALWAYS_SOFTWARE=1 QT_WAYLAND_RECONNECT=0 \
    dbus-run-session -- "${xwayland_launcher[@]}" "$kwin_binary" --virtual --width "$output_width" --height "$output_height" "${scale_args[@]}" --output-count "$output_count" \
    --no-lockscreen "${shortcut_args[@]}" --no-kactivities "${xwayland_args[@]}" "${input_method_args[@]}" \
    --exit-with-session "$session_script" >"$unload_root/session.log" 2>&1
rg '^PASS:' "$unload_root/session.log"
# Whatever a scene checks, the card book holds every card throughout: a record
# of a card's status that disagrees with another fails the scene
# (ARCHITECTURE.md, the card book).
if rg -a 'Kadunce card book:' "$unload_root/session.log" >&2; then
    echo "FAIL: the card book named a mismatch in ${KADUNCE_PROBE_SESSION:-session.sh}" >&2
    exit 1
fi
# Nor is a window's title written, whatever a scene does (TitleMark.h).
if rg -q '\\?"title\\?"' "$unload_root/config/kaduncerc"; then
    echo "FAIL: a window title was saved in ${KADUNCE_PROBE_SESSION:-session.sh}" >&2
    exit 1
fi
# Keep bounded test artifacts/logs for inspection. Never install this probe.
