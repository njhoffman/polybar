// Color parsing: every %{F...}/%{B...} tag and every color config value.
#include "utils/color.hpp"

#include <benchmark/benchmark.h>

using namespace polybar;

namespace {
  void BM_rgba_parse(benchmark::State& state) {
    const string hex[] = {"#ff8800", "#80202020", "#0f0", "#c0ffee42"};
    for (auto _ : state) {
      for (const auto& h : hex) {
        benchmark::DoNotOptimize(rgba(h));
      }
    }
  }
}  // namespace

BENCHMARK(BM_rgba_parse);
