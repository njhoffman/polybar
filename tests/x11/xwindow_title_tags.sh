#!/usr/bin/env bash
# tests/x11/xwindow_title_tags.sh POLYBAR: are tags in a window title shown as
# text, or parsed? (#1701)
#
# Runs a bar with only internal/xwindow on Xvfb (no WM: the script sets
# _NET_SUPPORTED and _NET_ACTIVE_WINDOW itself), makes active a window titled
# with an action tag that would create a file, and clicks the bar. The file must
# not appear. Needs Xvfb, xdotool and python3-xlib. Not part of ctest.
set -u
bin=$1
here=$(cd "$(dirname "$0")" && pwd)
x() { timeout 5 python3 "$here/xprops.py" "$@"; }
d=$(mktemp -d)
printf '[bar/t]\nmodules-left = win\nfont-0 = monospace\nwidth = 400\nheight = 20\n[module/win]\ntype = internal/xwindow\n' >"$d/c.ini"
export DISPLAY=:88
Xvfb $DISPLAY -noreset -screen 0 800x600x24 >/dev/null 2>&1 & xvfb=$!
cleanup() { kill "${pb-}" "${win-}" "$xvfb" 2>/dev/null; rm -rf "$d"; }
trap cleanup EXIT
sleep 1
x supported
python3 "$here/xprops.py" window "%{A1:touch $d/clicked:}CLICK%{A}" >"$d/win" & win=$!
timeout 20 "$bin" -c "$d/c.ini" -q t >"$d/log" 2>&1 & pb=$!
sleep 2
other=$(head -1 "$d/win")
echo "binary: $("$bin" --version | head -1)"
[[ -n $(x bar) && -n $other ]] || { echo "no bar or no titled window"; cat "$d/log"; exit 1; }
x active "$other"; sleep 1
xdotool mousemove 20 10 click 1; sleep 1
grep -i "error" "$d/log" | head -3
[[ -e $d/clicked ]] && { echo "FAIL: clicking the bar ran the command in the window title"; exit 1; }
echo "ok"
