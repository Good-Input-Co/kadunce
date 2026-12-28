#!/usr/bin/env bash
# An app is carried onto the middle of another: both, as one Stack, were put there.
set -uo pipefail
source "$(dirname "$0")/signin-placed-by.bash"
use Mail
probe serverDecorate "$(id Mail)" >/dev/null; sleep 1
use Notes; use Mail; key 48
board boardState | jq -c --arg on "$(id Notes)" '.[] | select(.id == $on) | {window, drawn, stack}'
read -r x y < <(probe titleBarOf "$(id Mail)" | jq -r '"\(.x | floor) \(.y | floor)"')
read -r ox oy < <(point Notes .5 .5)
pull "$x" "$y" "$ox" "$oy" 1.2
check "they are one Stack" is "$(stacked Mail)" 2
opens_with Mail Notes
