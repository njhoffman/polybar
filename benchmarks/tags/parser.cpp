// Format-tag parsing: runs for every module update, on the whole bar contents.
#include <benchmark/benchmark.h>

#include "tags/parser.hpp"

using namespace polybar;

namespace {
  // One module's worth of typical output: colors, a font, an action, offsets.
  const string MODULE =
      "%{F#ff8800}%{B#202020}%{T2}%{A1:pavucontrol:}%{A4:pamixer -i 5:}%{A5:pamixer -d 5:} 42%"
      "%{A}%{A}%{A}%{T-}%{B-}%{F-}%{O10}%{u#00ff00}%{+u}cpu 7%%{-u}%{O10}";

  string bar_contents(int modules) {
    string s = "%{l}";
    for (int i = 0; i < modules; i++) {
      if (i == modules / 2) {
        s += "%{r}";
      }
      s += MODULE;
    }
    return s;
  }

  void BM_parse_plain_text(benchmark::State& state) {
    const string input(static_cast<size_t>(state.range(0)), 'x');
    for (auto _ : state) {
      tags::parser p;
      p.set(string{input});
      benchmark::DoNotOptimize(p.parse());
    }
    state.SetBytesProcessed(state.iterations() * state.range(0));
  }

  void BM_parse_bar(benchmark::State& state) {
    const string input = bar_contents(static_cast<int>(state.range(0)));
    for (auto _ : state) {
      tags::parser p;
      p.set(string{input});
      benchmark::DoNotOptimize(p.parse());
    }
    state.SetBytesProcessed(state.iterations() * static_cast<int64_t>(input.size()));
  }
}  // namespace

BENCHMARK(BM_parse_plain_text)->Arg(64)->Arg(4096);
BENCHMARK(BM_parse_bar)->Arg(1)->Arg(10)->Arg(40);
