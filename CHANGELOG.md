# Changelog

All notable changes to this project will be documented in this file.
Each release should have the following subsections, if entries exist, in the
given order: `Breaking`, `Build`, `Deprecated`, `Removed`, `Added`, `Changed`,
`Fixed`, `Security`.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]
### Build
- Fixed compiler error in GCC 15 ([`#3159`](https://github.com/polybar/polybar/pull/3159)), and a missing `<cstdint>` in `include/common.hpp` for GCC 15
- Fixed version detection if release tarball is built in another repository. ([`#3152`](https://github.com/polybar/polybar/issues/3152), [`#3156`](https://github.com/polybar/polybar/pull/3156))
- Fixed the build on Arch Linux by linking Freetype ([`#3220`](https://github.com/polybar/polybar/issues/3220), [`#3221`](https://github.com/polybar/polybar/pull/3221))

### Added
- An option `unmute-on-scroll` for `internal/pulseaudio` and `internal/alsa` to unmute audio when the user scrolls on the widget.
- `internal/battery`: Added `ramp-charging` tag.
([`#3172`](https://github.com/polybar/polybar/pull/3172))
by [@stringlapse](https://github.com/stringlapse).
- Added tray-reversed = false option to tray module. Makes tray icons order reversed. ([`#3181`](https://github.com/polybar/polybar/discussions/3181))

### Changed
- `internal/pulseaudio`: Volume adjustments now preserve balance instead of volume ratios ([`#3123`](https://github.com/polybar/polybar/issues/3123), [`#3169`](https://github.com/polybar/polybar/pull/3169)) by [`@parmort`](https://github.com/parmort)
- When the `-r` flag is provided, and RandR reports zero connected active screens, polybar will not restart. This fixes polybar dying on some laptops when the lid is closed. ([`#3078`](https://github.com/polybar/polybar/pull/3078))).

### Fixed
- `internal/xwindow`: The module would clobber the X11 event mask of the active window on focus changes, which could silently break `internal/xworkspaces`'s urgency hint tracking for that window
  ([`#3122`](https://github.com/polybar/polybar/issues/3122),
  [`#3248`](https://github.com/polybar/polybar/pull/3248))
  by [@FrancisRussell](https://github.com/FrancisRussell).
- `internal/tray`: Icons that changed their XEmbed state while docking could stay hidden; the tray now subscribes to a client's property changes before reading its `_XEMBED_INFO`
  ([`#3258`](https://github.com/polybar/polybar/pull/3258)).
- `internal/tray`: A use after free (crash) when the wallpaper changed after the last tray icon with a transparent background was gone
  ([`#3255`](https://github.com/polybar/polybar/pull/3255)).
- `internal/tray`: Client windows that unmap themselves while still `XEMBED_MAPPED` (some Wine apps) are mapped again instead of disappearing
  ([`#3253`](https://github.com/polybar/polybar/pull/3253), [`#3082`](https://github.com/polybar/polybar/issues/3082)).

## [3.7.2-nh.60] - 2026-12-12
### Added
- `polybar help [TOPIC]` and `polybar-msg help [COMMAND | TOPIC]`: the help of a command (the same text as `polybar-msg COMMAND --help`, which is new too), or of a topic: a log level, a `polybar-msg cmd` command or a completion shell, each with its usage, description and examples. An unknown topic is an error (exit 1).
- The completions describe everything they offer: log levels, `cmd` commands, bars (`[bar/NAME]`) and modules; zsh groups commands, bars and topics apart, and offers the topics after `help` in all three shells.
- A `help` test (`tests/scripts/help.sh`) runs every help page of both programs, checks that `help SUB`, `SUB --help` and `SUB -h` print the same text, and times each run (a warning above 300 ms, a failure above 2 s); a unit test fails when a switch or command is missing from the man pages.

### Changed
- `--help` of both programs follows one layout: a `NAME - summary` first line, then Usage, Description, Commands, Arguments, Switches (one table, in groups), Environment, Files, Examples and See also; headings bold, names in one accent color, placeholders underlined, values and defaults dim. It wraps to `FZF_PREVIEW_COLUMNS`, then `COLUMNS`, then the terminal (at most 100 columns), so it reads well in fzf-tab previews.
- `help` as polybar's first argument is now the help command, not a bar: run a bar named `help` with `polybar -- help`. polybar now accepts `--` before the bar's name.
- `polybar-msg` rejects an unknown command before it looks at the running bars, so a mistyped command no longer removes stale sockets on its way to the error.
- `just lint fix` formats the changed lines in place, in the style `just lint` checks.

## [3.7.2-nh.59] - 2026-12-12
### Fixed
- The documentation builds without errors with current docutils: the module pages' links to the value types (format, extent, percentage with offset) no longer define targets inside substitutions, which left the tray page with error markers in place of its types.

## [3.7.2-nh.58] - 2026-12-12
### Added
- `just lint` (`common/lint.sh`): clang-format on the lines changed since `origin/master` (and new files), clang-tidy on the changed `.cpp` files (`just lint all` for every one, `just lint FILE...` for some), as findings `test-progress lint` reads. Formatting uses `common/clang-format-lint.yaml`, which makes current clang-format keep the repo's style; untouched upstream lines are not checked.

## [3.7.2-nh.57] - 2026-12-12
### Added
- A documentation page, Inactive monitors and background gradients, for the `inactive-*` keys and `background-gradient`, and why module backgrounds should use `%{B-}`.
### Fixed
- A single `background-0` (or `inactive-background-0`) is a solid color; it left the bar unpainted.
- A vertical background gradient runs over the whole bar below a top border; it ended early by the border's size.
- `.clang-tidy` no longer has `AnalyzeTemporaryDtors`, which current clang-tidy rejects, running no checks at all.

## [3.7.2-nh.56] - 2026-12-12
### Fixed
- A horizontal background gradient runs across the whole bar under the center and right modules too; each of those blocks started it over from its own left edge, so an edge-to-middle fade showed solid behind the first center module and darkened toward the middle on the right.

## [3.7.2-nh.55] - 2026-12-12
### Added
- `background-gradient = horizontal` draws the `background-N` stops left to right instead of top to bottom (`vertical`, the default).
- An inactive bar (see `inactive-background`) has its own gradient: `inactive-background-N` stops, which replace the active ones outright, and `inactive-background-gradient` for their direction (the active one by default). `inactive-background-opacity` (0.0-1.0) multiplies the alpha of the inactive background, every stop included; set on its own, it fades the bar's own background and leaves the modules alone, unlike `inactive-opacity`. For example, `inactive-background-0 = #040f19`, `inactive-background-1 = #00040f19`, `inactive-background-2 = #040f19` with `inactive-background-gradient = horizontal` fades from the ends of the bar to nothing in the middle.

## [3.7.2-nh.54] - 2026-12-10
### Added
- Shrinkable text: what a script prints between `%{S}` and `%{S-}` is cut, with an ellipsis, when the left modules would otherwise push the center ones (or the right ones, without a center), and only as far as needed. `%{S+}` in it marks a point to keep in view, so the start is cut too. Clickable areas move with their contents (see the Shrinkable text page).

## [3.7.2-nh.53] - 2026-12-04
### Added
- `format-minwidth = 120px` (or `pt`) pads a format to at least that width as it is drawn, which `label-minlen` cannot do for text mixing fonts or icons; `format-minwidth-align = left|center|right` places the contents in it. The padding takes the format's colors and clickable areas move with their contents. Scripts can print the tag it writes, `%{W<width>[:l|c|r]}...%{W-}` (see the Minimum width page).

## [3.7.2-nh.52] - 2026-12-04
### Added
- History graphs: `<graph-load>` (cpu), `<graph-used>` and `<graph-swap-used>` (memory) draw the last `NAME-history` samples (8 by default), oldest first, each with the ramp level (`NAME-0..N`) of its own value, so per-level colors color each sample; `NAME-empty` fills the slots without a sample yet and `NAME-spacing` separates them. A sparkline without a script (see the History graphs page).

## [3.7.2-nh.51] - 2026-12-04
### Added
- Named fonts: a bar's `font-NAME = PATTERN;OFFSET` keys load after its numbered fonts, and `%{T:NAME}`, `label-font = NAME` and `format-font = NAME` select them, so a module shared by bars with different font lists can mean the same font in each. A name the bar does not define draws in the default font with a warning (see the Fonts page).

## [3.7.2-nh.50] - 2026-12-04
### Added
- `polybar --list-actions [BAR]` and `polybar-msg --list-actions [PID]` print the actions of the modules as `NAME.ACTION` (`i3.next`, `date.toggle`, `i3.focus.` for one that takes data), from a table of each module type's actions that a unit test keeps in step with what the modules register.

### Changed
- `polybar-msg action '#` completes whole actions (`#date.toggle`), not only `#MODULE.`.

## [3.7.2-nh.49] - 2026-12-04
### Added
- `polybar-msg --list-modules [PID]` prints the modules the running bars show, each read with that bar's own `-c` config, bar name and environment, so module lists set from environment variables (`modules-left = ${env:...}`) are found.

### Changed
- `polybar-msg action '#` and `hook` complete the modules of the running bars, and with `-p PID` those of that bar only; the config's `[module/NAME]` sections when no bar runs.

## [3.7.2-nh.48] - 2026-12-04
### Fixed
- Text with invalid UTF-8 (a script printing a Latin-1 byte) is reported once per set of bad bytes, naming them (`Dropping invalid UTF-8 bytes (e9) in '...'`), instead of on every render with a hex dump of the whole text.

## [3.7.2-nh.47] - 2026-12-04
### Added
- `polybar --completion zsh|bash|fish` and `polybar-msg --completion zsh|bash|fish` print completion scripts that read the config as you type: bar names (`--list-bars`, so included files and `-c` count), the keys `-d` prints, module names for `polybar-msg action '#MODULE.'` and `hook`, and running bars' PIDs with their command lines for `-p`. `cmake --install` now installs these for all three shells (fish into `share/fish/vendor_completions.d`) in place of the static `contrib/` files, so the provision recipe installs them too.
- `polybar --list-bars`, `--list-keys [BAR]` (the bar's keys, inherited ones too) and `--list-modules [BAR]` (the bar's modules, or every `[module/NAME]` without a bar); none of them needs X. `polybar-msg --list-pids` prints the bars that take messages.
- A `justfile`: build, test (through test-progress), x11 checks, benchmarks, man pages, completions, install through the recipe, relaunch.

### Changed
- `--help` of polybar and polybar-msg: options grouped by purpose, examples, the config search path and the environment, colored on a terminal like notifyd's (`NO_COLOR` turns colors off, `FORCE_COLOR` on).
- A long option takes its value as the next argument too: `--config FILE` works like `--config=FILE`.
- The man pages describe the new options, with examples, the environment and the font log messages of nh.46.
- An unrecognized argument prints a pointer to `--help` instead of the whole usage.

### Fixed
- Without `-c`, a directory at `~/.config/polybar/config` (where many configs keep their included files) was taken as the config file and every bar failed to start; directories are skipped now.

## [3.7.2-nh.46] - 2026-12-04
### Changed
- A glyph that the font asked for with `%{Tn}` lacks is logged once (notice level) with the font that drew it instead, e.g. `font-12 (%{T13}) has no glyph for '▁' (U+2581); drawing it with font-0`. Text in the default font falls back silently as before.
- A `%{Tn}` beyond the bar's fonts is logged once as a warning; the text still uses the default font.

### Fixed
- "Dropping unmatched character" is logged once per character, not each time the text is drawn (an xwindow title with one missing glyph grew a log to 43 MB).
- With `%{Tn}`, the remaining fonts are tried in config order. Before, the asked-for font swapped places with font-0, so `%{T13}` tried font-12, font-1 ... font-11, font-0, font-13. Text whose glyphs exist in several fallback fonts may now be drawn with an earlier one.

## [3.7.2-nh.45] - 2026-12-04
### Changed
- Development notes only (`CLAUDE.md`), no change to polybar: GitHub Actions does run on the fork (CI on every push, the Release Workflow on a published release); `~/git/polybar` on minerva links to the fork; installing with the recipe builds `origin/master`, so an unpushed release needs `POLYBAR_REF`, and the bars are relaunched through i3.

## [3.7.2-nh.44] - 2026-12-04
### Added
- `<animation-NAME>` in any format of any module: frames `animation-NAME-0`, `animation-NAME-1`, ... (labels, with `animation-NAME-foreground` and the like as for other animations) and `animation-NAME-framerate` in milliseconds (default 1000). The animation moves only while the format being shown contains it, so one in `format-warn` blinks only while the warning lasts, and at its own framerate, faster than the module's `interval` if wanted. Each frame redraws the bar (about 0.7 ms on a 1920 px bar with 12 modules), so keep fast ones few.
  ```ini
  [module/cpu]
  format-warn = <animation-alert> <label-warn>
  animation-alert-0 = !
  animation-alert-1 = " "
  animation-alert-framerate = 150
  ```

### Changed
- `internal/battery` and `internal/network` animations run on one animation thread per module, shared with the generic ones.
- An `animation-*-framerate` of 0 or less is a config error; it made the animation thread spin.

### Fixed
- Stopping `internal/battery` or `internal/network` with an animation waited up to one frame: their animation threads could not be woken.

## [3.7.2-nh.43] - 2026-12-04
### Changed
- `internal/pulseaudio` sleeps until the sound server reports a change (or a lost connection) instead of checking every 25 ms: an idle bar's module wakes about once a second rather than 40 times, and a volume change shows sooner (31 ms rather than 67 in the new `tests/x11/pulseaudio_wakeups.sh`).

## [3.7.2-nh.42] - 2026-12-04
### Added
- `bench/modules.py`: the CPU cost of each module of the user's real bars, one module at a time (its own Xvfb with an i3, the session's environment, the real module definitions): polybar's own CPU, that of the scripts it starts, wakeups and spawned processes, minus an empty bar; appended to `bench/results/<host>-modules.jsonl` and compared with the previous record. First records on minerva for nh.41, with a new `bench/run.py` baseline.

## [3.7.2-nh.41] - 2026-12-04
### Added
- Bar settings `inactive-background` and `inactive-opacity` for multi-monitor setups: a bar whose monitor is not the active one (the monitor showing the current desktop, i3's focused workspace) uses `inactive-background` as its background (`#00000000` for transparent, with a compositor) and/or is drawn at `inactive-opacity` (0.0-1.0, the whole bar, module backgrounds included; needs a compositor). It switches back as soon as its monitor is active again. Works with any WM that sets `_NET_CURRENT_DESKTOP` and `_NET_DESKTOP_VIEWPORT`; without them every bar stays active. `inactive-opacity` combines with `dim-value`.
- `internal/xwindow`: `pin-output = true` shows a window's title only on the bar of the monitor it is on; with `pin-show-last = true` the bar of an inactive monitor keeps the title of the window last active there while it is still shown there (otherwise `label-empty`). Based on upstream PR #1122, reworked: a window belongs to the monitor its center is on, so it works however workspaces are spread over the monitors.

### Fixed
- Reading `_NET_DESKTOP_VIEWPORT` leaked the reply (xworkspaces read it on every desktop change).

## [3.7.2-nh.40] - 2026-12-03
### Changed
- Timer modules (date, cpu, memory, network, ...) wake once per interval again: since nh.33 they woke every second, so that they would update right after a suspend. They now wait on a timer on the boot clock, which keeps running while the machine sleeps, so they update right after a resume without the extra wakeups (on the laptop here, a bar with three `interval = 60` modules went from 186 wakeups a minute to 5).

## [3.7.2-nh.39] - 2026-12-03
### Fixed
- `internal/network`: a wireless interface re-created under the same name (a USB stick replugged, a driver reset on resume) stayed disconnected until the bar restarted. The module notices the new interface and opens it again.
- `internal/battery`: plugged in but not gaining charge ("Not charging", or "Charging" at a rate of 0) showed `format-full` at any charge, hiding a low battery behind a weak charger or a heat hold. At or below `low-at` it now shows `format-low`. A charging rate of 0 counts as full only once it has lasted a minute with the charge not rising, so a charger just plugged in, or a driver that always reports 0, shows charging; a charge limit (a laptop that stops at 80%) still shows full after that minute.

### Changed
- `internal/network`: since nh.37 an interface that does not exist is shown as disconnected instead of disabling the module, so a misspelled `interface` no longer stops the bar from starting. The warning about it now repeats once a minute while the interface is missing.

## [3.7.2-nh.38] - 2026-12-03
### Fixed
- The wireless network SSID parsing (nl80211) read element lengths as signed bytes and dropped an SSID that ended the element list. Neither shows up with a normal access point, where the SSID comes first; an SSID full of punctuation (upstream #739) was never the problem: it is read byte for byte and has shown as plain text since nh.17.
- With the wireless-tools backend (`WITH_LIBNL=OFF`), `%essid%` could show garbage after the network name: the kernel does not NUL-terminate it. The reported length is used now.

## [3.7.2-nh.37] - 2026-12-03
### Fixed
- `internal/network` showed WireGuard (and other virtual) interfaces as disconnected while they were up, even with `unknown-as-up = true`: their drivers cannot report a link the usual way (ethtool). When they cannot, the interface's own up and running flags decide (`ip link`'s `UP` and `LOWER_UP`), without any setting.
- An `internal/network` module whose interface did not exist when the bar started was disabled for the whole session ("Invalid network interface"). It now shows `format-disconnected` until the interface appears and follows it from then on; an interface that is deleted and created again (a VPN tunnel per connection, a USB adapter) is picked up again.

## [3.7.2-nh.36] - 2026-12-03
### Fixed
- A module that prints an alignment tag for a section the bar already drew (`%{l}` from a module in `modules-center`, say) now adds to that section instead of drawing over it from its start. Before, the earlier modules in it disappeared and their click areas stayed where they had been, under the new content.

## [3.7.2-nh.35] - 2026-12-03
### Fixed
- At startup, the bar could draw a module before its first update, from its defaults: a wireless `internal/network` module showed as disconnected, with `%essid%` and the like unreplaced, for about a second (in about a quarter of starts on the laptop here). A module now appears with its first real output.
- `SpawnAsync.is_async` read an uninitialized exit status and failed under GCC 15 (the `gcc15` CI job).

### Added
- `bench/run.py --ab OTHER_BUILD` compares the micro benchmarks of two builds side by side (A B B A rounds, median B/A ratio per benchmark), where separate recorded runs drift by tens of percent. Micro benchmarks run pinned to one core (`--cpu`).

### Changed
- `bench/run.py` measures a bar's CPU time in nanoseconds over all its threads (schedstat) instead of 10 ms clock ticks, so the idle config no longer reads 0.

## [3.7.2-nh.34] - 2026-12-03
### Fixed
- `internal/network` (wireless, nl80211): after a disconnect, `%essid%` and `%signal%` kept the lost network's values instead of clearing (upstream [`#2805`](https://github.com/polybar/polybar/issues/2805)), and the module could go on reporting connected while the interface stayed up. A netlink socket also leaked each time connecting to it failed.

## [3.7.2-nh.33] - 2026-12-02
### Fixed
- `internal/battery`: a battery that is plugged in but not charging shows `format-full`. A charge threshold (`status` reads `Not charging`) used to show as discharging, or low; so did a battery the kernel reports `Full` below `full-at`; and one that keeps reporting `Charging` at a rate of 0 at its threshold showed as charging forever (upstream PR [`#3157`](https://github.com/polybar/polybar/pull/3157), which would also have shown a discharging battery with a rate of 0 as full).
- Timer modules (`date`, `cpu`, `memory`, ...) update within a second of a resume from suspend instead of sleeping out the rest of their interval: a 60 s module could show stale values for up to a minute.

## [3.7.2-nh.32] - 2026-12-02
### Added
- A module warns when a `format` or `format-*` key belongs to none of its formats and so is never read, and lists the formats it has: `format-prefix` on `internal/network`, whose formats are `format-connected`, `format-disconnected` and `format-packetloss`, did nothing without a word (upstream [`#3246`](https://github.com/polybar/polybar/issues/3246)).
- `tests/x11/reload_clicks.sh` (also in `ctest -L x11`): clicks an action after `-r` reloads and after a screen change under `screenchange-reload`, optionally under i3. Upstream [`#3007`](https://github.com/polybar/polybar/issues/3007) (clicks dead after a reload) does not reproduce with it.

## [3.7.2-nh.31] - 2026-12-02
### Changed
- TODO.md: the upstream feature PRs (#3254, #3241, #3230, #3108, #2486, #2735, #2868) are evaluated and none is taken: the local config uses none of them, and each would be a merge-conflict risk.

## [3.7.2-nh.30] - 2026-12-02
### Changed
- Code: `config::get<const char*>()` no longer compiles; it returned a pointer into a string that was already destroyed (nothing used it).
- TODO.md: upstream PR [`#2898`](https://github.com/polybar/polybar/pull/2898) (padding colors after the suffix) is covered by 3.7.2-nh.9 and will not be cherry-picked.
- The local `lib/xpp` edit on charon (a hardcoded `xcbgen` path) is gone: the stock submodule configures there.

## [3.7.2-nh.29] - 2026-12-02
### Fixed
- `internal/mpd`: its thread changed the player status, and dropped and reopened the connection, while the bar was drawing the module from them (ThreadSanitizer: 5 race reports per run). The status now changes only while the module is not being drawn, and drawing no longer touches the connection.

### Added
- A `${section.key}` reference that cannot resolve (a typo in the section or key, and no `:fallback`) is reported as a warning with its file and line when the config is loaded, instead of only when the value is read. Checked are the bar, its modules, `settings` and `global/wm`, following chains of references; `env:`, `xrdb:` and `file:` references are not.
- `tests/x11/mpd_races.sh`: runs the mpd module against a private mpd while `mpc` keeps changing it, under ThreadSanitizer.
- Unit tests for the config getters and value conversions (upstream PR [`#2976`](https://github.com/polybar/polybar/pull/2976)).
- `-DBUILD_X11_TESTS=ON` registers six of the Xvfb checks in `tests/x11` with ctest under the label `x11` (`ctest -L x11`; `make all_x11_tests` builds polybar and polybar-msg for them). A check whose tools are missing is reported as not run. `script_fd_leak.sh` now starts the bar without the descriptors it inherited itself (ctest's log).

### Changed
- `internal/network` on a bridge (`br0`, ...): `%linkspeed%` shows the speed of its fastest connected member port, or `N/A` if none reports one; it was always `0 Mbit/s`.

### Build
- CMake 3.16 or newer is required (was 3.5; the tests already needed 3.16). Linker flags are set with `target_link_options` on the targets instead of `CMAKE_EXE_LINKER_FLAGS`, so `polybar --version` and the configure summary no longer list them twice.

## [3.7.2-nh.28] - 2026-12-02
### Fixed
- Scripts no longer inherit the bar's own descriptors: the legacy IPC fifo (with `enable-ipc`) and the `internal/network` module's socket stayed open in every script and background job polybar started. Everything polybar opens itself (also the bspwm socket and the inotify fds of battery and backlight) is now close-on-exec.
- `label-maxlen`, `label-minlen` and token limits (`%output:0:20:...%`) count only the text that is shown: formatting tags in a script's output or a label (`%{F#f00}`, action tags) made the text cut short, or cut inside a tag (upstream [`#531`](https://github.com/polybar/polybar/issues/531)). Tags after the cut are kept, so a color or click area opened before it is still closed.
- `internal/date` with `interval = 60` changed the minute up to a minute late (upstream [`#3192`](https://github.com/polybar/polybar/issues/3192)): timer modules lined their updates up with the time since boot instead of the clock. They now update just after each full interval on the clock (20 ms after, where it used to be a random offset plus 500 ms).

### Added
- `tests/x11/script_fd_leak.sh`: a script module lists the descriptors it inherited; on nh.27 they include the fifo and the network socket.

## [3.7.2-nh.27] - 2026-11-28
### Fixed
- The bar could freeze for good while running an ipc hook (`custom/ipc`) or reading any command's output: the pipes polybar creates for a command were inherited by every other script started at the same moment, and one that kept running (a tail script, a background job) held the write end open, so the read never ended. The main thread blocks on that read for ipc hooks, which froze the whole bar (upstream [`#3017`](https://github.com/polybar/polybar/issues/3017), reported as freezes on i3 with some script modules). The pipes are now close-on-exec.

### Added
- `tests/x11/ipc_hook_hang.sh`: triggers an ipc hook while script modules keep starting background jobs and watches the main thread; on nh.26 it hangs within seconds.

## [3.7.2-nh.26] - 2026-11-28
### Changed
- TODO.md: the CI items are done (first green fork runs: all 10 jobs); Actions on the fork run when dispatched, but pushes and releases do not trigger them yet.

## [3.7.2-nh.25] - 2026-11-28
### Build
- clang 15 and later build under `-Werror` again (the ubuntu-24.04 clang 18 CI job failed): `-Wunqualified-std-cast-call` is off (the codebase calls `move()`/`forward()` unqualified throughout), and deprecations stay warnings rather than errors (clang reports `std::iterator` as the base of xpp's `reply_iterator` even from a system header). Older clang does not get the flags it does not know.

## [3.7.2-nh.24] - 2026-11-28
### Changed
- CI: the full g++/clang++ builds run on ubuntu-24.04 as well as 22.04, a new job builds and tests with GCC 15 in a fedora:42 container, and a new job compiles the microbenchmarks. The Codecov upload runs only when a `CODECOV_TOKEN` secret exists (none on the fork, where it failed every run); the coverage file is kept as a run artifact.
- Release workflow: the archive writes the release tag into `version.txt` before `.git` is removed, so a tarball of a fork release builds as `3.7.2-nh.N`, not plain `3.7.2`.

## [3.7.2-nh.23] - 2026-11-28
### Fixed
- `internal/memory`: a `/proc/meminfo` field of 0 was skipped (so `MemAvailable: 0` fell back to the old-kernel estimate), that estimate could wrap around below 0, and an unreadable meminfo divided 0 by 0. Parsing and the summary are now `memory_util` functions with unit tests.
- `internal/network`: a speed computed over no elapsed time (infinite) made the unit loop pop from an empty list (undefined behavior); such a rate now shows as 0, and rates above 999 G stay in G. `net::format_speedrate` has unit tests.

## [3.7.2-nh.22] - 2026-11-28
### Fixed
- Pulled in the open upstream tray fixes #3258, #3255 and #3253 (cherry-picked, authors kept; see [Unreleased]).

### Added
- `tests/x11/tray_clients.sh`: Gtk status icons and a bare XEmbed client that unmaps itself on a transparent bar, then a wallpaper change with no icons left. On nh.21 the self-unmapped client stays hidden; the crash of #3255 did not reproduce here, even under AddressSanitizer, although the trace shows the patched path being taken. `xprops.py wallpaper` sets a root pixmap.

## [3.7.2-nh.21] - 2026-11-28
### Fixed
- `tests/x11/xwindow_event_mask.sh` maps its second window with `xprops.py window` instead of xterm, which it could not find on Xvfb on minerva.

## [3.7.2-nh.20] - 2026-11-28
### Fixed
- Modules no longer change their labels while the bar is drawing them. Timer modules (cpu, memory, date, network, ...), event modules (i3, pulseaudio, ...) and inotify modules (backlight, battery) now update under the same lock the bar renders with, but still wait for events (an i3 socket, inotify) without it, so a quiet i3 never holds up the bar (upstream [`#1732`](https://github.com/polybar/polybar/issues/1732)). Found and checked with ThreadSanitizer.
- `internal/i3`: the mode label is changed in the module's update, not in the i3 event callback; stopping the module (on reload or exit) no longer reconnects to i3 while the sockets are being closed.

### Added
- `tests/x11/module_races.sh`: runs timer, event (with its own i3), and script modules under a ThreadSanitizer build with clicks, IPC and reloads, and fails on races in polybar code.

## [3.7.2-nh.19] - 2026-11-28
### Fixed
- A config value that references itself, directly (`background = ${bar/top.background}`) or through other keys, no longer crashes polybar with a stack overflow: it is a config error that names the cycle, e.g. `Circular reference: ${colors.a} -> ${colors.b} -> ${colors.a}` (upstream [`#783`](https://github.com/polybar/polybar/issues/783)).
- `${section.key:fallback}` returned the fallback even when the key existed; the fallback is now used only when the key or section is missing, as documented.

## [3.7.2-nh.18] - 2026-11-28
### Fixed
- `internal/pulseaudio`: restarting the sound server (`systemctl --user restart pipewire-pulse`, `pulseaudio -k`) no longer crashes the bar on the next scroll or click, and the module reconnects on its own: first attempt at once, then backing off from 0.5 s to every 10 s until the server is back. While disconnected it shows `format-muted` with the last known volume and ignores clicks and scrolls (upstream [`#3240`](https://github.com/polybar/polybar/issues/3240), [`#1580`](https://github.com/polybar/polybar/issues/1580), [`#1808`](https://github.com/polybar/polybar/issues/1808)). Operations that did not complete no longer hang the module, a failed volume or mute change no longer leaves the mainloop locked, and reading the volume no longer races with a scroll.

### Added
- `tests/x11/pulseaudio_reconnect.sh`: restarts and stops the real sound server under a test bar (audio drops briefly; the volume is put back).

## [3.7.2-nh.17] - 2026-11-28
### Added
- The `%{%}` tag: a literal `%{`, for text that must not be parsed as tags. Scripts that print outside text can use it too (see `doc/user/actions.rst`).
- `tests/x11/xwindow_title_tags.sh`: Xvfb check that a window title cannot create a clickable command; `tests/x11/xprops.py window TITLE` maps a titled window without xterm.

### Security
- Window titles, mpd song tags and Wi-Fi ESSIDs are shown as text, no longer parsed as formatting tags or tokens (upstream [`#1701`](https://github.com/polybar/polybar/issues/1701)). A window titled `%{A1:cmd:}x%{A}` made a clickable area on the bar that ran `cmd` through the shell; a malformed tag could hang the bar. Affects `internal/xwindow` (`%title%`, `%class%`, `%instance%`), `internal/mpd` (`%artist%`, `%album-artist%`, `%album%`, `%title%`, `%date%`) and `internal/network` (`%essid%`). Token and label `maxlen` still apply and cannot cut the escaping in half.

## [3.7.2-nh.16] - 2026-11-28
### Changed
- TODO.md: new items from a pass over upstream's open issues and PRs, ranked by what the local config uses: window titles parsed as format tags (#1701), pulseaudio crashing when pipewire restarts (#3240, #1580), i3 freezes, self-referencing config values (#783), the module update/build race (#1732), and smaller network, date, truncation, reload and font items.

## [3.7.2-nh.15] - 2026-11-28
### Fixed
- Benchmarks: results waiting to be committed in `bench/results/` no longer mark a run as `-dev` (modified code).

### Added
- minerva benchmark records for 3.7.2-nh.13 (with the builder slowdown) and 3.7.2-nh.14 (fixed).

## [3.7.2-nh.14] - 2026-11-28
### Fixed
- Building module output was 8-16% slower since 3.7.2-nh.9: every closing color tag concatenated a new string. The closing tags are now built once per format (A/B on minerva against 3.7.2-nh.2: -3% to +1%).

### Added
- Benchmark `BM_builder_module_format_colors`: the builder with a format's base colors set, as every module with format colors uses it.

## [3.7.2-nh.13] - 2026-11-28
### Fixed
- `CLAUDE.md`: build directories moved under `build/` (`build/tests`, `build/release`), the only git-ignored build path; the commands were run as written on minerva.

## [3.7.2-nh.12] - 2026-11-28
### Added
- `CLAUDE.md`: working notes for continuing the fork on another machine (where to work, build and test commands, X11 checks and their pitfalls, versioning and tag rules).

## [3.7.2-nh.11] - 2026-11-28
### Build
- Unit tests use googletest v1.18.0 instead of its moving `main` branch (shallow clone), so test builds are reproducible. Building the tests needs CMake 3.16 or newer.

## [3.7.2-nh.10] - 2026-11-28
### Changed
- `internal/cpu`: Load is counted like htop: time waiting on I/O counts as idle, and interrupt (irq, softirq) and steal time as busy. Before, I/O wait and interrupts were left out entirely, which overstated the load on systems with a lot of I/O wait (upstream PR [`#3202`](https://github.com/polybar/polybar/pull/3202)).

### Fixed
- `internal/cpu`: A `/proc/stat` line with fewer fields was read past its end, and a malformed one threw an uncaught exception.

## [3.7.2-nh.9] - 2026-11-28
### Fixed
- Module formats: after a label (or ramp, bar, animation) with its own background, foreground, underline or overline, the rest of the format went back to the bar's colors instead of the format's, which left `format-padding` on the right in the bar's background ([`#2814`](https://github.com/polybar/polybar/issues/2814)). A label's underline or overline inside a format that has one now switches back to the format's color instead of turning the line off.

## [3.7.2-nh.8] - 2026-11-28
### Fixed
- A module whose output switches alignment back to the block it started in (e.g. `%{l}...%{c}...` in `modules-center`) leaked one X pixmap per redraw, so a tailed `custom/script` grew polybar's X memory without bound ([`#3242`](https://github.com/polybar/polybar/issues/3242)).

### Added
- `tests/x11/script_pixmap_leak.sh POLYBAR [SECONDS]`: Xvfb check of polybar's X pixmap count under a fast tailed script (not part of ctest).

## [3.7.2-nh.7] - 2026-11-27
### Fixed
- `internal/xwindow`: Once the bar itself had been the active window (window managers that focus the bar on click, e.g. spectrwm), it stopped receiving clicks, because the module overwrote and then cleared the bar window's event mask ([`#3243`](https://github.com/polybar/polybar/issues/3243)); upstream PR [`#3248`](https://github.com/polybar/polybar/pull/3248), see [Unreleased].

### Added
- `tests/x11/xwindow_event_mask.sh POLYBAR`: Xvfb check that the bar window keeps its event mask across focus changes (not part of ctest).

## [3.7.2-nh.6] - 2026-11-27
### Security
- Release workflow: the manual tag input and step outputs reach the shell and `github-script` through `env` instead of being pasted into the script, closing a script-injection path; the job declares `contents: write` (upstream PR [`#3252`](https://github.com/polybar/polybar/pull/3252)).

### Changed
- Upstream's [Unreleased] section now lists the GCC 15, tarball version-detection and Arch Freetype build fixes that were already in the code.

## [3.7.2-nh.5] - 2026-11-27
### Fixed
- `internal/battery`: `%time%` and `%consumption%` were garbage on drivers that report discharge current as negative ([`#3219`](https://github.com/polybar/polybar/issues/3219)), and `%time%` was huge while charging when the charge read slightly above full.
- `internal/battery`: Capacity, rate and full-capacity files are no longer mixed across the charge (Ah) and energy (Wh) families, which gave numbers off by about the voltage. If the matching rate file (or `voltage_now`, for current) is missing, the module still loads and `%time%` and `%consumption%` are empty, where it used to refuse to start without `voltage_now`.

## [3.7.2-nh.4] - 2026-11-27
### Fixed
- `internal/fs`: Mount points whose path contains a space, tab, newline or backslash were reported as not mounted ([`#3214`](https://github.com/polybar/polybar/issues/3214)).
- `internal/fs`: `%type%` and `%fsname%` showed the wrong columns for mounts with no optional fields in `/proc/self/mountinfo` (private mounts) or with more than one (e.g. bind mounts with `shared:` and `master:`).

## [3.7.2-nh.3] - 2026-11-27
### Build
- Configuring with CMake 3.31 or 4.x no longer prints deprecation and CMP0175 warnings: `cmake_minimum_required` uses `3.5.0...3.28`, and the xpp and i3ipcpp submodules are configured with `CMAKE_POLICY_VERSION_MINIMUM` 3.10 (pass your own value to override) ([`#3251`](https://github.com/polybar/polybar/issues/3251)).

## [3.7.2-nh.2] - 2026-11-27
### Added
- Benchmarks: `-DBUILD_BENCHMARKS=ON` builds microbenchmarks of the tag parser, builder, config parser, string and color utilities; `bench/run.py` runs them plus end-to-end Xvfb runs (CPU, peak memory, IPC latency) on a quiet machine and records results per host in `bench/results/`; `bench/compare.py` compares two revisions; `bench/remote.sh HOST` benchmarks on another machine (`--build-only` to just compile there).

## [3.7.2-nh.1] - 2026-11-27
First release of the njhoffman/polybar fork, based on upstream master (3.7.2 plus the [Unreleased] changes above).
### Added
- `TODO.md` tracking fork work: upstream bugs and PRs to pull in, build fixes, and test gaps.

## [3.7.2] - 2024-08-17
### Fixed
- `custom/script`: When a script with `tail = true` received multiple lines quickly, only the first would get displayed ([`#3117`](https://github.com/polybar/polybar/issues/3117), [`#3119`](https://github.com/polybar/polybar/pull/3119)) by [@Isak05](https://github.com/Isak05)
-  Token min-length calculations would behave differently when non-ASCII characters appear in the token ([`#3074`](https://github.com/polybar/polybar/issues/3074), [`#3087`](https://github.com/polybar/polybar/pull/3087)) by [@nklloyd](https://github.com/nklloyd)
-  i3: Fix duplicated rendering for non-full-width bars ([`#3091`](https://github.com/polybar/polybar/pull/3091), [`#3060`](https://github.com/polybar/polybar/issues/3060))
- `internal/backlight`: Module could display the literal `%percentage%` token if the backlight reports a value of 0 at startup ([`#3081`](https://github.com/polybar/polybar/pull/3081)) by [@unclechu](https://github.com/unclechu)
- `internal/tray`: Fix crash during restarting, when tray icons were not removed proberly ([`#3111`](https://github.com/polybar/polybar/issues/3111), [`#3112`](https://github.com/polybar/polybar/pull/3112))
- `custom/ipc`: Module would display the literal `%output%` token before the initial hook finished executing ([`#3131`](https://github.com/polybar/polybar/issues/3131), [`#3140`](https://github.com/polybar/polybar/pull/3140))
- renderer: Pseudo-transparency rendering artifacts when wallpaper does not fill entire screen ([`#3096`](https://github.com/polybar/polybar/pull/3096), [`#3041`](https://github.com/polybar/polybar/issues/3041))

## [3.7.1] - 2023-11-27
### Build
- Fixed missing header when using `libc++` in clang 15 and below

### Changed
- `internal/tray`: The module must use the `<tray>` tag (this is the default) ([`#3037`](https://github.com/polybar/polybar/pull/3037))

### Fixed
- Modules did not validate that all tags (e.g. `<label>`) used in a format were valid for that format ([`#3043`](https://github.com/polybar/polybar/issues/3043), [`#3045`](https://github.com/polybar/polybar/pull/3045))
- `internal/tray`: Fixed `module-margin` and `separator` being applied to completely empty tray module ([`#3036`](https://github.com/polybar/polybar/issues/3036), [`#3037`](https://github.com/polybar/polybar/pull/3037))

## [3.7.0] - 2023-11-05
### Breaking
- `custom/script`:
  - No longer hides the module if the `exec` command failed and did not change the output from the previous run ([`#2636`](https://github.com/polybar/polybar/issues/2636)). Somewhat similar original behaviour can be imitated with `format-fail`, if necessary.
  - If the `exec` command produced no output and exited with a non-zero exit code the module is no longer completely empty, but just has an empty `%output%` token. If you relied on this behavior to hide the module under certain circumstances, make sure the script exits with an exit code of zero. ([`#2857`](https://github.com/polybar/polybar/discussions/2857), [`#2861`](https://github.com/polybar/polybar/pull/2861))

### Build
- Respect `CMAKE_INSTALL_PREFIX` when installing default config ([`#2770`](https://github.com/polybar/polybar/pull/2770), [`#2917`](https://github.com/polybar/polybar/pull/2917))
- Change default `CMAKE_INSTALL_PREFIX` to `/usr`. Installations with default flags will now go into `/usr` instead of `/usr/local` ([`#2917`](https://github.com/polybar/polybar/pull/2917))
- Bump C++ version to C++17 ([`#2847`](https://github.com/polybar/polybar/pull/2847))

### Deprecated
- `custom/text`: The `content` setting and all its properties are deprecated in favor of `format` with the same functionality. ([`#2676`](https://github.com/polybar/polybar/pull/2676))
- tray: All tray-related settings in the bar section are deprecated. They are replaced by the new tray module ([`#3002`](https://github.com/polybar/polybar/pull/3002))
  - `tray-position`, `tray-detached`, `tray-maxsize`, `tray-scale`, `tray-transparent`, `tray-background`, `tray-foreground`, `tray-padding`, `tray-offset-x`, `tray-offset-y`

### Added
- A tray module with type `internal/tray` for positioning the tray like a module ([`#2689`](https://github.com/polybar/polybar/issues/2689))
- `internal/temperature`: `%temperature-k%` token displays the temperature in Kelvin ([`#2774`](https://github.com/polybar/polybar/discussions/2774), [`#2784`](https://github.com/polybar/polybar/pull/2784))
- `internal/pulseaudio`: `reverse-scroll` option ([`#2664`](https://github.com/polybar/polybar/pull/2664))
- `custom/script`: Repeat interval for script failure (`interval-fail`) and `exec-if` (`interval-if`) ([`#943`](https://github.com/polybar/polybar/issues/943), [`#2606`](https://github.com/polybar/polybar/issues/2606), [`#2630`](https://github.com/polybar/polybar/pull/2630))
- `custom/ipc`:
  - Added support for `<label>` in `format` ([`#2841`](https://github.com/polybar/polybar/pull/2841)) by [@madhavpcm](https://github.com/madhavpcm).
  - Added support for `format-i` for each defined `hook-i` ([`#2775`](https://github.com/polybar/polybar/issues/2775), [`#2810`](https://github.com/polybar/polybar/pull/2810)) by [@madhavpcm](https://github.com/madhavpcm).
- `custom/text`: Loads the `format` setting, which supports the `<label>` tag, if the deprecated `content` is not defined ([`#1331`](https://github.com/polybar/polybar/issues/1331), [`#2673`](https://github.com/polybar/polybar/pull/2673), [`#2676`](https://github.com/polybar/polybar/pull/2676))
- `internal/backlight`:
  - `scroll-interval` option ([`#2696`](https://github.com/polybar/polybar/issues/2696), [`#2700`](https://github.com/polybar/polybar/pull/2700))
  - `poll-interval` setting controls how often the module is updated (in case it does not happen when the brightness changes) ([`#2835`](https://github.com/polybar/polybar/issues/2835), [`#3028`](https://github.com/polybar/polybar/pull/3028))
- `internal/temperature`: Added `zone-type` setting ([`#2572`](https://github.com/polybar/polybar/issues/2572), [`#2752`](https://github.com/polybar/polybar/pull/2752)) by [@xphoniex](https://github.com/xphoniex)
- `internal/xwindow`: `%class%` and `%instance%` tokens, which show the contents of the `WM_CLASS` property of the active window ([`#2830`](https://github.com/polybar/polybar/pull/2830))
- Added `enable-struts` option in bar section to enable/disable struts ([`#2769`](https://github.com/polybar/polybar/issues/2769), [`#2844`](https://github.com/polybar/polybar/pull/2844)) by [@VanillaViking](https://github.com/VanillaViking).
- `wm-restack`:
  - `bottom`: lowers polybar to the bottom of the window stack (same as the previous behavior of `generic`) ([`#2961`](https://github.com/polybar/polybar/pull/2961))
  - `ewmh`: Tries to use the `_NET_SUPPORTING_WM_CHECK` hint to position the bar ([`#2961`](https://github.com/polybar/polybar/pull/2961))
- `internal/xworkspaces`: `group-by-monitor` setting to decide whether `_NET_DESKTOP_VIEWPORT` should be used to group workspaces by monitor; ([`#2603`](https://github.com/polybar/polybar/issues/2603), [`#2926`](https://github.com/polybar/polybar/pull/2926)) by [@slotThe](https://github.com/slotThe/).

### Changed
- `custom/script`:
  - No longer produces a completely empty module if the `exec` command failed. It only produces an empty module if the script had a zero exit code. ([`#2857`](https://github.com/polybar/polybar/discussions/2857), [`#2861`](https://github.com/polybar/polybar/pull/2861))
  - Bumped the script polling interval (not related to the `interval` setting) to decrease wakeups. Polybar may take slightly longer to shut down. [`#2879`](https://github.com/polybar/polybar/pull/2879)
- `internal/fs`: Use `/` as a fallback if no mountpoints are specified ([`#2572`](https://github.com/polybar/polybar/issues/2572), [`#2705`](https://github.com/polybar/polybar/pull/2705))
- `internal/backlight`:
  - Detect backlight if none specified ([`#2572`](https://github.com/polybar/polybar/issues/2572), [`#2728`](https://github.com/polybar/polybar/pull/2728))
  - `use-actual-brightness` now always defaults to `true` (even for `amdgpu` backlights) ([`#2835`](https://github.com/polybar/polybar/issues/2835), [`2839`](https://github.com/polybar/polybar/pull/2839))
- Providing a negative min-width to a token adds right-padding ([`#2789`](https://github.com/polybar/polybar/issues/2789), [`#2801`](https://github.com/polybar/polybar/pull/2801)) by [@VanillaViking](https://github.com/VanillaViking).
- Changed fuzzy match option on i3 and bspwm modules to find longest match instead of the first match ([`#2831`](https://github.com/polybar/polybar/pull/2831), [`#2829`](https://github.com/polybar/polybar/issues/2829)) by [@Ron0Studios](https://github.com/ron0studios/).
- `wm-restack`
  - `generic`: Is now a best effort combination of other restacking strategies. First tries `ewmh` and then the `bottom` strategy ([`#2961`](https://github.com/polybar/polybar/pull/2961))
  - `bspwm`: Will restack above the topmost bspwm root window instead of the root window associated with the monitor polybar is on ([`#3019`](https://github.com/polybar/polybar/pull/3019))

### Fixed
- Waiting for double click interval on modules that don't have a double click action ([`#2663`](https://github.com/polybar/polybar/issues/2663), [`#2695`](https://github.com/polybar/polybar/pull/2695))
- renderer:
  - Small gaps when rendering emojis ([`#2785`](https://github.com/polybar/polybar/issues/2785), [`#2802`](https://github.com/polybar/polybar/pull/2802))
  - Crash when using pseudo-transparency with certain wallpapers ([`#2798`](https://github.com/polybar/polybar/issues/2798), [`#2813`](https://github.com/polybar/polybar/pull/2813))
  - Crash when invalid UTF-8 text is encountered ([`#2091`](https://github.com/polybar/polybar/issues/2091), [`#2958`](https://github.com/polybar/polybar/pull/2958))
- config:
  - Error reporting for deprecated config values ([`#2724`](https://github.com/polybar/polybar/issues/2724))
  - Also monitor include-files for changes when --reload is set ([`#675`](https://github.com/polybar/polybar/issues/675), [`#2759`](https://github.com/polybar/polybar/pull/2759))
- `internal/xwindow`: module does not crash when a tag is not provided in format ([`#2826`](https://github.com/polybar/polybar/issues/2826), [`#2833`](https://github.com/polybar/polybar/pull/2833)) by [@VanillaViking](https://github.com/VanillaViking)
- `internal/i3`: module errors when i3 has negative gaps ([`#2888`](https://github.com/polybar/polybar/issues/2888), [`#2889`](https://github.com/polybar/polybar/pull/2889))
- `internal/backlight`: Fix module being one step behind every update ([`#2835`](https://github.com/polybar/polybar/issues/2835), [`#3028`](https://github.com/polybar/polybar/pull/3028))
- `wm-restack = bspwm`: bar may become unclickable if there are overlapping monitors ([`#2873`](https://github.com/polybar/polybar/issues/2873), [`#2961`](https://github.com/polybar/polybar/pull/2961))

## [3.6.3] - 2022-05-04
### Fixed
- `custom/script`: Output clearing when `exec-if` fails ([`#2674`](https://github.com/polybar/polybar/issues/2674))
- `internal/battery`: `poll-interval` not working ([`#2649`](https://github.com/polybar/polybar/issues/2649), [`#2677`](https://github.com/polybar/polybar/pull/2677))
- ipc: Polybar failing to open IPC channel after another user already ran polybar, if `XDG_RUNTIME_DIR` is not set ([`#2683`](https://github.com/polybar/polybar/issues/2683), [`#2684`](https://github.com/polybar/polybar/pull/2684))
- No overlines/underlines being drawn when using offsets ([`#2685`](https://github.com/polybar/polybar/pull/2685))
- Update struts (`_NET_WM_STRUT_PARTIAL`) when hiding the bar ([`#2702`](https://github.com/polybar/polybar/pull/2702))
- `internal/pulseaudio`: Hanging during startup ([`#2707`](https://github.com/polybar/polybar/issues/2707), [`#2709`](https://github.com/polybar/polybar/pull/2709))
- `internal/xworkspaces`: Updates of `_NET_DESKTOP_VIEWPORT` being ignored ([`#2693`](https://github.com/polybar/polybar/issues/2693), [`#2698`](https://github.com/polybar/polybar/pull/2698))

## [3.6.2] - 2022-04-03
### Fixed
- `format-offset` being ignored ([`#2643`](https://github.com/polybar/polybar/pull/2643))
- Negative struts (`margin-bottom`, `margin-top`) being ignored ([`#2642`](https://github.com/polybar/polybar/issues/2642), [`#2644`](https://github.com/polybar/polybar/pull/2644))
- Positioning in awesomeWM ([`#2651`](https://github.com/polybar/polybar/pull/2651))
- `internal/xworkspaces`: The module sometimes crashed polybar when windows were closed. ([`#2655`](https://github.com/polybar/polybar/pull/2655))
- Mouseover error when only one cursor is defined ([`#2656`](https://github.com/polybar/polybar/pull/2656))
- `custom/script`: Timing inconsistencies ([`#2650`](https://github.com/polybar/polybar/issues/2650), first described at [`#2630`](https://github.com/polybar/polybar/pull/2630))

## [3.6.1] - 2022-03-05
### Build
- Fixed compiler warning in Clang 13 ([`#2613`](https://github.com/polybar/polybar/pull/2613))
- Fixed compiler error in GCC 12 ([`#2616`](https://github.com/polybar/polybar/pull/2616), [`#2614`](https://github.com/polybar/polybar/issues/2614))
- Fixed installation of docs when some are not generated (man, html...) ([`#2612`](https://github.com/polybar/polybar/pull/2612))
- Fix `LDFLAGS` not being respected ([`#2619`](https://github.com/polybar/polybar/pull/2619))

### Fixed
- `tray-offset-x`, `tray-offset-y`, `offset-x`, and `offset-y` were mistakenly capped below at 0 ([`#2620`](https://github.com/polybar/polybar/pull/2620))
- `custom/script`: Polybar shutdown being stalled by hanging script ([`#2621`](https://github.com/polybar/polybar/pull/2621))
- `polybar-msg`: Wrong hint when using deprecated `hook` ([`#2624`](https://github.com/polybar/polybar/pull/2624))

## [3.6.0] - 2022-03-01
### Breaking
- We added the backslash escape character (\\) for configuration values. This means that the literal backslash character now has special meaning in configuration files, therefore if you want to use it in a value as a literal backslash, you need to escape it with the backslash escape character. The parser logs an error if any unescaped backslashes are found in a value. This affects you only if you are using two consecutive backslashes in a config value, which will now be interpreted as a single literal backslash. ([`#2354`](https://github.com/polybar/polybar/issues/2354))
- We rewrote our formatting tag parser. This shouldn't break anything, if you experience any problems, please let us know. The new parser now gives errors for certain invalid tags where the old parser would just silently ignore them. Adding extra text to the end of a valid tag now produces an error. For example, tags like `%{T-a}`, `%{T2abc}`, `%{rfoo}`, and others will now start producing errors. This does not affect you unless you are producing your own invalid formatting tags (for example in a script).
- For security reasons, the named pipe at `/tmp/polybar_mqueue.<PID>` had its permission bits changed from `666` to `600` to prevent sending ipc messages to polybar processes running under a different user.
- Also for security reasons, the `polybar-msg` command will now only send messages to polybar processes running under the same user. See the [IPC documentation](https://polybar.readthedocs.io/user/ipc.html) for what exactly this means.

### Build
- New dependency: [libuv](https://github.com/libuv/libuv). At least version 1.3 is required.
- Bump the minimum cmake version to 3.5
- The `BUILD_IPC_MSG` option has been renamed to `BUILD_POLYBAR_MSG`
- Building the documentation is now enabled by default and not just when `sphinx-build` is found.
- Users can control exactly which targets should be available with the following cmake options (together with their default value):
  - `BUILD_POLYBAR=ON` - Builds the `polybar` executable
  - `BUILD_POLYBAR_MSG=ON` - Builds the `polybar-msg` executable
  - `BUILD_TESTS=OFF` - Builds the test suite
  - `BUILD_DOC=ON` - Builds the documentation
  - `BUILD_DOC_HTML=BUILD_DOC` - Builds the html documentation (depends on `BUILD_DOC`)
  - `BUILD_DOC_MAN=BUILD_DOC` - Builds the manpages (depends on `BUILD_DOC`)
  - `BUILD_CONFIG=ON` - Generates the default config
  - `BUILD_SHELL=ON` - Generates shell completion files
  - `DISABLE_ALL=OFF` - Disables all above targets by default. Individual targets can still be enabled explicitly.
- The documentation can no longer be built by directly configuring the `doc` directory.
- The `POLYBAR_FLAGS` cmake variable can be used to pass extra C++ compiler flags.
- The sample config file has been removed.
- Polybar now ships a default config that is installed to `/etc/polybar/config.ini`, it lives in `doc/config.ini`. It will also be placed in the `examples` directory in the documentation folder. ([`#2405`](https://github.com/polybar/polybar/issues/2405))
- The `userconfig` target has been removed, you can no longer use `make userconfig`. As an alternative, you can copy the default config from `/etc/polybar/config.ini`.
- The `DEBUG_SHADED` cmake variable and its associated functionality has been removed.

### Deprecated
- `[settings]`: `throttle-output` and `throttle-output-for` have been removed. The new event loop already does a similar thing where it coalesces update triggers if they happen directly after one another, leading to only a single bar update.
- When not specifying the config file with `--config`, naming your config file `config` is deprecated. Rename your config file to `config.ini`.
- Directly writing ipc messages to `/tmp/polybar_mqueue.<PID>` is deprecated, users should always use `polybar-msg`. As a consequence the message format used for IPC is deprecated as well.
- `polybar-msg hook` is deprecated in favor of using the hook action. `polybar-msg` will tell you the correct command to use.

### Added
- Support `px` and `pt` units everyhwere where before only a number of spaces or pixels could be specified. ([`#2578`](https://github.com/polybar/polybar/pull/2578), [`#1651`](https://github.com/polybar/polybar/issues/1651), [`#951`](https://github.com/polybar/polybar/issues/951))
- `internal/alsa`: Right and middle click settings. ([`#2566`](https://github.com/polybar/polybar/issues/2566), [`#2573`](https://github.com/polybar/polybar/pull/2573))
- `internal/network`:
  - New token `%mac%` shows MAC address of selected interface ([`#2568`](https://github.com/polybar/polybar/issues/2568), [`#2569`](https://github.com/polybar/polybar/pull/2569))
  - New token `%netspeed%` that provides the total speed of the internet (up + down speed) ([`#2590`](https://github.com/polybar/polybar/pull/2590), [`#1083`](https://github.com/polybar/polybar/issues/1083))
  - `speed-unit = B/s` can be used to customize how network speeds are displayed. ([`#2068`](https://github.com/polybar/polybar/pull/2068))
  - `interface-type` may be used in place of `interface` to automatically select a network interface ([`#2025`](https://github.com/polybar/polybar/pull/2025), [`#339`](https://github.com/polybar/polybar/issues/339))
- Polybar can now read config files from stdin: `polybar -c /dev/stdin`. ([`#2545`](https://github.com/polybar/polybar/pull/2545))
- `custom/script`:
  - Setting environment variables using `env-*` config option. ([`#2090`](https://github.com/polybar/polybar/issues/2090), [`#2512`](https://github.com/polybar/polybar/pull/2512))
  - Add formatting for script failure (`format-fail`, `label-fail`) ([`#2588`](https://github.com/polybar/polybar/issues/2588), [`#2596`](https://github.com/polybar/polybar/pull/2596))
- Support for ramp weights. ([`#1750`](https://github.com/polybar/polybar/issues/1750), [`#2505`](https://github.com/polybar/polybar/pull/2505))
- `internal/memory`: New tokens `%used%`, `%free%`, `%total%`, `%swap_total%`, `%swap_free%`, and `%swap_used%` that automatically switch between MiB and GiB when below or above 1GiB. ([`#2472`](https://github.com/polybar/polybar/issues/2472), [`#2488`](https://github.com/polybar/polybar/pull/2488))
- `internal/i3`: `show-urgent` option to always show urgent windows when `pin-workspace` is active ([`#2374`](https://github.com/polybar/polybar/issues/2374), [`#2378`](https://github.com/polybar/polybar/pull/2378))
- `internal/xworkspaces`:
  - `reverse-scroll` can be used to reverse the scroll direction when cycling through desktops. ([`#2365`](https://github.com/polybar/polybar/pull/2365))
  - `%nwin%` can be used to display the number of open windows per workspace ([`#604`](https://github.com/polybar/polybar/issues/604), [`#2329`](https://github.com/polybar/polybar/pull/2329))
- Initial support for the backslash escape character (\\) in configs. ([`#2354`](https://github.com/polybar/polybar/issues/2354), [`#2361`](https://github.com/polybar/polybar/pull/2361))
- Warn states for the cpu, memory, fs, and battery modules. ([`#570`](https://github.com/polybar/polybar/issues/570), [`#956`](https://github.com/polybar/polybar/issues/956), [`#1871`](https://github.com/polybar/polybar/issues/1871), [`#2141`](https://github.com/polybar/polybar/issues/2141), [`#2199`](https://github.com/polybar/polybar/pull/2199))
  - `internal/battery`: `format-low`, `label-low`, `animation-low`, `low-at = 10`.
  - `internal/cpu`: `format-warn`, `label-warn`, `warn-percentage = 80`
  - `internal/fs`: `format-warn`, `label-warn`, `warn-percentage = 90`
  - `internal/memory`: `format-warn`, `label-warn`, `warn-percentage = 90`
- `radius` now affects the bar border as well ([`#1566`](https://github.com/polybar/polybar/issues/1566), [`#2359`](https://github.com/polybar/polybar/pull/2359))
- Per-corner radius with `radius-{bottom,top}-{left,right}` ([`#2294`](https://github.com/polybar/polybar/issues/2294), [`#2297`](https://github.com/polybar/polybar/pull/2297))
- `internal/xkeyboard`:
  - `%variant%` token to display the keyboard layout variant ([`#316`](https://github.com/polybar/polybar/issues/316), [`#2163`](https://github.com/polybar/polybar/pull/2163))
  - Allow matching of variants in `layout-icon` ([`#2414`](https://github.com/polybar/polybar/issues/2414), [`#2521`](https://github.com/polybar/polybar/pull/2521))
- Config option to hide a certain module (`hidden = false`) ([`#2108`](https://github.com/polybar/polybar/issues/2108), [`#2342`](https://github.com/polybar/polybar/pull/2342))
- Actions to control visibility of modules (`module_toggle`, `module_show`, and `module_hide`) ([`#2108`](https://github.com/polybar/polybar/issues/2108), [`#2426`](https://github.com/polybar/polybar/pull/2426))
- `internal/backlight`: `use-actual-brightness` option to use the `actual_brightness` file to get the brightness ([`#2380`](https://github.com/polybar/polybar/pull/2380))
- `wm-restack = generic` option that lowers polybar to the bottom of the window stack. Fixes the issue where the bar is being drawn on top of fullscreen windows in xmonad. ([`#2205`](https://github.com/polybar/polybar/issues/2205), [`#2404`](https://github.com/polybar/polybar/pull/2404))
- `internal/bspwm`: `occupied-scroll = true` option allows scrolling through occupied desktops only. ([`#2427`](https://github.com/polybar/polybar/issues/2427), [`#2428`](https://github.com/polybar/polybar/pull/2428))
- `custom/ipc`:
  - `send` action to send arbitrary strings to be displayed in the module. ([`#2455`](https://github.com/polybar/polybar/issues/2455), [`#2463`](https://github.com/polybar/polybar/pull/2463))
  - `hook`, `next`, `prev`, `reset` actions to control the module through actions instead of the deprecated hook messages ([`#2464`](https://github.com/polybar/polybar/issues/2464), [`#2528`](https://github.com/polybar/polybar/pull/2528))
- Added `double-click-interval` setting to the bar section to control the time interval in which a double-click is recognized. Defaults to 400 (ms) ([`#1441`](https://github.com/polybar/polybar/issues/1441), [`#2510`](https://github.com/polybar/polybar/pull/2510))
- Added a new `tray-foreground` setting to give hints to tray icons about what color they should be. ([`#2235`](https://github.com/polybar/polybar/issues/2235), [`#2552`](https://github.com/polybar/polybar/pull/2552))
- `polybar-msg`:
  - For module actions, you can now also specify the module name, action name, and optional data as separate arguments. ([`#2539`](https://github.com/polybar/polybar/pull/2539))
  - Added man page: `man 1 polybar-msg` ([`#2539`](https://github.com/polybar/polybar/pull/2539))

### Changed
- Polybar now also reads `config.ini` when searching for config files. ([`#2323`](https://github.com/polybar/polybar/issues/2323), [`#2324`](https://github.com/polybar/polybar/pull/2324))
- Polybar additionally searches in `XDG_CONFIG_DIRS/polybar/config.ini` (or `/etc/xdg/polybar/config.ini` if it is not set) and `/etc/polybar/config.ini` for config files. ([`#2016`](https://github.com/polybar/polybar/issues/2016), [`#2511`](https://github.com/polybar/polybar/pull/2511))
- We rewrote polybar's main event loop. This shouldn't change any behavior for the user, but be on the lookout for X events, click events, or ipc messages not arriving and the bar not shutting down/restarting properly and let us know if you find any issues. ([`#2384`](https://github.com/polybar/polybar/pull/2384))
- Slight changes to the value ranges the different ramp levels are responsible for in the cpu, memory, fs, and battery modules. The first level is used for everything at and below the start of the value range and the last level for everything at and above the end of the value range. The other levels are evenly distributed over the value range as before. The value range is bounded by the new warning thresholds. ([`#2199`](https://github.com/polybar/polybar/pull/2199))
- `custom/script`: `interval` now defaults to 0 if `tail = true` as per the documentation. ([`#2240`](https://github.com/polybar/polybar/pull/2240))
- `internal/network`: Increased precision for upload and download speeds: 0 decimal places for KB/s (as before), 1 for MB/s and 2 for GB/s. ([`#2054`](https://github.com/polybar/polybar/pull/2054))
- Clicks arriving in close succession, no longer get dropped. Before polybar would drop any click that arrived within 5ms of the previous one. ([`#2510`](https://github.com/polybar/polybar/pull/2510))
- Increased the double click interval from 150ms to 400ms. ([`#2510`](https://github.com/polybar/polybar/pull/2510))
- Stop ignoring actions if they arrive while the previous one hasn't been processed yet. ([`#2469`](https://github.com/polybar/polybar/issues/2469), [`#2517`](https://github.com/polybar/polybar/pull/2517))
- Polybar can now be run without passing the bar name as argument given that the configuration file only defines one bar ([`#2525`](https://github.com/polybar/polybar/issues/2525), [`#2526`](https://github.com/polybar/polybar/pull/2526))
- `include-directory` and `include-file` now support relative paths. The paths are relative to the folder of the file where those directives appear. ([`#2523`](https://github.com/polybar/polybar/issues/2523), [`#2535`](https://github.com/polybar/polybar/issues/2535))
- `custom/ipc`: Empty output strings are no longer formatted. This prevents extraneous spaces and separators from appearing in the bar when the output of an ipc module is empty. ([`#2549`](https://github.com/polybar/polybar/pull/2549))

### Fixed
- Broken positioning in Openbox when the bar is hidden and shown again ([`#2021`](https://github.com/polybar/polybar/issues/2021), [`#2600`](https://github.com/polybar/polybar/pull/2600))
- Handling of action blocks that contain negative offsets ([`#1814`](https://github.com/polybar/polybar/issues/1814), [`#2601`](https://github.com/polybar/polybar/pull/2601))
- `polybar -m` used to show both physical outputs and RandR monitors, even if the outputs were covered by monitors. ([`#2481`](https://github.com/polybar/polybar/issues/2481), [`#2485`](https://github.com/polybar/polybar/pull/2485))
- Parser error if click command contained `}` ([`#2040`](https://github.com/polybar/polybar/issues/2040), [`#2303`](https://github.com/polybar/polybar/pull/2303))
- Some modules stop updating when system time moves backwards. ([`#857`](https://github.com/polybar/polybar/issues/857), [`#1932`](https://github.com/polybar/polybar/issues/1932), [`#2559`](https://github.com/polybar/polybar/pull/2559))
- `custom/script`: Concurrency issues with fast-updating tailed scripts. ([`#1978`](https://github.com/polybar/polybar/issues/1978), [`#2518`](https://github.com/polybar/polybar/pull/2518))
- `internal/alsa`: Slight imprecision when calculating percentages. This caused the volume reported to be off by one. ([`#2399`](https://github.com/polybar/polybar/issues/2399), [`#2401`](https://github.com/polybar/polybar/pull/2401))
- `internal/backlight`: With amdgpu backlights, the brightness indicator was slightly behind. ([`#2367`](https://github.com/polybar/polybar/issues/2367), [`#2380`](https://github.com/polybar/polybar/pull/2380))
- `internal/bspwm`: Warning message regarding T@ ([`#2371`](https://github.com/polybar/polybar/issues/2371), [`#2439`](https://github.com/polybar/polybar/pull/2439))
- `internal/xkeyboard`: Trailing space after the layout label when indicators are empty and made sure right amount of spacing is added between the indicator labels ([`#2292`](https://github.com/polybar/polybar/issues/2292), [`#2306`](https://github.com/polybar/polybar/pull/2306))
- `internal/xworkspaces`:
  - Broken scroll-wrapping and order of workspaces when scrolling ([`#2491`](https://github.com/polybar/polybar/issues/2491), [`#2492`](https://github.com/polybar/polybar/pull/2492))
  - Module would error if WM was not full started up. ([`#1915`](https://github.com/polybar/polybar/issues/1915), [`#2429`](https://github.com/polybar/polybar/pull/2429))
  - Make the urgent hint persistent ([`#1081`](https://github.com/polybar/polybar/issues/1081), [`#2340`](https://github.com/polybar/polybar/pull/2340))
  - Crash when the WM sets -1 for `_NET_WM_DESKTOP` ([`#2352`](https://github.com/polybar/polybar/issues/2352), [`#2353`](https://github.com/polybar/polybar/issues/2353))
- `internal/network`: The module now properly supports 'altnames' for interfaces. ([`#2540`](https://github.com/polybar/polybar/pull/2540))
- `internal/battery`: More accurate battery state ([`#2563`](https://github.com/polybar/polybar/issues/2563), [`#2556`](https://github.com/polybar/polybar/pull/2556))
- Offset tag does not respect current background color ([`#2578`](https://github.com/polybar/polybar/pull/2578), [`#1700`](https://github.com/polybar/polybar/issues/1700))
- Crash when negative margin or padding was specified ([`#2578`](https://github.com/polybar/polybar/pull/2578), [`#1265`](https://github.com/polybar/polybar/issues/1265))

## [3.5.7] - 2021-09-21
### Fixed
- The tray mistakenly removed tray icons that did not support XEMBED
  ([`#2479`](https://github.com/polybar/polybar/issues/2479),
  [`#2442`](https://github.com/polybar/polybar/issues/2442))
- `custom/ipc`: Only the first appearance of the `%pid%` token was replaced
  ([`#2500`](https://github.com/polybar/polybar/issues/2500))

## [3.5.6] - 2021-05-24
### Build
- Support building documentation on sphinx 4.0 ([`#2424`](https://github.com/polybar/polybar/issues/2424))
### Fixed
- Tray icons sometimes appears outside of bar ([`#2430`](https://github.com/polybar/polybar/issues/2430), [`#1679`](https://github.com/polybar/polybar/issues/1679))
- Crash in the i3 module ([`#2416`](https://github.com/polybar/polybar/issues/2416))

## [3.5.5] - 2021-03-01
### Build
- Support older python sphinx versions again ([`#2356`](https://github.com/polybar/polybar/issues/2356))

## [3.5.4] - 2021-01-07
### Fixed
- Wrong text displayed if module text ends with `}` ([`#2331`](https://github.com/polybar/polybar/issues/2331))

## [3.5.3] - 2020-12-23
### Build
- Don't use `git` when building documentation ([`#2309`](https://github.com/polybar/polybar/issues/2309))
### Fixed
- Empty color values are no longer treated as invalid and no longer produce an error.

[Unreleased]: https://github.com/polybar/polybar/compare/3.7.2...HEAD
[3.7.2]: https://github.com/polybar/polybar/releases/tag/3.7.2
[3.7.1]: https://github.com/polybar/polybar/releases/tag/3.7.1
[3.7.0]: https://github.com/polybar/polybar/releases/tag/3.7.0
[3.6.3]: https://github.com/polybar/polybar/releases/tag/3.6.3
[3.6.2]: https://github.com/polybar/polybar/releases/tag/3.6.2
[3.6.1]: https://github.com/polybar/polybar/releases/tag/3.6.1
[3.6.0]: https://github.com/polybar/polybar/releases/tag/3.6.0
[3.5.7]: https://github.com/polybar/polybar/releases/tag/3.5.7
[3.5.6]: https://github.com/polybar/polybar/releases/tag/3.5.6
[3.5.5]: https://github.com/polybar/polybar/releases/tag/3.5.5
[3.5.4]: https://github.com/polybar/polybar/releases/tag/3.5.4
[3.5.3]: https://github.com/polybar/polybar/releases/tag/3.5.3
