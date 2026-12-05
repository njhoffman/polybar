#!/usr/bin/env bash
# tests/x11/format_minwidth.sh POLYBAR: does format-minwidth pad a module to at
# least that many pixels, at the side format-minwidth-align names, and do its
# clickable areas move with its contents?
#
# Since 3.7.2-nh.53. Module a (red format background, a clickable blue block
# of two spaces) has format-minwidth = 100px, aligned right: x 0-99 is red
# padding, then blue up to x 100. Module b (a green block of five spaces) has
# 60px aligned left: green from x 100, then the bar's black up to x 160, where
# module z's yellow starts. A click on the red padding must run nothing, one on
# the blue block a's action. Needs Xvfb, xdotool and python3-xlib.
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
modules-left = a b z
[module/a]
type = custom/text
format = "%{A1:echo a >> $d/clicks:}%{B#0000ff}  %{B-}%{A}"
format-background = #ff0000
format-minwidth = 100px
format-minwidth-align = right
[module/b]
type = custom/text
format = "%{B#00ff00}     %{B-}"
format-minwidth = 60px
[module/z]
type = custom/text
format = "%{B#ffff00}  %{B-}"
INI
export DISPLAY=:94
Xvfb $DISPLAY -noreset -screen 0 800x100x24 >/dev/null 2>&1 & xvfb=$!
cleanup() { kill "${pb-}" "$xvfb" 2>/dev/null; rm -rf "$d"; }
trap cleanup EXIT
sleep 1
"$bin" -l warning -c "$d/c.ini" t >"$d/log" 2>&1 & pb=$!
sleep 2
px() { python3 "$here/xprops.py" pixel "$1" 10; }
fail=0
want() {
  local got
  got=$(px "$1")
  [[ $got == "$2" ]] || { echo "FAIL: x=$1 is #$got, want #$2 ($3)"; fail=1; }
}
want 3 ff0000 "a's padding before its contents"
want 80 ff0000 "a's padding before its contents"
want 97 0000ff "a's blue block, at the end of its 100 px"
want 103 00ff00 "b's green block, after a's 100 px"
want 155 000000 "b's padding after its contents"
want 163 ffff00 "z, after b's 60 px"
xdotool mousemove 3 10 click 1; sleep 0.5
xdotool mousemove 97 10 click 1; sleep 0.5
clicks=$(paste -sd' ' "$d/clicks" 2>/dev/null)
[[ $clicks == "a" ]] || { echo "FAIL: clicking the padding, then the blue block, ran '${clicks}', want 'a'"; fail=1; }
((fail == 0)) || sed 's/^/  /' "$d/log" | tail -5
echo "binary: $("$bin" --version | head -1); clicks: $clicks"
((fail == 0)) && echo "ok"
exit $fail
