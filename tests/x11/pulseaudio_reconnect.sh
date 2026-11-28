#!/usr/bin/env bash
# tests/x11/pulseaudio_reconnect.sh POLYBAR [SERVICE]: does internal/pulseaudio
# survive its sound server restarting? (#3240, #1580)
#
# CAUTION: restarts the user's SERVICE (default pipewire-pulse), then stops it
# and its socket for about 8 s, so audio drops briefly; the default sink's volume is put back
# afterwards. Runs a bar with only internal/pulseaudio on Xvfb (under gdb, for a
# backtrace if it dies), restarts the service, scrolls on the module while the
# server is away and after it is back, and expects the bar alive, a reconnect,
# and a scroll that changes the volume. Needs Xvfb, xdotool, gdb, pactl and
# systemctl --user. Not part of ctest.
set -u
bin=$1
svc=${2:-pipewire-pulse}
d=$(mktemp -d)
vol() { pactl get-sink-volume @DEFAULT_SINK@ | awk 'NR==1 {print $5}'; }
printf '[bar/t]\nmodules-left = vol\nfont-0 = monospace\nwidth = 400\nheight = 20\n[module/vol]\ntype = internal/pulseaudio\nformat-muted = <label-muted>\nlabel-muted = MUTED %%percentage%%%%\n' >"$d/c.ini"
export DISPLAY=:85
Xvfb $DISPLAY -noreset -screen 0 800x600x24 >/dev/null 2>&1 & xvfb=$!
before=$(vol)
cleanup() {
  systemctl --user start "$svc.socket" "$svc"
  sleep 1
  pactl set-sink-volume @DEFAULT_SINK@ "$before"
  kill "${pb-}" "$xvfb" 2>/dev/null
  rm -rf "$d"
}
trap cleanup EXIT
sleep 1
gdb -q -batch -ex run -ex 'thread apply all bt 12' --args "$bin" -c "$d/c.ini" -l info t >"$d/log" 2>&1 & pb=$!
sleep 3
alive() { kill -0 "$pb" 2>/dev/null && ! grep -q 'received signal' "$d/log"; }
scroll_up() { xdotool mousemove 20 10 click 4; sleep 1; }

echo "binary: $("$bin" --version | head -1); volume before: $before"
systemctl --user restart "$svc"
scroll_up                      # likely while the server is still away
sleep 3
scroll_up                      # after the reconnect
after=$(vol)
# with the socket stopped too, nothing restarts the server: retries back off
systemctl --user stop "$svc.socket" "$svc"; sleep 1
scroll_up; sleep 6
[[ -n ${SHOT-} ]] && import -window root -crop 400x20+0+0 "$SHOT"
systemctl --user start "$svc.socket" "$svc"; sleep 12
scroll_up
grep -E 'pulseaudio|received signal|Assertion' "$d/log" | sed 's/^/  log: /'
alive || { echo "FAIL: the bar died"; grep -E '^#[0-9]' "$d/log" | head -15; exit 1; }
[[ $(grep -c 'reconnected to the sound server' "$d/log") -ge 2 ]] || { echo "FAIL: no reconnect after each outage"; exit 1; }
grep -q 'cannot reconnect yet' "$d/log" || { echo "FAIL: the second outage never hit the retry path"; exit 1; }
[[ $after != "$before" ]] || { echo "FAIL: scrolling after the restart did not change the volume ($before)"; exit 1; }
echo "ok (volume $before -> $after after the restart; restored)"
