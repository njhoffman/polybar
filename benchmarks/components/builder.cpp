// builder: assembles each module's format string on every update.
#include "components/builder.hpp"

#include <benchmark/benchmark.h>

using namespace polybar;

namespace {
  bar_settings settings() {
    bar_settings opts{};
    opts.foreground = rgba("#00FF00");
    opts.background = rgba("#FF0000");
    opts.spacing = ZERO_SPACE;
    return opts;
  }

  void BM_builder_module(benchmark::State& state) {
    const bar_settings opts = settings();
    const rgba fg("#ff8800"), bg("#202020"), ul("#00ff00");
    builder b{opts};
    for (auto _ : state) {
      for (int i = 0; i < state.range(0); i++) {
        b.foreground(fg);
        b.background(bg);
        b.font(2);
        b.node(" 42%");
        b.font_close();
        b.background_close();
        b.foreground_close();
        b.underline(ul);
        b.node("cpu 7%");
        b.underline_close();
      }
      benchmark::DoNotOptimize(b.flush());
    }
  }
}  // namespace

BENCHMARK(BM_builder_module)->Arg(1)->Arg(10)->Arg(40);
