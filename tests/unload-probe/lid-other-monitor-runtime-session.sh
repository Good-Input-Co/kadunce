#!/usr/bin/env bash
# One monitor at home, another at work, the device alone between. Whichever is
# plugged in gets the windows that waited, and what was opened at one comes
# along to the other. The first one plugged in beside the second takes back
# only what was not used there, and with two others here nothing is guessed.
set -uo pipefail
source "$(dirname "$0")/signin-displays.bash"
kwriteconfig6 --file kaduncerc --group Board --key Always true
for _ in {1..40}; do qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe >/dev/null 2>&1 && break; sleep .1; done
# KWin knows the two side by side, or it would lay one over the other later.
probe plugOutput 7 >/dev/null; sleep .5; kscreen-doctor output.Virtual-7.position.2560,0 >/dev/null 2>&1; sleep .5
probe unplugOutput Virtual-7 >/dev/null; sleep .5
sign_in; sleep 2.5
point_at Virtual-0; for app in Chat Terminal; do comes_back "$app" "$app"; sleep .7; done
point_at Virtual-1; for app in Mail Browser; do comes_back "$app" "$app"; sleep .7; done
sleep 1
apps=(Chat Terminal Mail Browser)
all() { local app out=; for app in "${apps[@]}"; do out+="$(on "$app") "; done; echo "${out% }"; }
unplug() { probe unplugOutput "$1" >/dev/null; sleep 3; }
plug() { probe plugOutput "$1" >/dev/null; sleep 5; }
V=Virtual
at() { echo "places $(kad workspaceContext | jq -c '[.displayContext.displays[] | [.name, .geometry.x]]')"; check "$1" is "$(all)" "$2"; check "$1: one owner each" one_owner; report "$1"; }
at "at home, two on each" "$V-0 $V-0 $V-1 $V-1"
unplug $V-1; at "between, all on the device" "$V-0 $V-0 $V-0 $V-0"
plug 7; at "at work, the monitor has its two" "$V-0 $V-0 $V-7 $V-7"
point_at $V-7; comes_back Report Report; sleep 1.5; apps+=(Report)
at "one opened at work" "$V-0 $V-0 $V-7 $V-7 $V-7"
unplug $V-7; at "between again" "$V-0 $V-0 $V-0 $V-0 $V-0"
plug 1; at "home again, with the one from work" "$V-0 $V-0 $V-1 $V-1 $V-1"
unplug $V-1; plug 7; at "at work again" "$V-0 $V-0 $V-7 $V-7 $V-7"
# Used there, Mail stays; Browser was not touched.
probe activateWindowId "$(probe windowIdByCaption Mail)" >/dev/null; sleep 1
plug 1; at "the first beside it takes back what was not used" "$V-0 $V-0 $V-7 $V-1 $V-7"
unplug $V-1; unplug $V-7; at "both gone" "$V-0 $V-0 $V-0 $V-0 $V-0"
probe plugOutput 8 >/dev/null; sleep .3; plug 9; at "two others join, nothing is guessed" "$V-0 $V-0 $V-0 $V-0 $V-0"
unplug $V-8; unplug $V-9; plug 7; at "at work once more" "$V-0 $V-0 $V-7 $V-7 $V-7"
kscreen-doctor output.$V-0.disable >/dev/null 2>&1; sleep 3; at "the lid shut" "$V-7 $V-7 $V-7 $V-7 $V-7"
unplug $V-7; at "unplugged with the lid shut" "$V-0 $V-0 $V-0 $V-0 $V-0"
plug 1; at "at home from there" "$V-0 $V-0 $V-1 $V-1 $V-1"
finish "a monitor at home and another at work each have the windows that waited"
