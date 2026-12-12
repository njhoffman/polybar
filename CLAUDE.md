# njhoffman/polybar

Fork of polybar/polybar. Work list: `TODO.md` (priorities, categories, notes per
item); history: `CHANGELOG.md` (fork releases sit between upstream's
`[Unreleased]` and `[3.7.2]`).

## Where to work

- minerva (desktop, 12 cores): `~/ghq/github.com/njhoffman/polybar`. Quiet enough
  to build and benchmark locally. `~/git/polybar` links to it (the old
  upstream clone at `~/ghq/github.com/polybar/polybar` was removed 2026-12-04).
- charon (laptop, 8 cores): `~/ghq/github.com/polybar/polybar` (`~/git/polybar`
  links to it). Usually loaded by other sessions; build there only at `nice 19`
  and never benchmark there. Its `~/.local/bin/python3.14` (uv) has no
  `xcbgen`; xpp's configure falls back to the system `python3`, which does
  (if that ever fails: `-DPYTHON_EXECUTABLE=/usr/bin/python3`).
- Neither machine has passwordless sudo: ask the user to run apt or mounts.

## Versioning and releases

- Fork releases are annotated tags `v<upstream>-nh.<n>` (`v3.7.2-nh.11`, ...);
  `version.txt` stays upstream's. `n` restarts at 1 when a new upstream release
  is merged. Every finished change gets the next `n`, a `## [3.7.2-nh.N] - date`
  CHANGELOG section and its TODO items ticked.
- Upstream's own changelog entries (cherry-picked PRs, upstream fixes) go in
  upstream's `[Unreleased]` section; the fork section says what changed for us.
- Never push upstream's tags to origin. `push.followTags` is on in the user's
  git config, so `git push origin master` already sends reachable annotated
  tags; check `git ls-remote --tags origin` afterwards. Fetch upstream with
  `--no-tags` (e.g. `git fetch upstream pull/NNNN/head:pr-NNNN --no-tags`).
- After a push the user asked for: `gh release create vX --verify-tag --title
  "polybar X" --notes-file <that CHANGELOG section>` for each new tag. The
  Release Workflow (`.github/workflows/release.yml`) then attaches the source
  tarball and puts a Download section (with its sha256) above the notes; do
  not write one yourself.
- GitHub Actions runs on the fork: CI (`ci.yml`) on every pushed branch and
  tag, so a push checks CI changes; `gh run list -R njhoffman/polybar` shows
  the runs.

## Build and test

`just` lists the recipes: `build`, `test` (unit tests through test-progress),
`test-x11`, `lint [fix] [all | FILE...]` (clang-format on changed lines, clang-tidy on changed `.cpp`; `fix` formats those lines in place; `common/lint.sh`), `release`, `bench`, `man [PAGE]`, `completions [BIN]` (writes the
zsh/bash/fish scripts a build generates into your dirs), `install [REF]` (the
recipe, newest fork tag by default), `relaunch`, `version`, `unpushed`. By hand:

```sh
# build dirs go under build/ (the only ignored one)
# unit tests (googletest v1.18.0, needs CMake 3.16+)
cmake -S . -B build/tests -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTS=ON -DBUILD_DOC=OFF
cmake --build build/tests -j"$(nproc)" --target all_unit_tests
ctest --test-dir build/tests --output-on-failure

# release build with microbenchmarks
cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release -DBUILD_BENCHMARKS=ON -DBUILD_DOC=OFF
cmake --build build/release -j"$(nproc)" --target all_benchmarks polybar polybar-msg

python3 -m unittest bench/test_bench.py   # benchmark harness tests
```

