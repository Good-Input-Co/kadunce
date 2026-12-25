#!/usr/bin/env bash
# An app is pulled by its edge to another size.
set -uo pipefail
source "$(dirname "$0")/signin-placed-by.bash"
use Mail
probe serverDecorate "$(id Mail)" >/dev/null; sleep 1
before=$(drawn Mail)
read -r x y < <(drawn Mail | jq -r '"\(.[0] + .[2] + 3) \(.[1] + (.[3] / 2 | floor))"')
pull "$x" "$y" $((x - 200)) "$y"
echo "$before then $(drawn Mail)"
check "it is another size" test "$(drawn Mail)" != "$before"
opens_with Mail
