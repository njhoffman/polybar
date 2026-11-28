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

  void build_module(benchmark::State& state, bool format_colors) {
    const bar_settings opts = settings();
    const rgba fg("#ff8800"), bg("#202020"), ul("#00ff00");
    builder b{opts};
    if (format_colors) {
      // as module::get_output does for a format with its own colors
      b.set_base_colors(rgba("#101010"), rgba("#eeeeee"), rgba("#0000ff"), rgba{});
    }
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

  void BM_builder_module(benchmark::State& state) {
    build_module(state, false);
  }

  void BM_builder_module_format_colors(benchmark::State& state) {
    build_module(state, true);
  }
}  // namespace

BENCHMARK(BM_builder_module)->Arg(1)->Arg(10)->Arg(40);
BENCHMARK(BM_builder_module_format_colors)->Arg(1)->Arg(10)->Arg(40);
