#!/usr/bin/env bash
# tests/x11/alignment_reentry.sh POLYBAR: does a module that prints %{l} add to
# the left block instead of drawing over it?
#
# modules-left holds a red, clickable block; a center module prints
# %{l}<green block>. The red block must stay at the left edge with the green one
# after it, and a click on the red block must run the red block's action. Before
# 3.7.2-nh.36 re-entering an alignment reset it: green was drawn at x = 0 and the
# red block's click area stayed under it. Needs Xvfb, xdotool and python3-xlib.
set -u
bin=$1
here=$(cd "$(dirname "$0")" && pwd)
d=$(mktemp -d)
cat >"$d/c.ini" <<INI
[bar/t]
width = 400
height = 20
background = #000000
font-0 = monospace:size=10
modules-left = red
modules-center = green
[module/red]
type = custom/text
format = "%{A1:echo red >> $d/clicks:}%{B#ff0000}          %{B-}%{A}"
[module/green]
type = custom/text
format = "%{l}%{A1:echo green >> $d/clicks:}%{B#00ff00}          %{B-}%{A}"
INI
export DISPLAY=:74
Xvfb $DISPLAY -noreset -screen 0 800x100x24 >/dev/null 2>&1 & xvfb=$!
cleanup() { kill "${pb-}" "$xvfb" 2>/dev/null; rm -rf "$d"; }
trap cleanup EXIT
sleep 1
"$bin" -l warning -c "$d/c.ini" t >"$d/log" 2>&1 & pb=$!
sleep 2
px() { python3 "$here/xprops.py" pixel "$1" 10; }
fail=0
first=$(px 3)
# the green block starts after the red one: find the first non-red column
edge=
for x in $(seq 3 2 200); do
  [[ $(px "$x") == ff0000 ]] || { edge=$x; break; }
done
edge=${edge:-200}
after=$(px $((edge + 3)))
[[ $first == ff0000 ]] || { echo "FAIL: the left edge is #$first, not the red block"; fail=1; }
[[ $after == 00ff00 ]] || { echo "FAIL: after the red block (x=$edge) comes #$after, not the green block"; fail=1; }
xdotool mousemove 3 10 click 1; sleep 0.5
xdotool mousemove $((edge + 3)) 10 click 1; sleep 0.5
clicks=$(paste -sd' ' "$d/clicks" 2>/dev/null)
[[ $clicks == "red green" ]] || { echo "FAIL: clicking red then green ran: '${clicks}'"; fail=1; }
echo "binary: $("$bin" --version | head -1); x=3 #$first, red ends at x~$edge, then #$after; clicks: $clicks"
((fail == 0)) && echo "ok"
exit $fail
