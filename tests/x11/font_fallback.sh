#!/usr/bin/env bash
# tests/x11/font_fallback.sh POLYBAR: are font warnings given once, and does a
# %{Tn} fall back to the other fonts in config order?
#
# Before 3.7.2-nh.46 "Dropping unmatched character" was logged on every render
# (with the whole text; a window title filled a 43 MB log), a glyph drawn by a
# font other than the one %{Tn} asked for went unmentioned, %{Tn} beyond the
# bar's fonts was silent, and the asked-for font was swapped with font-0, so
# %{T3} tried font-2, font-1, font-0. A script module prints changing text
# every half second; the log must hold each warning once, and the fallback
# glyph must come from font-0. Since 3.7.2-nh.48 an invalid UTF-8 byte (0xff
# in the text) is reported once per set of bad bytes too. Needs Xvfb, fontconfig, DejaVu Sans and Sans
# Mono, and one installed family lacking U+2581.
set -u
bin=$1
has() { fc-list ":family=$1:charset=$2" family | grep -q .; }
installed() { fc-list ":family=$1" family | grep -q .; }
for f in "DejaVu Sans" "DejaVu Sans Mono"; do
  has "$f" 2581 || { echo "FAIL: needs $f with U+2581"; exit 1; }
done
lacking=
for f in "Cantarell" "Andale Mono" "Arial" "Bitstream Charter" "Liberation Sans" "Noto Sans" "Ubuntu"; do
  if installed "$f" && ! has "$f" 2581 && ! has "$f" 10fffd; then lacking=$f; break; fi
done
[[ -n $lacking ]] || { echo "FAIL: no installed font lacking U+2581 among the candidates"; exit 1; }
d=$(mktemp -d)
cat >"$d/text.sh" <<'SH'
#!/bin/sh
printf '%%{T3}\342\226\201%%{T-} %%{T5}x%%{T-} \364\217\277\275 bad\377 %s\n' "$(date +%s%N)"
SH
chmod +x "$d/text.sh"
cat >"$d/c.ini" <<INI
[bar/t]
width = 600
height = 20
font-0 = DejaVu Sans:pixelsize=10
font-1 = DejaVu Sans Mono:pixelsize=10
font-2 = $lacking:pixelsize=10
modules-left = s
[module/s]
type = custom/script
exec = $d/text.sh
interval = 0.5
INI
export DISPLAY=:91
Xvfb $DISPLAY -noreset -screen 0 800x100x24 >/dev/null 2>&1 & xvfb=$!
cleanup() { kill "${pb-}" "$xvfb" 2>/dev/null; rm -rf "$d"; }
trap cleanup EXIT
sleep 1
NO_COLOR=1 "$bin" -l notice -c "$d/c.ini" t >"$d/out" 2>&1 & pb=$!
sleep 4
fail=0
count() { grep -cF -- "$1" "$d/out"; }
n=$(count 'Dropping unmatched character')
((n == 1)) || { echo "FAIL: 'Dropping unmatched character' logged $n times, want 1"; fail=1; }
n=$(count 'has no glyph for')
((n == 1)) || { echo "FAIL: the fallback notice was logged $n times, want 1"; fail=1; }
grep -qF "font-2 (%{T3}) has no glyph for '"$'\342\226\201'"' (U+2581); drawing it with font-0" "$d/out" ||
  { echo "FAIL: U+2581 was not drawn with font-0 (config order after the asked-for font)"; fail=1; }
n=$(count '%{T5} asks for font-4')
((n == 1)) || { echo "FAIL: the out-of-range %{T5} warning was logged $n times, want 1"; fail=1; }
n=$(count 'Dropping invalid UTF-8 bytes (ff)')
((n == 1)) || { echo "FAIL: the invalid byte 0xff was reported $n times, want 1"; fail=1; }
kill -0 "$pb" 2>/dev/null || { echo "FAIL: the bar is gone"; fail=1; }
((fail == 0)) || { echo "the bar logged:"; sed 's/^/  /' "$d/out" | tail -12; }
echo "binary: $("$bin" --version | head -1), font-2: $lacking"
((fail == 0)) && echo "ok"
exit $fail
