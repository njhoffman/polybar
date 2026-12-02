#!/usr/bin/env bash
# tests/x11/script_fd_leak.sh POLYBAR [IFACE]: does a script module inherit any of
# the bar's descriptors besides stdin, stdout and stderr?
#
# A custom/script module lists its own open descriptors while the bar runs with
# ipc on (the legacy fifo) and an internal/network module (its ioctl socket) on
# IFACE (default: the interface of the default route, else lo). Each inherited
# descriptor stays open in every script and background job the bar starts. Needs
# Xvfb and python3. Not part of ctest.
set -u
bin=$1
iface=${2:-$(ip -o route get 1.1.1.1 2>/dev/null | grep -o 'dev [^ ]*' | cut -d' ' -f2)}
iface=${iface:-lo}
d=$(mktemp -d)
cat >"$d/probe.py" <<'PY'
import os, sys
# listed before opening the output file, so only inherited descriptors show
fds = sorted(os.listdir('/proc/self/fd'), key=int)
lines = []
for f in fds:
    try:
        lines.append(f'{f} {os.readlink("/proc/self/fd/" + f)}\n')
    except OSError:  # the descriptor listdir itself used
        pass
with open(sys.argv[1], 'w') as out:
    out.write(''.join(lines))
print('x')
PY
cat >"$d/c.ini" <<INI
[bar/t]
width = 600
height = 20
font-0 = monospace
enable-ipc = true
modules-left = s n
[module/s]
type = custom/script
interval = 1
exec = python3 $d/probe.py $d/fds
[module/n]
type = internal/network
interface = $iface
interval = 0.5
INI
export DISPLAY=:79
Xvfb $DISPLAY -noreset -screen 0 800x100x24 >/dev/null 2>&1 & xvfb=$!
cleanup() { kill "${pb-}" "$xvfb" 2>/dev/null; rm -rf "$d"; }
trap cleanup EXIT
sleep 1
# start the bar with only stdin, stdout and stderr: what this script inherited
# (ctest passes its log as fd 3) would otherwise reach the probe through it
(
  for f in /proc/$BASHPID/fd/*; do
    f=${f##*/}
    ((f > 2)) && eval "exec $f>&-"
  done
  exec "$bin" -l warning -c "$d/c.ini" t >"$d/log" 2>&1
) & pb=$!
for _ in $(seq 30); do [[ -s $d/fds ]] && break; sleep 0.2; done
sleep 1.5  # a later run, once the network module has its socket
if [[ ! -s $d/fds ]]; then echo "FAIL: the script never ran"; cat "$d/log"; exit 1; fi
extra=$(awk '$1 > 2' "$d/fds")
echo "binary: $("$bin" --version | head -1); network on $iface"
if [[ -n $extra ]]; then
  echo "FAIL: the script inherited:"
  sed 's/^/  /' <<<"$extra"
  exit 1
fi
echo "ok"
