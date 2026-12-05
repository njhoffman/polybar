#!/usr/bin/env bash
# tests/x11/font_named.sh POLYBAR: do named fonts (font-NAME = PATTERN) load
# after the numbered ones and answer to %{T:NAME} and label-font = NAME?
#
# Since 3.7.2-nh.51. The bar has font-0 and two named fonts, sorted: font-lack
# (a family lacking U+2581/U+2582, so %{T2}) and font-mono (%{T3}). A script
# prints U+2581 in %{T:lack} and a text module shows U+2582 with label-font =
# lack: each must fall back from font-1 (%{T2}), which proves the name reached
# that font. %{T:nope} and label-font = nope must each warn once. Needs Xvfb,
# fontconfig, DejaVu Sans and Sans Mono, and one installed family lacking
# U+2581 and U+2582.
set -u
bin=$1
has() { fc-list ":family=$1:charset=$2" family | grep -q .; }
installed() { fc-list ":family=$1" family | grep -q .; }
for f in "DejaVu Sans" "DejaVu Sans Mono"; do
  has "$f" 2581 || { echo "FAIL: needs $f with U+2581"; exit 1; }
done
lacking=
for f in "Cantarell" "Andale Mono" "Arial" "Bitstream Charter" "Liberation Sans" "Noto Sans" "Ubuntu"; do
  if installed "$f" && ! has "$f" 2581 && ! has "$f" 2582; then lacking=$f; break; fi
done
[[ -n $lacking ]] || { echo "FAIL: no installed font lacking U+2581 among the candidates"; exit 1; }
d=$(mktemp -d)
cat >"$d/text.sh" <<'SH'
#!/bin/sh
printf '%%{T:lack}\342\226\201%%{T-} %%{T:nope}x%%{T-} %%{T:mono}m%%{T-} %s\n' "$(date +%s%N)"
SH
chmod +x "$d/text.sh"
cat >"$d/c.ini" <<INI
[bar/t]
width = 600
height = 20
font-0 = DejaVu Sans:pixelsize=10
font-mono = DejaVu Sans Mono:pixelsize=10
font-lack = $lacking:pixelsize=10;1
modules-left = s l n
[module/s]
type = custom/script
exec = $d/text.sh
interval = 0.5
[module/l]
type = custom/text
format = <label>
label = $(printf '\342\226\202')
label-font = lack
[module/n]
type = custom/text
format = <label>
label = n
label-font = nope
INI
export DISPLAY=:92
Xvfb $DISPLAY -noreset -screen 0 800x100x24 >/dev/null 2>&1 & xvfb=$!
cleanup() { kill "${pb-}" "$xvfb" 2>/dev/null; rm -rf "$d"; }
trap cleanup EXIT
sleep 1
NO_COLOR=1 "$bin" -l notice -c "$d/c.ini" t >"$d/out" 2>&1 & pb=$!
sleep 3
fail=0
count() { grep -cF -- "$1" "$d/out"; }
# loaded in index order: font-0, then the names sorted
order=$(grep -o 'Loaded font "[^"]*"' "$d/out" | cut -d'"' -f2 | tr '\n' '|')
[[ $order == "DejaVu Sans:pixelsize=10|$lacking:pixelsize=10|DejaVu Sans Mono:pixelsize=10|" ]] ||
  { echo "FAIL: fonts loaded as '$order', want font-0, font-lack, font-mono"; fail=1; }
grep -qF "Loaded font \"$lacking:pixelsize=10\" (name=$lacking, offset=1" "$d/out" ||
  { echo "FAIL: font-lack's offset was not read"; fail=1; }
for cp in 2581 2582; do
  grep -qF "font-1 (%{T2}) has no glyph for" "$d/out" && grep -qF "(U+$cp); drawing it with font-0" "$d/out" ||
    { echo "FAIL: U+$cp did not come through font-lack (%{T2})"; fail=1; }
done
n=$(count '%{T:nope}: the bar has no font-nope')
((n == 1)) || { echo "FAIL: the unknown %{T:nope} warning was logged $n times, want 1"; fail=1; }
n=$(count 'bar/t has no font-nope')
((n == 1)) || { echo "FAIL: label-font = nope warned $n times, want 1"; fail=1; }
n=$(count 'Parser error')
((n == 0)) || { echo "FAIL: $n parser errors"; fail=1; }
kill -0 "$pb" 2>/dev/null || { echo "FAIL: the bar is gone"; fail=1; }
((fail == 0)) || { echo "the bar logged:"; sed 's/^/  /' "$d/out" | tail -14; }
echo "binary: $("$bin" --version | head -1), font-lack: $lacking"
((fail == 0)) && echo "ok"
exit $fail
