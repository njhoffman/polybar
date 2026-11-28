// string_util helpers used in module formatting and token replacement.
#include "utils/string.hpp"

#include <benchmark/benchmark.h>

using namespace polybar;

namespace {
  const string LABEL = "%percentage%% of %total% used, %free% free on %mountpoint% (%percentage%%)";

  void BM_replace_all_tokens(benchmark::State& state) {
    for (auto _ : state) {
      string s = string_util::replace_all(LABEL, "%percentage%", "42");
      s = string_util::replace_all(s, "%total%", "931.5 GiB");
      s = string_util::replace_all(s, "%free%", "512.0 GiB");
      s = string_util::replace_all(s, "%mountpoint%", "/home");
      benchmark::DoNotOptimize(s);
    }
  }

  void BM_split(benchmark::State& state) {
    // A /proc/self/mountinfo line, as internal/fs splits it
    const string line = "36 35 98:0 /mnt1 /mnt2 rw,noatime master:1 - ext3 /dev/root rw,errors=continue";
    for (auto _ : state) {
      benchmark::DoNotOptimize(string_util::split(line, ' '));
    }
  }

  void BM_utf8_truncate(benchmark::State& state) {
    const string title = "Ünïcödé window title — with some wide characters 漢字 and more text after it";
    for (auto _ : state) {
      benchmark::DoNotOptimize(string_util::utf8_truncate(string{title}, 30));
    }
  }

  void BM_filesize(benchmark::State& state) {
    unsigned long long kb = 976762584ULL;
    for (auto _ : state) {
      benchmark::DoNotOptimize(string_util::filesize(kb, 2));
    }
  }
}  // namespace

BENCHMARK(BM_replace_all_tokens);
BENCHMARK(BM_split);
BENCHMARK(BM_utf8_truncate);
BENCHMARK(BM_filesize);
