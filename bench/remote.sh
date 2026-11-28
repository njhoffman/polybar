#!/usr/bin/env bash
# bench/remote.sh HOST [run.py options]: benchmark this checkout on HOST (a quiet
# desktop rather than the laptop you work on) and append the result to
# bench/results/HOST.jsonl here, ready to commit.
#
# The working tree's files (tracked ones with submodules, plus new untracked ones
# that are not ignored; uncommitted changes too: the rev then ends in -dev,
# unless they are only inside a submodule) are copied to
# HOST:~/.cache/polybar-bench/src, so nothing has to be pushed first. It is built there in ~/.cache/polybar-bench/build
# at nice 19 (Release, benchmarks on, docs off), then bench/run.py runs there and
# waits for HOST to be quiet before measuring. HOST needs polybar's build
# dependencies, python3 and Xvfb.
#
# Example: bench/remote.sh minerva --duration 20
# --build-only (first, after HOST) copies and builds without measuring.
#
# shellcheck disable=SC2029 # remote commands are built here on purpose: $remote_dir is a constant
set -euo pipefail

host=${1:?usage: bench/remote.sh HOST [--build-only] [run.py options]}
shift
build_only=
if [[ ${1-} == --build-only ]]; then build_only=1; shift; fi
root=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
cd "$root"

rev=$(git describe --tags)
# -dev marks uncommitted changes; edits inside a submodule's own tree (a local
# build tweak) do not count, a submodule moved to another commit does, and
# results waiting to be committed in bench/results/ are not code
git diff-index --quiet --ignore-submodules=dirty HEAD -- . ':(exclude)bench/results' || rev+=-dev
commit=$(git rev-parse HEAD)
remote_dir='.cache/polybar-bench'
list=$(mktemp)
trap 'rm -f "$list"' EXIT

echo "bench: copying $rev to $host"
git ls-files -z --recurse-submodules >"$list"
# --recurse-submodules cannot be combined with --others, so list new files apart
git ls-files -z --others --exclude-standard >>"$list"
ssh "$host" "mkdir -p ~/$remote_dir/src"
rsync -a --from0 --files-from="$list" ./ "$host:$remote_dir/src/"
# drop files the tree no longer has, so a removed source is not built
tr '\0' '\n' <"$list" | ssh "$host" "export LC_ALL=C && cd ~/$remote_dir/src && find . -type f -printf '%P\n' | sort >../have && sort >../want && comm -23 ../have ../want | tr '\n' '\0' | xargs -0 -r rm -f --"

echo "bench: building on $host"
ssh "$host" "cd ~/$remote_dir && nice -n 19 cmake -S src -B build -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_BENCHMARKS=ON -DBUILD_DOC=OFF -DBUILD_CONFIG=OFF -DBUILD_SHELL=OFF >build.log 2>&1 &&
  nice -n 19 cmake --build build -j \$(nproc) --target all_benchmarks polybar polybar-msg >>build.log 2>&1" ||
  { echo "bench: build failed on $host; see $host:~/$remote_dir/build.log" >&2; exit 1; }

if [[ -n $build_only ]]; then echo "bench: built $rev on $host"; exit 0; fi

echo "bench: running on $host"
ssh "$host" "rm -f ~/$remote_dir/last.jsonl"
# printf %q keeps the extra options intact through the remote shell
ssh "$host" "cd ~/$remote_dir && python3 src/bench/run.py --build build --rev $(printf %q "$rev") \
  --commit $commit --host $(printf %q "$host") --out last.jsonl $(printf '%q ' "$@")"

mkdir -p bench/results
ssh "$host" "cat ~/$remote_dir/last.jsonl" >>"bench/results/$host.jsonl"
echo "bench: appended $rev to bench/results/$host.jsonl"
