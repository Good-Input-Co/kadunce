#!/usr/bin/env bash
# signin-displays-runtime the other way: every app opens on Virtual-0.
SIGNIN_OPENS_ON=Virtual-0 exec bash "$(dirname "$0")/signin-displays-runtime-session.sh"
