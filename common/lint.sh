#!/usr/bin/env bash
# common/lint.sh [fix] [all | FILE...]: clang-format and clang-tidy over what the
# fork changes, as file:line findings (just lint; test-progress lint reads them).
#
# clang-format checks only the lines changed since BASE (default origin/master;
# LINT_BASE overrides), committed or not, and the whole of new files, in the
# style of common/clang-format-lint.yaml: the clang-format installed here (23)
# reads .clang-format differently from the version upstream formats with, and
# even with that file 156 of 287 upstream files differ somewhere (2026-12-12),
# so untouched lines are left alone. clang-tidy checks the .cpp files changed
# since BASE; `all` checks every .cpp in src/, FILE... those given. Needs
# build/tests (just build) for compile_commands.json and generated headers.
# Exits 1 on a format finding or a clang-tidy error; clang-tidy warnings are
# printed (test-progress lint counts them) without failing. With fix first,
# clang-format rewrites those lines in place instead (clang-tidy is skipped).
set -uo pipefail
cd "$(dirname "$0")/.." || exit 2
base=${LINT_BASE:-origin/master}
jobs=$(nproc)
format_mode=(--dry-run --Werror)
fix=false
if [[ ${1-} == fix ]]; then
  fix=true
  format_mode=(-i)
  shift
fi
cxx='\.(cpp|hpp)$'
dirs='^(src|include|tests|benchmarks)/'

changed_files() {
  {
    git diff --name-only "$base" --
    git ls-files -o --exclude-standard
  } | grep -E "$dirs" | grep -E "$cxx" | sort -u | while read -r f; do [[ -f $f ]] && echo "$f"; done
}

# --lines=A:B for each hunk of FILE changed since base (every line if new)
line_args() {
  local file=$1
  if ! git cat-file -e "$base:$file" 2>/dev/null; then
    return
  fi
  git diff -U0 "$base" -- "$file" | awk '
    /^@@/ {
      split($3, a, ",")
      start = substr(a[1], 2) + 0
      count = (a[2] == "") ? 1 : a[2] + 0
      if (count > 0) printf "--lines=%d:%d\n", start, start + count - 1
    }'
}

status=0
mapfile -t files < <(changed_files)
for f in "${files[@]}"; do
  mapfile -t lines < <(line_args "$f")
  if git cat-file -e "$base:$f" 2>/dev/null && ((${#lines[@]} == 0)); then
    continue
  fi
  clang-format --style=file:common/clang-format-lint.yaml "${format_mode[@]}" "${lines[@]}" "$f" || status=1
done
if $fix; then
  exit "$status"
fi

if [[ ${1-} == all ]]; then
  mapfile -t tidy < <(git ls-files 'src/*.cpp')
elif (($#)); then
  tidy=("$@")
else
  mapfile -t tidy < <(printf '%s\n' "${files[@]}" | grep -E '\.cpp$')
fi
if ((${#tidy[@]})); then
  printf '%s\0' "${tidy[@]}" | xargs -0 -n1 -P"$jobs" clang-tidy -p build/tests --quiet 2>/dev/null || status=1
else
  echo "clang-tidy: no changed .cpp files (common/lint.sh all for every one)"
fi
exit $status
