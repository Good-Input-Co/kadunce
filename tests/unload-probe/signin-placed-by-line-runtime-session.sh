#!/usr/bin/env bash
# The line between two apps is dragged: both are sized by hand.
set -uo pipefail
source "$(dirname "$0")/signin-placed-by.bash"
use Mail; key 48
before=$(drawn Mail)
echo "Mail $before Notes $(drawn Notes) Terminal $(drawn Terminal)"
read -r x y < <(drawn Mail | jq -r '"\(.[0] + .[2] + 5) \(.[1] + (.[3] / 3 | floor))"')
beside=$(for app in Chat Terminal Notes Browser; do drawn "$app" | jq -r --arg app "$app" --argjson x "$x" 'select((.[0] - $x | fabs) < 12) | $app'; done | head -1)
pull "$x" "$y" $((x - 120)) "$y"
check "the line moved" test "$(drawn Mail)" != "$before"
echo "beside it: $beside"
opens_with Mail "$beside"
