#!/bin/sh
# Sends status line data to Agent Deck, then runs the original status line
# command (given as arguments) with the same input, output and exit code.
here=$(cd "$(dirname "$0")" && pwd)
input=$(cat)
printf '%s' "$input" | /usr/bin/env python3 -S -E "$here/hook.py" >/dev/null 2>&1 &
[ $# -eq 0 ] && exit 0
printf '%s' "$input" | "$@"
