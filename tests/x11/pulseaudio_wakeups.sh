#!/usr/bin/env bash
# tests/x11/pulseaudio_wakeups.sh POLYBAR: does internal/pulseaudio sleep until
# the sound server has news, rather than checking every 25 ms?
#
# Runs a bar with only internal/pulseaudio on Xvfb and counts the context
# switches of all its threads over 5 s (an idle bar has next to none; the 25 ms
# loop made 40 a second), then sets the default sink's volume with pactl and
# times how long the bar takes to redraw: an event must still show at once. The
# volume is put back afterwards. Needs Xvfb, xwd and pactl, and the user's sound
# server (pipewire-pulse or pulseaudio). Not part of ctest: it changes the real
# volume for a moment.
set -u
bin=$1
d=$(mktemp -d)
vol() { pactl get-sink-volume @DEFAULT_SINK@ | awk 'NR==1 {print $5}'; }
printf '[bar/t]\nmodules-left = vol\nfont-0 = monospace:size=14\nwidth = 400\nheight = 30\n[module/vol]\ntype = internal/pulseaudio\nlabel-volume = VOL %%percentage%%%%\n' >"$d/c.ini"
export DISPLAY=:86
Xvfb $DISPLAY -noreset -screen 0 800x100x24 >/dev/null 2>&1 & xvfb=$!
before=$(vol)
cleanup() {
  pactl set-sink-volume @DEFAULT_SINK@ "$before"
  kill "${pb-}" "$xvfb" 2>/dev/null
  rm -rf "$d"
}
trap cleanup EXIT
sleep 1
"$bin" -c "$d/c.ini" -l info t >"$d/log" 2>&1 & pb=$!
sleep 3
switches() {
  local f n=0 k v
  for f in /proc/"$pb"/task/*/status; do
    while read -r k v; do
      [[ $k == voluntary_ctxt_switches: || $k == nonvoluntary_ctxt_switches: ]] && n=$((n + v))
    done <"$f" 2>/dev/null
  done
  echo "$n"
}
shot() { xwd -root -silent | md5sum; }

a=$(switches); sleep 5; b=$(switches)
rate=$(((b - a) / 5))

target=37%
[[ $before == "$target" ]] && target=38%
s0=$(shot)
t0=${EPOCHREALTIME//[!0-9]/}
pactl set-sink-volume @DEFAULT_SINK@ "$target"
latency=
for _ in $(seq 200); do
  if [[ $(shot) != "$s0" ]]; then
    t1=${EPOCHREALTIME//[!0-9]/}
    latency=$(((t1 - t0) / 1000))
    break
  fi
  sleep 0.01
done

echo "binary: $("$bin" --version | head -1); $rate wakeups/s idle; redrawn ${latency:-never} ms after the volume change"
fail=0
kill -0 "$pb" 2>/dev/null || { echo "FAIL: the bar died"; fail=1; }
((rate <= 10)) || { echo "FAIL: $rate wakeups a second with nothing happening"; fail=1; }
[[ -n $latency ]] || { echo "FAIL: the volume change never showed"; fail=1; }
[[ -z $latency ]] || ((latency < 500)) || { echo "FAIL: the volume change took $latency ms to show"; fail=1; }
((fail == 0)) && echo "ok"
exit $fail
