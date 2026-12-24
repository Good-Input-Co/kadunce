# Shared by the signin-displays scenes: a session that starts with nothing open
# and a record of the last one, and apps coming back as KDE restarts them, each
# a program of its own, all on the display holding the pointer.
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
failures=0
report() {
    echo "state $1 $(kad workspaceContext | jq -c '[.applications[] | {title, output, stage, hasCard, pane, focused}] | sort_by(.title)')"
}
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else echo "FAIL: sign-in displays: $name" >&2; failures=$((failures + 1)); report "$name"; fi
}
is() { test "$1" = "$2"; }
desktop=$(qdbus6 org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager.current)
# remembered APP DISPLAY ROLE SIDE [active]: one window of the last session.
windows=()
remembered() {
    windows+=("$(jq -nc --arg app "$1" --arg output "$2" --arg role "$3" --arg side "$4" --arg active "${5:-}" --arg desktop "${stood_on:-$desktop}" \
        '{app: $app, output: $output, desktop: $desktop, role: $role, size: "half", share: 0.5} + (if $side == "" then {} else {side: $side} end)
         + (if $active == "" then {} else {active: true} end)')")
}
# Loads Kadunce as a sign-in does: soon after the compositor, before any window.
sign_in() {
    mkdir -p "${XDG_DATA_HOME}/kadunce"
    printf '%s\n' "${windows[@]}" | jq -s --arg session "${last_session:-the last one}" --argjson offered "${before_that:-null}" \
        '{version: 1, current: {session: $session, savedAt: 1, clean: (($offered == null)), windows: .}}
         + (if $offered then {offered: {session: "one before", savedAt: 1, clean: true, windows: $offered}} else {} end)' \
        >"${XDG_DATA_HOME}/kadunce/workspace-memory.json"
    for _ in {1..40}; do
        if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
        sleep .1
    done
    qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
    sleep .4
}
pids=()
trap 'kill "${pids[@]}" 2>/dev/null || true' EXIT
comes_back() {
    "${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" --opened "$1" "$2" &
    pids+=($!)
    sleep .3
}
point_at() {
    local x y
    read -r x y < <(kad workspaceContext | jq -r --arg at "$1" '.displayContext.displays[] | select(.name == $at) | .geometry | "\(.x + .width / 2 | floor) \(.y + .height / 2 | floor)"')
    probe pointer "$x" "$y"
}
on() { kad workspaceContext | jq -r --arg title "$1" 'first(.applications[] | select(.title == $title)) | .output'; }
# Where each application's windows stand, as "app: display display".
of_app() { probe windowFacts | jq -r --arg app "$1" '[.[] | select(.caption | startswith($app)) | .output] | sort | join(" ")'; }
held_where_they_stand() { kad workspaceContext | jq -e '[.applications[] | select(.hasCard and .stage != .output)] | length == 0'; }
one_owner() { test -z "$(kad ownershipViolations)"; }
finish() {
    if ((failures)); then echo "FAIL: sign-in displays: $failures checks failed" >&2; exit 1; fi
    echo "PASS: $1"
}
