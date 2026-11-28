// Config parsing: startup cost, and the cost of every reload.
#include "components/config_parser.hpp"

#include <benchmark/benchmark.h>

#include "components/logger.hpp"

using namespace polybar;

namespace {
  void BM_config_parse_sample(benchmark::State& state) {
    const logger log(loglevel::NONE);
    for (auto _ : state) {
      config_parser parser(log, string{BENCH_DATA_DIR "/doc/config.ini"});
      benchmark::DoNotOptimize(parser.parse("example"));
    }
  }
}  // namespace

BENCHMARK(BM_config_parse_sample);
