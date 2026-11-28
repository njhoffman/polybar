# TODO

Work list for the njhoffman/polybar fork (upstream: polybar/polybar). Built from a
survey of the source, the upstream `hotfix/3.7.3` branch, and the upstream tracker
(161 open issues, 62 labeled bug; 43 open PRs) as of the review date.

Reviewed: 2026-11-27

Work continues on minerva (`~/ghq/github.com/njhoffman/polybar`); see `CLAUDE.md` for build, test and release notes.

## 1. Release and versioning

- [x] **Decide how the fork versions itself.** (p1) [chore] Decided: fork releases are annotated tags `v<upstream>-nh.<n>` (first: `v3.7.2-nh.1`); `version.txt` stays upstream's.
    `CMakeLists.txt:29` builds the version from `git describe --tags`, so `polybar --version` reports the fork tag. When upstream releases a new version and we merge it, `n` restarts at 1 on the new base.
- [ ] **Hotfix 3.7.3 is already folded into master.** (p2) [chore] Both commits on `hotfix/3.7.3` (790f1299 cstdint includes #3159, 2c9bde95 git top-level check #3156) are on master as e7cf47de and a66c5fd9.
    Upstream has never tagged 3.7.3; the branch has been idle since 2024-09-14. Nothing needs merging; the branch can be ignored unless upstream cuts 3.7.3.
- [x] **CHANGELOG [Unreleased] is missing the hotfix Build entries.** (p2) [docs] The hotfix branch's CHANGELOG lists the GCC 15 fix and the tarball version-detection fix under `### Build`; master's [Unreleased] has neither.
    Also missing: f99e0b1c (cstdint in `include/common.hpp`) and 455d6361 (Freetype for Arch, #3221). All added under `### Build` in 3.7.2-nh.6.

## 2. Build and CI

- [x] **CMake 4 deprecation warnings from `cmake_minimum_required(VERSION 3.5.0)`.** (p2) [bug] CMake 4 refuses only < 3.5; 3.5 warns that < 3.10 support will go (upstream #3251, no upstream fix yet). Done in 3.7.2-nh.3.
    Our files use `3.5.0...3.28`; the submodules get `CMAKE_POLICY_VERSION_MINIMUM 3.10` from `lib/CMakeLists.txt` instead of a patch; the CMP0175 warnings are fixed with an explicit `POST_BUILD`. Configure is warning-free on CMake 4.2.3 and 3.22.6, and compile commands are unchanged.
- [ ] **Use `target_link_options`.** (p3) [refactor] `cmake/cxx.cmake:107` works around CMake < 3.13; drop the workaround once the minimum is raised to 3.13 (the 3.28 in the range is a policy maximum, not the minimum).
- [ ] **Release workflow on the fork.** (p3) [chore] No workflow has ever run on njhoffman/polybar, although v3.7.2-nh.1 has a published release; probably because GitHub disables workflows on forks until enabled (unconfirmed). If enabled, `release.yml` would attach a tarball to every `v*-nh.*` release, and that tarball has no `.git`, so it would build as plain `3.7.2` from `version.txt`. Decide: leave disabled, or make the archive write the tag into `version.txt`.
- [ ] **Enable GitHub Actions on the fork.** (p2) [chore] Neither the 2026-11-28 push nor the six releases started a run, though the API lists both workflows as `active`: forks need Actions enabled once in the repository's Actions tab (owner only). Until then nothing below can be checked by pushing.
- [ ] **CI runs on ubuntu-22.04 only.** (p2) [chore] `.github/workflows/ci.yml`. Add a newer runner (24.04) or a GCC 15 / clang container job so the cstdint-class breakages are caught before distros hit them.
- [x] **Release workflow takes inputs unsafely.** (p2) [chore] Upstream PR #3252 moves workflow_dispatch inputs into `env` to avoid script injection in `.github/workflows/release.yml`. Pulled in (cherry-picked, author kept) in 3.7.2-nh.6.

## 3. Module bugs

- [x] **`internal/fs` breaks on mount points containing spaces.** (p2) [bug] The kernel escapes spaces as `\040` in `/proc/self/mountinfo`, which was never decoded, so the mount never matched the configured path (upstream #3214). Done in 3.7.2-nh.4.
    `modules::parse_mountinfo_line` decodes the escapes and also reads type and source after the `-` separator: the old fixed columns 7/8 were wrong for mounts with zero or two optional fields. Tests: `tests/unit_tests/modules/fs.cpp`. Not checked end to end: a mount needs sudo, and unprivileged user namespaces are blocked here.
- [x] **`internal/battery` misreads negative `current_now`.** (p2) [bug] Discharge reported as a negative current wrapped to ~ULONG_MAX in `%time%` and `%consumption%` (upstream #3219). Done in 3.7.2-nh.5, written from upstream PR #3222's ideas rather than cherry-picked.
    Math in `modules::battery_util` (tested in `tests/unit_tests/modules/battery.cpp`): signed parsing that rejects empty or garbled reads, remaining capacity clamped at 0 (charge above full no longer wraps), double precision, no fixed 16-byte buffer. Rate and full files come from the same family as `*_now`; when the rate file (or voltage, for current) is missing, `%time%` and `%consumption%` are empty instead of wrong.
- [ ] **Check the battery module on charon.** (p2) [test] Build the fork on charon when it is quiet and run the real bar: `%time%` and `%consumption%` should match `upower -i` within rounding. charon uses energy/power files, so the current path is covered only by the unit tests.
- [ ] **Battery never reports "full" on trickle charge.** (p3) [bug] Upstream PR #3157. Review alongside #3222.
- [ ] **network module ignores `format-prefix`.** (p3) [bug] Upstream #3246. Unconfirmed; reproduce first.
- [ ] **xworkspaces ignores `label-visible`.** (p2) [bug] Upstream #3245; may hide a visible workspace on another monitor. Related urgency bugs: #3197, #3122, #3022.
- [x] **i3 `format-padding` only applied on the left.** (p3) [bug] Upstream #2814; not i3-specific: a label ending its own color emitted `%{B-}`, back to the bar's color, so the rest of the format (text between labels and the right padding) lost `format-background`. Done in 3.7.2-nh.9: `builder::set_base_colors` makes closing tags inside a module return to the format's colors, and `decorate()` re-applies them before the trailing padding.
    Tests: builder and `tests/unit_tests/modules/format.cpp`; rendered on Xvfb, old vs new. No change for this machine's config (only `battery` combines format and label colors, and only a foreground the format does not set).
- [x] **Pixmap leak with alignment tags in tailed scripts.** (p2) [bug] Upstream #3242. Done in 3.7.2-nh.8: when a render entered an alignment block a second time (a center module printing `%{l}...%{c}...`), the block's first cairo group pattern, which holds an X pixmap, was overwritten without being destroyed. `renderer::pop_block` destroys it first.
    `tests/x11/script_pixmap_leak.sh`: nh.1 grew 57 -> 234 pixmaps (4.5 -> 18 MB) in 10 s at 20 updates/s; fixed it stays at 1. The bar renders pixel-identically.
- [ ] **Re-entering an alignment block wipes it.** (p3) [bug] Same mechanism as the pixmap leak: `renderer::change_alignment` resets a block's x and width, so a module printing `%{l}` in a bar that has `modules-left` erases the left modules (seen while testing #3242). Upstream behaviour; decide whether re-entry should append instead.
- [x] **cpu counts iowait as busy.** (p3) [bug] Upstream PR #3202's premise was off: iowait was left out of both busy and total, which still inflated the load (5% user, 50% iowait, 45% idle read 10%). Done in 3.7.2-nh.10, counted like htop: iowait is idle; irq, softirq and steal are busy.
    Not cherry-picked: the PR re-indents the whole file and drops steal. `modules::cpu_util` (tested in `tests/unit_tests/modules/cpu.cpp`) also fixes reading `values[8]` past short lines and an uncaught `std::stoull` exception on a malformed line.
- [x] **xwindow clobbers other modules' X event masks.** (p2) [bug] Upstream PR #3248, cherry-picked in 3.7.2-nh.7 (author kept). Verified on Xvfb with `tests/x11/xwindow_event_mask.sh`: in nh.1 the bar window loses every event (ButtonPress included) once it has been the active window, which explains #3243 (spectrwm focuses the bar on click); patched, the mask is kept.
    Trade-off: windows that were once active keep PropertyChange selected, so polybar receives (and ignores) their later property events. Not measured; the e2e benchmarks have no WM.
- [ ] **Pull the open tray fixes.** (p1) [bug] Upstream PRs #3258 (icons visible while docking), #3255 (crash on wallpaper change after all icons gone), #3253 (remap clients that unmap themselves).
    Together they target the long-running tray issues #2933, #3044, #3082, #3232. Review and test on this machine before merging.

## 5. Upstream features worth carrying

- [ ] **Evaluate feature PRs for the fork.** (p3) [feature] Candidates: #3254 (mpd multiple artists), #3241 (fs ramps), #3230 (i3 strip-wsnames), #3108 (pulseaudio muted ramp/bar), #2486 (pulseaudio source device), #2735 (battery auto-detect), #2868 (hover actions).
    Pick only what the local config uses; each one is a merge-conflict liability against upstream.

## 6. Code cleanup

- [ ] **Deprecated config keys still carried.** (p3) [refactor] `src/components/builder.cpp:184` (bar `spacing`), `src/components/controller.cpp:330` (old action names), `include/components/types.hpp:217`, `src/modules/bspwm.cpp:74`. Remove only if upstream does, to avoid divergence.
- [ ] **Config parser does not validate references.** (p3) [bug] `src/components/config_parser.cpp:285`: `${...}` references are not checked at parse time, so typos surface late. Upstream #2713 is the same class of problem for format tags.
- [ ] **Bridge interfaces report no link speed.** (p3) [feature] `src/adapters/net.cpp:381`.

## 7. Tests

- [ ] **No tests for module parsing logic.** (p2) [test] `tests/unit_tests/modules/` exists since 3.7.2-nh.4 with the fs mountinfo parser and battery math. Extract the parsing into testable functions as part of the fs and battery fixes above.
- [ ] **Config tests.** (p3) [test] Upstream PR #2976 adds config tests; consider pulling it.

## 8. Benchmarking

- [x] **Microbenchmarks (Google Benchmark).** (p2) [perf] `BUILD_BENCHMARKS` option, `benchmarks/` (tag parser, builder, config parser, string_util, rgba); Google Benchmark fetched at configure time, pinned to v1.9.1.
    Builds warning-free on minerva (GCC, Release).
- [x] **End-to-end harness.** (p2) [perf] `bench/run.py`: waits for load <= 0.25/core (refuses unless `--force`, which marks the record), then micro + Xvfb runs of `bench/configs/*.ini` (idle, 8 fast scripts, IPC flood), appending to `bench/results/<host>.jsonl`. `bench/compare.py` diffs two revisions on one host (5% noise threshold). Harness unit tests: `python3 -m unittest bench/test_bench.py`.
- [x] **Measure on minerva.** (p2) [chore] `bench/remote.sh minerva` copies the tree, builds at nice 19 and runs there. Baseline v3.7.2-nh.2 recorded 2026-11-27 in `bench/results/minerva.jsonl` (load 0.09/core); compare later revisions with `bench/compare.py --host minerva`.
- [ ] **Idle CPU is below the measurement resolution.** (p3) [perf] `/proc/<pid>/stat` counts in 10 ms ticks, so the idle config reads 0 ms/s. Still 0 at the 10 s default on minerva, so idle cost is under 1 ms/s; read `/proc/<pid>/schedstat` (ns) instead of utime+stime.
- [ ] **Benchmark noise on minerva.** (p3) [perf] Recorded runs differ by up to +47% on unchanged code (`BM_parse_plain_text/4096`, nh.2 vs nh.13 at load 0.27/core) while an interleaved A/B of the same binaries agrees within 3%. Either lower `--max-load`, pin the CPU governor/core (`taskset`, needs no sudo), or add an A/B mode to `bench/run.py` that alternates two builds (the throwaway version found the nh.9 builder regression).
- [ ] **Build benchmarks in CI.** (p3) [chore] Compile-only job (`-DBUILD_BENCHMARKS=ON`, target `all_benchmarks`) so they don't rot; no timing on CI runners.
- [x] **Pin googletest.** (p3) [test] `tests/CMakeLists.txt.in` fetched googletest at `main`, so test builds were not reproducible. Pinned to v1.18.0 (shallow) in 3.7.2-nh.11; test builds now need CMake 3.16+ (googletest's minimum), polybar itself still 3.5.
- [ ] **Local xpp edit.** (p3) [chore] `lib/xpp/CMakeLists.txt` has an uncommitted local change (2024-11) removing the xcbgen interpreter search; it shows as a dirty submodule. Commit it to a fork of xpp, or drop it.
