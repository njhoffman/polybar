#!/usr/bin/env bash
# tests/x11/reload_clicks.sh POLYBAR [RELOADS]: do click actions still run after
# the bar reloads (-r and a config change)? (#3007)
#
# A custom/text module runs `echo click >> FILE` on a left click. The script
# clicks it, touches the config RELOADS times (default 3; polybar re-executes
# itself on each), and clicks again after each reload; every click must add a
# line. Then it shrinks the screen (xrandr --output ... --mode) under
# screenchange-reload, the reload a monitor change starts, and clicks once more.
# With WM=i3 an i3 runs on the Xvfb display and manages the bar (as a dock),
# which is the setup of the report. Needs Xvfb, xdotool and xrandr (and i3).
set -u
bin=$1; reloads=${2:-3}
d=$(mktemp -d)
cat >"$d/c.ini" <<INI
[settings]
screenchange-reload = true
[bar/t]
width = 400
height = 20
font-0 = monospace
modules-left = b
[module/b]
type = custom/text
format = "%{A1:echo click >> $d/clicks:}[ CLICK ME ]%{A}"
INI
export DISPLAY=:73
Xvfb $DISPLAY -noreset -screen 0 800x100x24 >/dev/null 2>&1 & xvfb=$!
wm=
if [[ ${WM-} == i3 ]]; then
  printf 'font pango:monospace 8\nipc-socket %s\n' "$d/i3.sock" >"$d/i3.cfg"
  i3 -c "$d/i3.cfg" >"$d/i3.log" 2>&1 & wm=$!
  sleep 1
fi
cleanup() { kill "${pb-}" $wm "$xvfb" 2>/dev/null; pkill -u "$UID" -f "^$bin -r -l info -c $d/c.ini" 2>/dev/null; rm -rf "$d"; }
trap cleanup EXIT
sleep 1
"$bin" -r -l info -c "$d/c.ini" t >"$d/log" 2>&1 & pb=$!
sleep 2
click() { xdotool mousemove 40 10 click 1; sleep 0.5; }
count() { [[ -f $d/clicks ]] && wc -l <"$d/clicks" || echo 0; }
click
fail=0
[[ $(count) == 1 ]] || { echo "FAIL: the first click, before any reload, did nothing"; fail=1; }
for i in $(seq "$reloads"); do
  before=$(count)
  touch "$d/c.ini"
  # the re-executed bar keeps the pid; wait for its window to be back
  for _ in $(seq 40); do
    sleep 0.25
    (($(grep -c 'Bar window' "$d/log") > i)) && break
  done
  sleep 1
  click
  after=$(count)
  if ((after == before)); then
    echo "FAIL: a click after reload $i did nothing"
    fail=1
  fi
done
# a screen change, as when a monitor is unplugged
before=$(count); windows=$(grep -c 'Bar window' "$d/log")
# a smaller mode for Xvfb's one output: the screen shrinks, as when a monitor goes
xrandr --newmode small 0 640 0 0 0 100 0 0 0 >/dev/null 2>&1
xrandr --addmode screen small >/dev/null 2>&1
xrandr --output screen --mode small >/dev/null 2>&1
for _ in $(seq 40); do
  sleep 0.25
  (($(grep -c 'Bar window' "$d/log") > windows)) && break
done
sleep 1
grep -q 'randr_screen_change_notify' "$d/log" || { echo "FAIL: the screen change did not reload the bar"; fail=1; }
click
(($(count) > before)) || { echo "FAIL: a click after the screen change reload did nothing"; fail=1; }
kill -0 "$pb" 2>/dev/null || { echo "FAIL: the bar is gone"; fail=1; }
echo "binary: $("$bin" --version | head -1)${wm:+, under i3}; $(grep -c 'Bar window' "$d/log") bar windows, $(count) clicks recorded"
((fail == 0)) && echo "ok"
exit $fail
