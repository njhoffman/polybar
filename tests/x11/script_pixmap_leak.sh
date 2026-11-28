#!/usr/bin/env bash
# tests/x11/script_pixmap_leak.sh POLYBAR [SECONDS]: does a tailed custom/script
# that prints alignment tags make polybar's X pixmaps grow? (#3242)
#
# The module sits in modules-center and prints "%{l}L%{c}N" 20 times a second,
# so every redraw re-enters the center block. Prints polybar's pixmap count
# after a warm-up and after SECONDS (default 10); fails if it grew by more than
# 2. Needs Xvfb, xdotool and python3-xlib. Not part of ctest.
set -u
bin=$1
secs=${2:-10}
here=$(cd "$(dirname "$0")" && pwd)
x() { timeout 5 python3 "$here/xprops.py" "$@"; }
d=$(mktemp -d)
cat >"$d/tail.sh" <<'SH'
#!/bin/sh
i=0
while :; do printf '%s\n' "%{l}L%{c}$i"; i=$((i + 1)); sleep 0.05; done
SH
chmod +x "$d/tail.sh"
printf '[bar/t]\nmodules-center = leaky\nfont-0 = monospace\n[module/leaky]\ntype = custom/script\nexec = %s\ntail = true\n' \
  "$d/tail.sh" >"$d/c.ini"
export DISPLAY=:90
Xvfb $DISPLAY -noreset -screen 0 800x600x24 >/dev/null 2>&1 & xvfb=$!
cleanup() { kill "${pb-}" "$xvfb" 2>/dev/null; rm -rf "$d"; }
trap cleanup EXIT
sleep 1
timeout $((secs + 20)) "$bin" -c "$d/c.ini" -q t >"$d/log" 2>&1 & pb=$!
sleep 3
bar=$(x bar)
echo "binary: $("$bin" --version | head -1)"
[[ -n $bar ]] || { echo "no bar window"; cat "$d/log"; exit 1; }
read -r start start_bytes < <(x pixmaps "$bar")
sleep "$secs"
read -r end end_bytes < <(x pixmaps "$bar")
echo "pixmaps: $start ($start_bytes bytes) -> $end ($end_bytes bytes) after ${secs}s"
if ((end - start > 2)); then echo "FAIL: pixmaps grew by $((end - start))"; exit 1; fi
echo "ok"
