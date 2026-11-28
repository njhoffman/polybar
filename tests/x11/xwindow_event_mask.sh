#!/usr/bin/env bash
# tests/x11/xwindow_event_mask.sh POLYBAR: does internal/xwindow wipe the bar window's own event
# mask when the bar becomes the active window and then stops being it? (#3243)
#
# Runs a bar with only internal/xwindow on Xvfb (no WM: the script sets
# _NET_SUPPORTED and _NET_ACTIVE_WINDOW itself) and prints the event mask X has
# for the bar window at each step; all three lines must list ButtonPress. Needs
# Xvfb, xterm, xdotool and python3-xlib. Not part of ctest.
set -u
bin=$1
here=$(cd "$(dirname "$0")" && pwd)
x() { timeout 5 python3 "$here/xprops.py" "$@"; }
d=$(mktemp -d)
printf '[bar/t]\nmodules-left = win\nfont-0 = monospace\n[module/win]\ntype = internal/xwindow\n' >"$d/c.ini"
export DISPLAY=:89
Xvfb $DISPLAY -noreset -screen 0 800x600x24 >/dev/null 2>&1 & xvfb=$!
cleanup() { kill "${pb-}" "${xt-}" "$xvfb" 2>/dev/null; rm -rf "$d"; }
trap cleanup EXIT
sleep 1
x supported
xterm -T other >/dev/null 2>&1 & xt=$!
timeout 20 "$bin" -c "$d/c.ini" -q t >"$d/log" 2>&1 & pb=$!
sleep 2
bar=$(x bar)
other=$(timeout 5 xdotool search --name '^other$' | head -1)
echo "binary:          $("$bin" --version | head -1)"
[[ -n $bar && -n $other ]] || { echo "no bar ($bar) or other window ($other)"; cat "$d/log"; exit 1; }
echo "bar at start:    $(x mask "$bar")"
x active "$bar"; sleep 1
echo "bar active:      $(x mask "$bar")"
x active "$other"; sleep 1
echo "after focus out: $(x mask "$bar")"
grep -i "error" "$d/log" | head -3
[[ $(x mask "$bar") == *ButtonPress* ]] || { echo "FAIL: the bar lost its event mask"; exit 1; }
echo "ok"
