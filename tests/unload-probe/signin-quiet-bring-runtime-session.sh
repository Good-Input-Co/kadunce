#!/usr/bin/env bash
# signin-quiet where Settings brings apps here.
SIGNIN_POLICY=BringToCurrentDesktop exec bash "$(dirname "$0")/signin-quiet-runtime-session.sh"
