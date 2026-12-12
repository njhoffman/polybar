#!/usr/bin/env bash
# tests/x11/background_gradient.sh POLYBAR: background-N gradients.
#
# Since 3.7.2-nh.57. Bar o has a single stop, background-0 = #00ff00: a solid
# green bar (a gradient needs two stops; one painted nothing). Bar v, at the
# bottom, has a 10 px top border (added to its height of 30: rows 160-199)
# and a vertical gradient from red to blue over its 30 px inner area (rows
# 170-199): it must run over all of it, so a quarter of the way down is mostly
# red and the middle half red, half blue. It used to end at row 30 of the
# screen's bar coordinates, the height alone, so it finished a border early. Needs Xvfb and python3-xlib.
set -u
bin=$1
here=$(cd "$(dirname "$0")" && pwd)
d=$(mktemp -d)
cat >"$d/c.ini" <<INI
[bar/o]
width = 400
height = 20
background-0 = #00ff00
font-0 = monospace
modules-left = k
[bar/v]
bottom = true
width = 400
height = 30
border-top-size = 10
border-top-color = #ffffff
background-0 = #ff0000
background-1 = #0000ff
font-0 = monospace
modules-left = k
[module/k]
type = custom/text
format = " "
INI
export DISPLAY=:74
Xvfb $DISPLAY -noreset -screen 0 800x200x24 >/dev/null 2>&1 & xvfb=$!
pids=()
cleanup() { kill "${pids[@]}" "$xvfb" 2>/dev/null; rm -rf "$d"; }
trap cleanup EXIT
sleep 1
"$bin" -l warning -c "$d/c.ini" o >"$d/log" 2>&1 & pids+=($!)
"$bin" -l warning -c "$d/c.ini" v >>"$d/log" 2>&1 & pids+=($!)
sleep 2
fail=0
px() { python3 "$here/xprops.py" pixel "$1" "$2"; }
check() { [[ $2 == "$3" ]] || { echo "FAIL: $1: $2, expected $3"; fail=1; }; }
# CHANNEL X Y: the red (1) or blue (5) channel of a pixel, in decimal
channel() { printf '%d' "0x$(px "$2" "$3" | cut -c"$1"-$(($1 + 1)))"; }
near() { (($2 >= $3 - 8 && $2 <= $3 + 8)) || { echo "FAIL: $1: $2, expected about $3"; fail=1; }; }
check "one stop: solid" "$(px 200 10)" 00ff00
check "border" "$(px 200 165)" ffffff
# inner area: rows 170-199
near "a quarter down, red" "$(channel 1 200 177)" 191
near "a quarter down, blue" "$(channel 5 200 177)" 64
near "half way, red" "$(channel 1 200 185)" 127
near "half way, blue" "$(channel 5 200 185)" 127
grep -iE 'error' "$d/log" | head -3
echo "binary: $("$bin" --version | head -1)"
((fail == 0)) && echo "ok"
exit $fail
