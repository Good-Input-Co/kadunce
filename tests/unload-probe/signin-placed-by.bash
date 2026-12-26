# Shared by the signin-placed-by scenes: signed in with the lid shut, the
# device's own apps wait on the monitor; some are placed one way, the lid
# opens, and those stay while the ones only used go home.
source "$(dirname "$0")/signin-displays.bash"
boards=${SIGNIN_BOARDS:-true}
way=$(basename "$0" -runtime-session.sh); way=${way#signin-placed-by-}
kwriteconfig6 --file kaduncerc --group Board --key Always "$boards"
kscreen-doctor output.Virtual-0.disable >/dev/null 2>&1; sleep .5
# The workspaces apps stood on, where a scene has more than one.
declare -A stood
desks=(org.kde.KWin /VirtualDesktopManager)
add_workspace() { qdbus6 "${desks[@]}" org.kde.KWin.VirtualDesktopManager.createDesktop 1 Second >/dev/null; sleep .3; second=$(qdbus6 --literal "${desks[@]}" org.kde.KWin.VirtualDesktopManager.desktops | grep -o "[0-9a-f-]\{36\}" | sed -n 2p); }
declare -F before_sign_in >/dev/null && before_sign_in
for app in Chat Terminal Mail Notes; do stood_on=${stood[$app]:-$desktop} remembered "$app" Virtual-0 card ""; done
remembered Browser Virtual-1 card '' active
sign_in
point_at Virtual-1
for app in Chat Terminal Mail Notes Browser; do comes_back "$app" "$app"; done
sleep 4
# By window, as an app on another workspace is told of nowhere else.
stands_on() { probe windowFacts | jq -r --arg c "$1" 'first(.[] | select(.caption == $c)) | .output'; }
where() { local app out=; for app in Chat Terminal Mail Notes Browser; do out+="$(stands_on "$app") "; done; echo "${out% }"; }
id() { probe windowIdByCaption "$1"; }
use() { probe activateWindowId "$(id "$1")" >/dev/null; sleep 1; }
# A Meta+Shift key.
key() { probe keyHeld "$1" 1 125 42 >/dev/null; sleep 1.2; }
drawn() { board boardState | jq -c --arg id "$(id "$1")" 'first(.[] | select(.id == $id)) | .drawn | map(floor)'; }
stacked() { board boardState | jq -r --arg id "$(id "$1")" 'first(.[] | select(.id == $id)) | .stack'; }
# A point of an app as it is drawn, across and down it as shares of its size.
point() { drawn "$1" | jq -r --argjson x "$2" --argjson y "$3" '"\(.[0] + .[2] * $x | floor) \(.[1] + .[3] * $y | floor)"'; }
# The hand on a point, pulled to another and let go after resting there.
pull() {
    probe pointer "$1" "$2" >/dev/null; sleep .3
    probe contactButton true >/dev/null; sleep .12
    local i; for i in 1 2 3 4 5; do probe contactMotion $(($1 + ($3 - $1) * i / 5)) $(($2 + ($4 - $2) * i / 5)) >/dev/null; sleep .06; done
    sleep "${5:-.2}"; probe contactButton false >/dev/null; sleep 1.3
}
check "with the lid shut all are on the monitor" is "$(where)" "Virtual-1 Virtual-1 Virtual-1 Virtual-1 Virtual-1"
# opens_with STAY...: the lid opens; those named stay and the device's others go home.
opens_with() {
    local app want=
    for app in Chat Terminal Mail Notes; do [[ " $* " == *" $app "* ]] && want+="Virtual-1 " || want+="Virtual-0 "; done
    report "$way: placed"
    kscreen-doctor output.Virtual-0.enable >/dev/null 2>&1; sleep 4
    report "$way: lid open"
    check "$way: the ones placed stay, the others go home" is "$(where)" "${want}Virtual-1"
    check "none has two owners" one_owner
    finish "$way: only what the person placed since sign-in stays as the lid opens"
}
show() { qdbus6 "${desks[@]}" org.kde.KWin.VirtualDesktopManager.current "$1"; sleep 1.8; }
