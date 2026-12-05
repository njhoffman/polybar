#!/usr/bin/env bash
# tests/x11/graph_history.sh POLYBAR: do <graph-load> (cpu) and <graph-used>
# (memory) show the last N samples, oldest first, with empty slots until N
# samples are in?
#
# Since 3.7.2-nh.52. The bar runs with --stdout on Xvfb; cpu keeps 4 samples
# (levels a, b; empty slots "_"), memory 3 (levels x, y; no empty label,
# spacing 1). The first output must be empty slots, then samples, the graph
# must fill to four samples and stay there, and memory's graph must not
# start with a space (slots without a label take none). Needs Xvfb.
set -u
bin=$1
d=$(mktemp -d)
cat >"$d/c.ini" <<'INI'
[bar/t]
width = 400
height = 20
modules-left = cpu mem
[module/cpu]
type = internal/cpu
interval = 0.3
format = <graph-load>
graph-load-history = 4
graph-load-empty = _
graph-load-0 = a
graph-load-1 = b
graph-load-1-foreground = #f00
[module/mem]
type = internal/memory
interval = 0.3
format = M<graph-used>
graph-used-history = 3
graph-used-0 = x
graph-used-1 = y
graph-used-spacing = 1
INI
export DISPLAY=:93
Xvfb $DISPLAY -noreset -screen 0 800x100x24 >/dev/null 2>&1 & xvfb=$!
cleanup() { kill "$xvfb" 2>/dev/null; rm -rf "$d"; }
trap cleanup EXIT
sleep 1
timeout 4 "$bin" -s -c "$d/c.ini" t >"$d/out" 2>"$d/err"
fail=0
# cpu's slots: strip color tags, take the left block up to the module separator
# frames with both modules (under load the first may come before cpu's first sample)
grep -v '^$' "$d/out" | sed 's/%{F[^}]*}//g; s/^%{l}//' | grep -E '^[^%]+%\{PR\}M' >"$d/plain"
cpu() { sed -n "${1}p" "$d/plain" | sed 's/%{PR}.*//'; }
mem() { sed -n "${1}p" "$d/plain" | sed 's/^[^%]*%{PR}//; s/%{PR}$//'; }
lines=$(wc -l <"$d/plain")
if ((lines < 4)); then
  echo "FAIL: only $lines outputs with both modules in 4 s"
  tail -5 "$d/err" | sed 's/^/  /'
  exit 1
fi
[[ $(cpu 1) =~ ^_+[ab]+$ ]] || { echo "FAIL: first cpu graph '$(cpu 1)', want empty slots, then samples"; fail=1; }
[[ $(cpu "$lines") =~ ^[ab]{4}$ ]] || { echo "FAIL: last cpu graph '$(cpu "$lines")', want four samples"; fail=1; }
if sed 's/%{PR}.*//' "$d/plain" | grep -qvE '^[_ab]{4}$'; then
  echo "FAIL: a cpu graph without exactly four slots"; fail=1
fi
[[ $(mem 1) =~ ^M[xy]( [xy])*$ ]] || { echo "FAIL: memory graph '$(mem 1)' (no leading space, samples spaced)"; fail=1; }
[[ $(mem "$lines") =~ ^M[xy]\ [xy]\ [xy]$ ]] || { echo "FAIL: last memory graph '$(mem "$lines")', want three samples"; fail=1; }
((fail == 0)) || { echo "the bar printed:"; head -8 "$d/out" | sed 's/^/  /'; tail -5 "$d/err" | sed 's/^/  /'; }
echo "binary: $("$bin" --version | head -1)"
((fail == 0)) && echo "ok"
exit $fail
