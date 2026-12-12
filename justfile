# njhoffman/polybar: build, test, document and install the fork (see CLAUDE.md)

set shell := ["bash", "-euo", "pipefail", "-c"]

jobs := `nproc`

default:
    @just --list

# configure and build the debug tree with unit tests and the x11 checks (build/tests)
build:
    cmake -S . -B build/tests -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTS=ON -DBUILD_X11_TESTS=ON -DBUILD_DOC=OFF >/dev/null
    cmake --build build/tests -j{{ jobs }} --target all_unit_tests polybar polybar-msg

# build the release tree with the microbenchmarks (build/release)
release:
    cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release -DBUILD_BENCHMARKS=ON -DBUILD_DOC=OFF >/dev/null
    cmake --build build/release -j{{ jobs }} --target all_benchmarks polybar polybar-msg

# the unit tests, through test-progress when it is installed (TEST_PROGRESS_MODE=pane shows them live)
test *ARGS: build
    #!/usr/bin/env bash
    set -euo pipefail
    cmd=(ctest --test-dir build/tests -j{{ jobs }} -LE x11 --output-on-failure {{ ARGS }})
    if command -v test-progress >/dev/null 2>&1; then
      exec test-progress run -- "${cmd[@]}"
    fi
    exec "${cmd[@]}"

# the x11 checks on Xvfb (CLAUDE.md lists the ones that need more setup)
test-x11 *ARGS: build
    #!/usr/bin/env bash
    set -euo pipefail
    cmake --build build/tests -j{{ jobs }} --target all_x11_tests
    cmd=(ctest --test-dir build/tests -j{{ jobs }} -L x11 --output-on-failure {{ ARGS }})
    if command -v test-progress >/dev/null 2>&1; then
      exec test-progress run -- "${cmd[@]}"
    fi
    exec "${cmd[@]}"

# clang-format on lines changed since origin/master, clang-tidy on changed .cpp (`all`: every one; or FILE...)
lint *ARGS: build
    common/lint.sh {{ ARGS }}

# the benchmark harness's own tests
test-bench:
    python3 -m unittest bench/test_bench.py

# run the benchmarks against the release build (bench/run.py --help for options)
bench *ARGS: release
    bench/run.py --build build/release {{ ARGS }}

# run a bar from the debug build: `just run top-powerline -l info`
run BAR *ARGS: build
    build/tests/bin/polybar {{ ARGS }} {{ BAR }}

# build the man pages (polybar.1, polybar.5, polybar-msg.1) and show one: `just man polybar-msg.1`
man PAGE="polybar.1":
    cmake -S . -B build/doc -DBUILD_DOC=ON -DBUILD_DOC_HTML=OFF -DBUILD_POLYBAR=OFF -DBUILD_POLYBAR_MSG=OFF -DBUILD_TESTS=OFF >/dev/null
    cmake --build build/doc --target doc_man >/dev/null
    man -l build/doc/doc/man/{{ PAGE }}

# write the completion scripts of BIN's polybar and polybar-msg where zsh, bash and fish look (default: the debug build)
completions BIN="build/tests/bin":
    #!/usr/bin/env bash
    set -euo pipefail
    data=${XDG_DATA_HOME:-$HOME/.local/share}
    fish=${XDG_CONFIG_HOME:-$HOME/.config}/fish
    write() { mkdir -p "${3%/*}"; "{{ BIN }}/$1" --completion "$2" >"$3"; echo "$3"; }
    write polybar zsh "$data/zsh/site-functions/_polybar"
    write polybar-msg zsh "$data/zsh/site-functions/_polybar_msg"
    write polybar bash "$data/bash-completion/completions/polybar"
    write polybar-msg bash "$data/bash-completion/completions/polybar-msg"
    if [[ -d $fish ]]; then
      write polybar fish "$fish/completions/polybar.fish"
      write polybar-msg fish "$fish/completions/polybar-msg.fish"
    fi

# install a release into ~/.local with the provision recipe (default: the newest fork tag, pushed or not)
install REF="":
    #!/usr/bin/env bash
    set -euo pipefail
    ref={{ REF }}
    [[ -n $ref ]] || ref=$(git describe --tags --abbrev=0 --match 'v*-nh.*')
    echo "installing $ref"
    POLYBAR_REF=$ref recipe install polybar -f -y

# the running bars restart on the installed binary, as i3 starts them at login
relaunch:
    i3-msg 'exec --no-startup-id ~/.config/polybar/launch.sh'

# the fork's version: the newest fork tag, and what is installed
version:
    @echo "tag:       $(git describe --tags --abbrev=0 --match 'v*-nh.*')"
    @echo "installed: $(~/.local/bin/polybar --version 2>/dev/null | head -n1 || echo none)"

# commits and fork tags not on origin yet
unpushed:
    #!/usr/bin/env bash
    set -euo pipefail
    echo "commits: $(git rev-list --count '@{u}..HEAD')"
    remote=$(git ls-remote --tags origin | sed -n 's|.*refs/tags/\(v[^^]*-nh\.[0-9]*\)$|\1|p')
    comm -23 <(git tag -l 'v*-nh.*' | sort) <(sort <<<"$remote") | sed 's/^/tag: /'
