#!/usr/bin/env bash
# tests/x11/module_races.sh POLYBAR POLYBAR_MSG [SECONDS]: data races between
# module threads and the render thread (#1732), under ThreadSanitizer.
#
# POLYBAR must be a -fsanitize=thread build:
#   cmake -S . -B build/tsan -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_DOC=OFF \
#     -DCMAKE_CXX_FLAGS="-fsanitize=thread -fno-omit-frame-pointer" -DCMAKE_EXE_LINKER_FLAGS=-fsanitize=thread
# Runs a bar with timer (cpu, memory, date), event (i3, under its own i3 on
# Xvfb) and script modules for SECONDS (default 30), with scrolls, IPC, i3
# workspace and mode changes and -r reloads, then counts reports that involve
# polybar's own code (races inside uninstrumented libraries are listed apart).
# Needs Xvfb, i3, i3-msg and xdotool. Not part of ctest.
set -u
bin=$1; msg=$2; secs=${3:-30}
d=$(mktemp -d)
sock=$XDG_RUNTIME_DIR/polybar-races-$$.sock   # sun_path is short; keep it out of long temp paths
unset I3SOCK
export DISPLAY=:82
Xvfb $DISPLAY -noreset -screen 0 1200x200x24 >/dev/null 2>&1 & xvfb=$!
sleep 1
printf 'font pango:monospace 8\nipc-socket %s\nmode "resize" {\n  bindsym Escape mode default\n}\n' "$sock" >"$d/i3.cfg"
i3 -c "$d/i3.cfg" >"$d/i3.log" 2>&1 & i3pid=$!
sleep 1
cat >"$d/c.ini" <<'INI'
[bar/t]
monitor = screen
width = 1200
height = 20
font-0 = monospace
enable-ipc = true
modules-left = i3 cpu memory date script
[module/i3]
type = internal/i3
[module/cpu]
type = internal/cpu
interval = 0.2
[module/memory]
type = internal/memory
interval = 0.2
[module/date]
type = internal/date
interval = 0.2
date = %H:%M:%S
date-alt = %Y-%m-%d
[module/script]
type = custom/script
exec = while :; do date +%N; sleep 0.1; done
tail = true
INI
export TSAN_OPTIONS="halt_on_error=0 history_size=4 log_path=$d/tsan"
"$bin" -l warning -r -c "$d/c.ini" t >"$d/log" 2>&1 & pb=$!
cleanup() { kill "$pb" 2>/dev/null; sleep 1; kill "$i3pid" "$xvfb" 2>/dev/null; rm -rf "$d" "$sock"; }
trap cleanup EXIT
sleep 5
end=$((SECONDS + secs)); n=0
while ((SECONDS < end)); do
  n=$((n + 1))
  for x in 20 300 600 900; do xdotool mousemove $x 10 click 4 click 5 2>/dev/null; done
  I3SOCK=$sock i3-msg -q "workspace $((n % 3 + 1))"
  I3SOCK=$sock i3-msg -q 'mode "resize"'
  I3SOCK=$sock i3-msg -q 'mode "default"'
  "$msg" -p "$pb" action "#date.toggle" >/dev/null 2>&1
  ((n % 4 == 0)) && touch "$d/c.ini"
  sleep 0.3
done
kill -0 "$pb" 2>/dev/null || { echo "FAIL: the bar died"; tail -5 "$d/log"; exit 1; }
own=0; other=0
for f in "$d"/tsan.*; do
  [[ -e $f ]] || continue
  # one report per block; ours if any frame is in polybar's sources
  while IFS= read -r -d $'\x1e' report; do
    [[ $report == *"WARNING: ThreadSanitizer"* ]] || continue
    if grep -qE '/(src|include)/[a-z_/]+\.(cpp|hpp|inl):' <<<"$report"; then
      own=$((own + 1)); grep -m1 -E 'SUMMARY' <<<"$report" | sed 's/^/  ours:  /'
    else
      other=$((other + 1)); grep -m1 -E 'SUMMARY' <<<"$report" | sed 's/^/  other: /'
    fi
  done < <(awk '/^==================$/{printf "\x1e"} {print}' "$f"; printf '\x1e')
done
echo "binary: $("$bin" --version | head -1); $n rounds, $own report(s) in polybar code, $other elsewhere"
((own == 0)) || { echo "FAIL"; exit 1; }
echo "ok"
