#!/usr/bin/env bash
# tests/x11/mpd_races.sh POLYBAR [SECONDS]: data races in internal/mpd between its
# thread and the render thread (#1732), under ThreadSanitizer.
#
# POLYBAR must be a -fsanitize=thread build (see module_races.sh). Starts a
# private mpd (its own port and state, null audio output, a few silent tracks
# made with ffmpeg), so a running mpd is not touched, and a bar whose mpd module
# shows the song, time and progress while mpc keeps changing the player state,
# options and queue for SECONDS (default 20). Fails on any ThreadSanitizer
# report in polybar's own code, or if the bar dies. Needs Xvfb, mpd, mpc and
# ffmpeg. Not part of ctest.
set -u
bin=$1; secs=${2:-20}
d=$(mktemp -d)
port=$((6700 + RANDOM % 200))
mkdir -p "$d/music" "$d/playlists"
for i in 1 2 3; do
  ffmpeg -loglevel error -f lavfi -i anullsrc=r=8000:cl=mono -t 30 \
    -metadata title="track $i" -metadata artist="artist $i" "$d/music/t$i.ogg"
done
cat >"$d/mpd.conf" <<CONF
music_directory "$d/music"
playlist_directory "$d/playlists"
db_file "$d/db"
state_file "$d/state"
pid_file "$d/pid"
log_file "$d/mpd.log"
bind_to_address "127.0.0.1"
port "$port"
audio_output {
  type "null"
  name "null"
}
CONF
mpd --no-daemon "$d/mpd.conf" >/dev/null 2>&1 & mpdpid=$!
m() { mpc -q -h 127.0.0.1 -p "$port" "$@" 2>/dev/null; }
for _ in $(seq 50); do m status && break; sleep 0.1; done
m update --wait; m add /; m play
export DISPLAY=:83
Xvfb $DISPLAY -noreset -screen 0 800x100x24 >/dev/null 2>&1 & xvfb=$!
sleep 1
cat >"$d/c.ini" <<INI
[bar/t]
width = 800
height = 20
font-0 = monospace
modules-left = mpd
[module/mpd]
type = internal/mpd
host = 127.0.0.1
port = $port
interval = 0.1
format-online = <label-song> <label-time> <bar-progress> <icon-random>
format-paused = <label-song> paused
format-stopped = stopped
icon-random = R
bar-progress-width = 10
bar-progress-indicator = |
bar-progress-fill = -
bar-progress-empty = .
INI
export TSAN_OPTIONS="halt_on_error=0 history_size=4 log_path=$d/tsan"
"$bin" -l warning -c "$d/c.ini" t >"$d/log" 2>&1 & pb=$!
cleanup() { kill "$pb" 2>/dev/null; sleep 1; kill "$mpdpid" "$xvfb" 2>/dev/null; wait 2>/dev/null; rm -rf "$d"; }
trap cleanup EXIT
sleep 3
end=$((SECONDS + secs)); n=0
while ((SECONDS < end)); do
  n=$((n + 1))
  case $((n % 6)) in
    0) m toggle ;;
    1) m next ;;
    2) m random ;;
    3) m seek +10% ;;
    4) m stop; m play ;;
    5) m clear; m add / ; m play ;;
  esac
  # a dropped connection: the module reconnects
  ((n % 25 == 0)) && kill -STOP "$mpdpid" && sleep 0.3 && kill -CONT "$mpdpid"
  sleep 0.05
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
echo "binary: $("$bin" --version | head -1); $n mpc rounds, $own report(s) in polybar code, $other elsewhere"
((own == 0)) || { echo "FAIL"; exit 1; }
echo "ok"
