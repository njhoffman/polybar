#!/usr/bin/env bash
# tests/x11/text_shrink.sh POLYBAR: is the text in %{S}...%{S-} cut so that the left
# modules do not push the center, do the modules after it move with their
# clickable areas, and does a %{S+} point stay in view?
#
# Since 3.7.2-nh.54. The center is a yellow block of 100 px in a bar of 400: x
# 150-249, so the left block has room up to 130 (the 20 px gap). On the left,
# module a holds 40 blue characters (some 300 px) and one red one at the
# 35th that %{S+} keeps in view; then module b, a clickable green block of
# 20 px, ends within a character of x 130. Needs Xvfb, xdotool and python3-xlib.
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
modules-left = a b
modules-center = m
[module/a]
type = custom/text
format = "%{S}%{B#0000ff}                                  %{B#ff0000} %{S+}%{B#0000ff}     %{B-}%{S-}"
[module/b]
type = custom/text
format = "%{A1:echo b >> $d/clicks:}%{B#00ff00}%{O20}%{B-}%{A}"
[module/m]
type = custom/text
format = "%{B#ffff00}%{O100}%{B-}"
INI
export DISPLAY=:93
Xvfb $DISPLAY -noreset -screen 0 800x100x24 >/dev/null 2>&1 & xvfb=$!
cleanup() { kill "${pb-}" "$xvfb" 2>/dev/null; rm -rf "$d"; }
trap cleanup EXIT
sleep 1
"$bin" -l warning -c "$d/c.ini" t >"$d/log" 2>&1 & pb=$!
sleep 2
px() { python3 "$here/xprops.py" pixel "$1" "${2:-10}"; }
fail=0
# want X COLOR WHY [Y]: the pixel at X (row Y, default 10) is COLOR
want() {
  local got
  got=$(px "$1" "${4:-10}")
  [[ $got == "$2" ]] || { echo "FAIL: x=$1 y=${4:-10} is #$got, want #$2 ($3)"; fail=1; }
}
want 153 ffff00 "the center block, at its place"
want 247 ffff00 "the center block, at its place"
want 135 000000 "the gap before the center block"
want 115 00ff00 "b, right after what a shows"
# above the ellipsis's dots: DejaVu Sans Mono draws them on row 10 itself
# (2026-12-12), in subpixel colors
want 3 000000 "a's leading ellipsis, in the bar's color" 4
want 3 000000 "a's leading ellipsis, in the bar's color" 16
red=
for x in $(seq 8 4 104); do [[ $(px "$x") == ff0000 ]] && red=$x; done
[[ -n $red ]] || { echo "FAIL: the character to keep in view is hidden"; fail=1; }
xdotool mousemove 60 10 click 1; sleep 0.5
xdotool mousemove 115 10 click 1; sleep 0.5
clicks=$(paste -sd' ' "$d/clicks" 2>/dev/null)
[[ $clicks == "b" ]] || { echo "FAIL: clicking a, then b, ran '${clicks}', want 'b'"; fail=1; }
((fail == 0)) || sed 's/^/  /' "$d/log" | tail -5
echo "binary: $("$bin" --version | head -1); kept character at x=${red:-none}; clicks: $clicks"
((fail == 0)) && echo "ok"
exit $fail
