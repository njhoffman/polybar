#!/usr/bin/env bash
# help.sh POLYBAR POLYBAR_MSG: every --help, SUB --help and help TOPIC of both
# programs (help-format v1): exit 0 with the page on stdout and nothing on
# stderr, help SUB the same text as SUB --help and SUB -h, an unknown topic an
# error; each run under 2 s (a warning above 300 ms, as fzf-tab previews run
# them on every cursor move). Prints ok or FAIL lines.
set -u
polybar=$1
msg=$2
fail=0
export NO_COLOR=1 COLUMNS=80
unset FZF_PREVIEW_COLUMNS CLICOLOR_FORCE FORCE_COLOR

# run NAME CMD...: sets out, err, code; times the run
run() {
  local name=$1 start end ms errf
  shift
  errf=$(mktemp)
  start=$(date +%s%N)
  out=$("$@" 2>"$errf")
  code=$?
  end=$(date +%s%N)
  err=$(<"$errf")
  rm -f "$errf"
  ms=$(((end - start) / 1000000))
  if ((ms > 2000)); then
    echo "FAIL: $name took ${ms} ms (at most 2000)"
    fail=1
  elif ((ms > 300)); then
    echo "warning: $name took ${ms} ms (above 300)"
  fi
}

# page NAME CMD...: a help page: exit 0, no stderr, line 1 starts with the program
page() {
  local name=$1
  run "$@"
  if ((code != 0)) || [[ -n $err ]]; then
    echo "FAIL: $name exited $code: $err"
    fail=1
  elif [[ $out != polybar* || $out != *$'\n\nUsage:\n'* ]]; then
    echo "FAIL: $name printed no help page: ${out:0:80}"
    fail=1
  fi
}

# same NAME A B: the pages two runs print are the same text
same() {
  if [[ $2 != "$3" ]]; then
    echo "FAIL: $1 differ"
    fail=1
  fi
}

page "polybar --help" "$polybar" --help
main=$out
page "polybar -h" "$polybar" -h
same "polybar -h and --help" "$main" "$out"
page "polybar help" "$polybar" help
same "polybar help and --help" "$main" "$out"
page "polybar help --help" "$polybar" help --help
help_page=$out
page "polybar help help" "$polybar" help help
same "polybar help help and help --help" "$help_page" "$out"
for t in error warning notice info trace zsh bash fish; do
  page "polybar help $t" "$polybar" help "$t"
done
run "polybar help nope" "$polybar" help nope
if ((code == 0)) || [[ -z $err || -n $out ]]; then
  echo "FAIL: polybar help nope: exit $code, stdout '${out:0:40}', stderr '$err'"
  fail=1
fi

page "polybar-msg --help" "$msg" --help
main=$out
page "polybar-msg -h" "$msg" -h
same "polybar-msg -h and --help" "$main" "$out"
page "polybar-msg help" "$msg" help
same "polybar-msg help and --help" "$main" "$out"
for c in action cmd hook; do
  page "polybar-msg $c --help" "$msg" "$c" --help
  sub=$out
  page "polybar-msg $c -h" "$msg" "$c" -h
  same "polybar-msg $c -h and --help" "$sub" "$out"
  page "polybar-msg help $c" "$msg" help "$c"
  same "polybar-msg help $c and $c --help" "$sub" "$out"
done
page "polybar-msg help --help" "$msg" help --help
for t in show hide toggle restart quit zsh bash fish; do
  page "polybar-msg help $t" "$msg" help "$t"
done
run "polybar-msg help nope" "$msg" help nope
if ((code == 0)) || [[ -z $err || -n $out ]]; then
  echo "FAIL: polybar-msg help nope: exit $code, stdout '${out:0:40}', stderr '$err'"
  fail=1
fi
# an unknown command fails without looking at the bars
run "polybar-msg nope x" "$msg" nope x
if ((code == 0)) || [[ $err != *"not a valid message type"* ]]; then
  echo "FAIL: polybar-msg nope x: exit $code, stderr '$err'"
  fail=1
fi

((fail == 0)) && echo ok
exit "$fail"
