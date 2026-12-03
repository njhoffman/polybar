#!/usr/bin/env bash
# tests/x11/network_missing_iface.sh POLYBAR: does an internal/network module
# whose interface does not exist (yet) stay, showing format-disconnected?
#
# Before 3.7.2-nh.37 the module was disabled for the whole run ("Invalid network
# interface"), so a VPN tunnel or USB adapter that appeared later never showed.
# The interface coming and going needs root; this checks the part that does
# not: the bar prints (-s) the disconnected label with its tokens replaced.
# Needs Xvfb.
set -u
bin=$1
d=$(mktemp -d)
cat >"$d/c.ini" <<INI
[bar/t]
width = 400
height = 20
font-0 = monospace
modules-left = n
[module/n]
type = internal/network
interface = pbnone0
interval = 1
label-connected = [%ifname% up]
label-disconnected = [%ifname% gone %local_ip% %essid%]
INI
export DISPLAY=:72
Xvfb $DISPLAY -noreset -screen 0 800x100x24 >/dev/null 2>&1 & xvfb=$!
cleanup() { kill "${pb-}" "$xvfb" 2>/dev/null; rm -rf "$d"; }
trap cleanup EXIT
sleep 1
NO_COLOR=1 "$bin" -s -l notice -c "$d/c.ini" t >"$d/out" 2>&1 & pb=$!
sleep 3
fail=0
if grep -q 'Disabling module' "$d/out"; then echo "FAIL: the module was disabled"; fail=1; fi
grep -q '\[pbnone0 gone N/A \]' "$d/out" || { echo "FAIL: no disconnected label; the bar printed:"; sed 's/^/  /' "$d/out" | tail -5; fail=1; }
kill -0 "$pb" 2>/dev/null || { echo "FAIL: the bar is gone"; fail=1; }
echo "binary: $("$bin" --version | head -1)"
((fail == 0)) && echo "ok"
exit $fail