Install the user's own build with the shell recipe (`~/.shell`):
`recipe install polybar -f -y` builds the fork's master into `~/.local`: that is
`origin/master`, so a release not pushed yet needs `POLYBAR_REF=vX` (a local
tag resolves). `-y` skips the front end's question, which otherwise needs a
terminal (`RECIPE_YES=1` alone only skips the recipe's own). Running bars keep
the old binary until relaunched; from a session without the bars' environment,
`i3-msg 'exec --no-startup-id ~/.config/polybar/launch.sh'` (one argument, or
i3-msg takes `--no-startup-id` as its own) starts them as i3 does at login.

### X11 checks (Xvfb)

Configure with `-DBUILD_X11_TESTS=ON` and run `ctest -L x11` (after `make
all_x11_tests`) for the eleven that need no special setup. With the option on, a
plain `ctest` runs them too; `ctest -LE x11` leaves them out. Each script also
runs by hand:

`tests/x11/xwindow_event_mask.sh POLYBAR` and
`tests/x11/script_pixmap_leak.sh POLYBAR [SECONDS]`,
`tests/x11/xwindow_title_tags.sh POLYBAR` and
`tests/x11/pulseaudio_reconnect.sh POLYBAR` (restarts the real sound server) and
`tests/x11/pulseaudio_wakeups.sh POLYBAR` (sets the real volume for a moment) and
`tests/x11/module_races.sh POLYBAR POLYBAR_MSG` (a `-fsanitize=thread` build in `build/tsan`, see the script) and
`tests/x11/tray_clients.sh POLYBAR` (needs python3-gi) and
`tests/x11/ipc_hook_hang.sh POLYBAR POLYBAR_MSG` and
`tests/x11/script_fd_leak.sh POLYBAR [IFACE]` and
`tests/x11/mpd_races.sh POLYBAR` (TSan build; starts its own mpd) and
`tests/x11/reload_clicks.sh POLYBAR [RELOADS]` (`WM=i3` for an i3 on the display) and
`tests/x11/alignment_reentry.sh POLYBAR` and
`tests/x11/network_missing_iface.sh POLYBAR` and
`tests/x11/active_monitor.sh POLYBAR` and
`tests/x11/text_shrink.sh POLYBAR` and
`tests/x11/font_fallback.sh POLYBAR` (needs DejaVu Sans) run a bar on Xvfb and print
`ok` or `FAIL`; `tests/x11/xprops.py` sets EWMH root properties and reads event
masks and pixmap counts (X-Resource), and `window TITLE` maps a titled window, `pixel X Y` prints a screen color, `desktop N` and `viewports X Y...` set the current desktop and its monitors, `opacity WIN` reads `_NET_WM_WINDOW_OPACITY`. They need Xvfb, xdotool, xterm and
python3-xlib (all on minerva). Run them against an old binary first to see them
fail. Pitfalls found the hard way:

- Start Xvfb with `-noreset`, or it wipes root properties when the last client
  disconnects.
- `xprop -set` on a fresh Xvfb silently does nothing for atoms nobody interned;
  use `xprops.py`.
- `xwininfo -id ""` waits for a mouse click; guard every window-id lookup.
- `pkill -f PATTERN` over ssh matches the remote shell's own command line.
- Unprivileged user namespaces are blocked, so `unshare -rm` mounts do not work.

### Benchmarks

`bench/run.py --build build/release` waits for load <= 0.25/core, runs the
microbenchmarks plus Xvfb end-to-end configs and appends to
`bench/results/<host>.jsonl` (committed); `bench/compare.py --host minerva`
diffs two revisions. From charon, `bench/remote.sh minerva [--build-only]` copies
the working tree to minerva and does the same there. Baseline: v3.7.2-nh.41 (2026-12-04; nh.2 before).
Recorded runs taken at different times drift by tens of percent on minerva;
to judge a change, compare two builds side by side instead:
`bench/run.py --build build/release --ab OTHER_BUILD` (micro only, A B B A
rounds on one pinned core, prints the per-benchmark B/A ratio, records
nothing). Even `--force` first waits `--wait` seconds (300) for a quiet machine.

`bench/modules.py` (run on the machine whose bars it measures, from its
session) measures each module of the user's real bars alone: a wrapper config
includes `~/.config/polybar/config.ini` and inherits the real bar, on its own
Xvfb with an i3, with a running bar's environment; it reports the polybar
process's CPU, its children's (scripts), wakeups and spawned processes per
module, minus an empty bar, appends to `bench/results/<host>-modules.jsonl` and
compares with the previous record. 60 s per module (`--duration`), ~30 min for
both bars; `--only NAME...` for a few.

## Conventions learned so far

- Prefer pure, unit-tested helpers next to the module (`modules::cpu_util`,
  `battery_util`, `parse_mountinfo_line`) over testing through sysfs or X.
- Review upstream PRs before taking them; several had wrong premises or new
  bugs (#3202, #3222). Cherry-pick clean ones (`git cherry-pick`, author kept)
  rather than retyping them.
- Do not reformat files you touch; upstream merges must stay cheap.
