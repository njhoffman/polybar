#!/usr/bin/env bash
# tests/x11/active_monitor.sh POLYBAR: inactive-background, inactive-opacity,
# inactive-background-N with inactive-background-gradient and
# inactive-background-opacity,
# and xwindow's pin-output / pin-show-last with two monitors.
#
# One Xvfb screen split into two RandR monitors (L at x 0, R at x 800). The EWMH
# root properties a WM such as i3 sets are written by hand: a viewport per
# desktop (desktop 0 on L, 1 on R) and the current desktop. A bar on L must
# show its background while desktop 0 is current and inactive-background (and
# _NET_WM_WINDOW_OPACITY = inactive-opacity) while desktop 1 is. A second bar
# on L, printing (-s), has an xwindow module with pin-output: the title of the
# active window while it is on L, the last one active on L while focus is on R
# (pin-show-last), and label-empty once that window is gone. A third bar on L,
# at the bottom, fades its background from the edges to the middle (horizontal
# stops red, clear, red) at half opacity while inactive: without a compositor
# the screen shows the premultiplied color, so half red at the edges and black
# in the middle; its center and right blocks (blank text) follow the same
# fade, laid in bar coordinates, rather than starting it over at their own
# left edge. Needs Xvfb, xrandr
# and python3-xlib.
set -u
bin=$1
here=$(cd "$(dirname "$0")" && pwd)
d=$(mktemp -d)
cat >"$d/c.ini" <<INI
[bar/t]
monitor = L
width = 400
height = 20
background = #ff0000
inactive-background = #0000ff
inactive-opacity = 0.5
font-0 = monospace
modules-left = k
[module/k]
type = custom/text
format = " "
[bar/g]
monitor = L
bottom = true
width = 400
height = 20
background = #ff0000
inactive-background-0 = #ff0000
inactive-background-1 = #00ff0000
inactive-background-2 = #ff0000
inactive-background-gradient = horizontal
inactive-background-opacity = 0.5
font-0 = monospace
modules-left = k
modules-center = wide
modules-right = wide
[module/wide]
type = custom/text
format = "          "
[bar/w]
monitor = L
width = 400
height = 20
font-0 = monospace
modules-left = x
[module/x]
type = internal/xwindow
pin-output = true
pin-show-last = true
label = [%title%]
label-empty = [none]
INI
export DISPLAY=:71
Xvfb $DISPLAY -noreset -screen 0 1600x400x24 >/dev/null 2>&1 & xvfb=$!
pids=()
cleanup() { kill "${pids[@]}" "$xvfb" 2>/dev/null; rm -rf "$d"; }
trap cleanup EXIT
sleep 1
xp() { python3 "$here/xprops.py" "$@"; }
xrandr --setmonitor L 800/211x400/106+0+0 none >/dev/null 2>&1
xrandr --setmonitor R 800/211x400/106+800+0 none >/dev/null 2>&1
xp supported
xp viewports 0 0 800 0
xp desktop 0
python3 "$here/xprops.py" window LEFTWIN 100 100 >"$d/lw" & lpid=$!; pids+=($lpid)
python3 "$here/xprops.py" window RIGHTWIN 900 100 >"$d/rw" & pids+=($!)
sleep 1
lw=$(cat "$d/lw"); rw=$(cat "$d/rw")
xp active "$lw"
"$bin" -l warning -c "$d/c.ini" t >"$d/log" 2>&1 & pids+=($!)
"$bin" -l warning -c "$d/c.ini" g >>"$d/log" 2>&1 & pids+=($!)
NO_COLOR=1 "$bin" -s -l warning -c "$d/c.ini" w >"$d/w.out" 2>&1 & pids+=($!)
sleep 2
fail=0
bg() { xp pixel 200 10; }
win=$(xp bar t)
check() { [[ $2 == "$3" ]] || { echo "FAIL: $1: $2, expected $3"; fail=1; }; }
check "background, desktop 0 current" "$(bg)" ff0000
# unset: fully opaque (only an inactive bar sets it)
check "opacity, desktop 0 current" "$(xp opacity "$win")" unset
check "title, LEFTWIN active" "$(tail -1 "$d/w.out" | sed 's/%{[^}]*}//g')" "[LEFTWIN]"
# focus moves to R: desktop 1 current, RIGHTWIN active
xp desktop 1; xp active "$rw"; sleep 1
check "background, desktop 1 current" "$(bg)" 0000ff
# red channel of the gradient bar: about half at the edges, none in the middle
red() { printf '%d' "0x$(xp pixel "$1" 390 | cut -c1-2)"; }
near() { (($2 >= $3 - 6 && $2 <= $3 + 6)) || { echo "FAIL: $1: red $2, expected about $3"; fail=1; }; }
near "gradient, left edge" "$(red 1)" 127
near "gradient, middle" "$(red 200)" 0
near "gradient, right edge" "$(red 398)" 127
near "gradient, a quarter in" "$(red 100)" 64
# inside the center and right blocks (about 60 px each)
near "gradient, center block" "$(red 180)" 13
near "gradient, right block" "$(red 350)" 95
check "opacity, desktop 1 current" "$(xp opacity "$win")" 0.50
check "title, RIGHTWIN active (pin-show-last)" "$(tail -1 "$d/w.out" | sed 's/%{[^}]*}//g')" "[LEFTWIN]"
# LEFTWIN closes while R is active
kill "$lpid"; sleep 0.3
xp active "$rw"; sleep 1
check "title, LEFTWIN gone" "$(tail -1 "$d/w.out" | sed 's/%{[^}]*}//g')" "[none]"
# back to L
xp desktop 0; sleep 1
check "background, desktop 0 again" "$(bg)" ff0000
check "gradient bar, desktop 0 again" "$(xp pixel 200 390)" ff0000
check "opacity, desktop 0 again" "$(xp opacity "$win")" 1.00
grep -iE 'error' "$d/log" "$d/w.out" | head -3
echo "binary: $("$bin" --version | head -1)"
((fail == 0)) && echo "ok"
exit $fail
