#!/usr/bin/env bash
# tests/x11/tray_clients.sh POLYBAR: tray clients that misbehave (#3253, #3255).
#
# Runs a bar with internal/tray on Xvfb (transparent, so icons use background
# slices), docks two Gtk.StatusIcons and a bare
# XEmbed client that unmaps itself (it must be mapped again: #3253), removes all
# icons and then changes the wallpaper (the bar must survive: #3255). Needs Xvfb,
# python3-gi (Gtk 3) and python3-xlib. Not part of ctest.
set -u
bin=$1
here=$(cd "$(dirname "$0")" && pwd)
x() { timeout 5 python3 "$here/xprops.py" "$@"; }
d=$(mktemp -d)
printf '[bar/t]\nbackground = #00000000\nmodules-right = tray\nfont-0 = monospace\nwidth = 400\nheight = 24\n[module/tray]\ntype = internal/tray\n' >"$d/c.ini"
export DISPLAY=:81
Xvfb $DISPLAY -noreset -screen 0 800x600x24 >/dev/null 2>&1 & xvfb=$!
pids=()
cleanup() { kill "${pb-}" "${pids[@]}" "$xvfb" 2>/dev/null; rm -rf "$d"; }
trap cleanup EXIT
sleep 1
x wallpaper
"$bin" -l "${LOGLEVEL:-info}" -c "$d/c.ini" t >"$d/log" 2>&1 & pb=$!
sleep 2
for n in one two; do python3 "$here/trayclient.py" gtk "$n" >/dev/null 2>&1 & pids+=($!); done
python3 "$here/trayclient.py" raw 2 >"$d/raw" 2>&1 & raw=$!; pids+=($raw)
sleep 6
fail=0
docked=$(grep -c 'Processing docking request' "$d/log")
echo "binary: $("$bin" --version | head -1); docked: $docked of 3"
((docked == 3)) || { echo "FAIL: not every client docked"; fail=1; }
raw_state=$(head -1 "$d/raw")
echo "client that unmapped itself: ${raw_state:-no answer}"
[[ $raw_state == remapped ]] || { echo "FAIL: the tray left it unmapped (#3253)"; fail=1; }
kill "${pids[@]}" 2>/dev/null; pids=(); sleep 2
x wallpaper; sleep 2
if kill -0 "$pb" 2>/dev/null; then echo "wallpaper change with no icons: bar alive"; else
  echo "FAIL: the bar died on a wallpaper change after the last icon left (#3255)"; fail=1; fi
grep -E 'error' "$d/log" | sort -u | head -5 | sed 's/^/  log: /'
[[ -n ${KEEPLOG-} ]] && cp "$d/log" "$KEEPLOG"
((fail == 0)) && echo "ok"
exit $fail
