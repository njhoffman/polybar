#!/usr/bin/env bash
# tests/x11/ipc_hook_hang.sh POLYBAR POLYBAR_MSG [SECONDS]: does an ipc hook read
# freeze the bar while script modules keep starting background jobs? (#3017)
#
# Script modules start a "sleep 30" every 20 ms (its own output redirected, but
# any pipe it inherits stays open); an ipc hook is triggered every 100 ms. If the
# hook's pipe leaks into a sleep, reading the hook output on the main thread
# never sees EOF: the main thread then sits in pipe_read (/proc/PID/wchan), and
# the bar is frozen. Needs Xvfb. Not part of ctest.
set -u
bin=$1; msg=$2; secs=${3:-20}
d=$(mktemp -d)
{
  printf '[bar/t]\nwidth = 600\nheight = 20\nfont-0 = monospace\nenable-ipc = true\nmodules-left = hook s1 s2 s3 s4\n'
  printf '[module/hook]\ntype = custom/ipc\nhook-0 = echo zero\nhook-1 = echo one\ninitial = 1\n'
  for i in 1 2 3 4; do
    printf '[module/s%d]\ntype = custom/script\ninterval = 0.02\nexec = sleep 30 </dev/null >/dev/null 2>&1 & echo %d\n' $i $i
  done
} >"$d/c.ini"
export DISPLAY=:78
Xvfb $DISPLAY -noreset -screen 0 800x100x24 >/dev/null 2>&1 & xvfb=$!
sleep 1
"$bin" -l warning -c "$d/c.ini" t >"$d/log" 2>&1 & pb=$!
cleanup() { kill "$pb" "$xvfb" 2>/dev/null; pkill -u "$UID" -f '^sleep 30$' 2>/dev/null; rm -rf "$d"; }
trap cleanup EXIT
sleep 2
end=$((SECONDS + secs)); n=0; stuck=0
while ((SECONDS < end)); do
  n=$((n + 1))
  timeout 1 "$msg" -p "$pb" action "#hook.hook.$((n % 2))" >/dev/null 2>&1
  w=$(cat /proc/$pb/wchan 2>/dev/null)
  if [[ $w == *pipe_read* ]]; then
    stuck=$((stuck + 1))
    if ((stuck >= 20)); then echo "HANG: main thread blocked in $w for 2 s after $n hooks"; exit 1; fi
  else stuck=0; fi
  sleep 0.1
done
echo "binary: $("$bin" --version | head -1); $n hooks, main thread never stuck"
echo "ok"
