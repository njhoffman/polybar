#include "drawtypes/graph.hpp"

#include "common/test.hpp"
#include "components/logger.hpp"

using namespace polybar;
using namespace polybar::drawtypes;

namespace {
  ramp_t levels() {
    auto r = std::make_shared<ramp>();
    r->add(std::make_shared<label>("low"));
    r->add(std::make_shared<label>("mid"));
    r->add(std::make_shared<label>("high"));
    return r;
  }

  vector<string> texts(const graph& g) {
    vector<string> out;
    for (const auto& l : g.labels()) {
      out.push_back(l ? l->get() : "<none>");
    }
    return out;
  }
} // namespace

TEST(Graph, keepsTheLastSamplesOldestFirst) {
  graph g{levels(), nullptr, 3, ZERO_SPACE};
  for (float v : {10.0f, 50.0f, 90.0f, 20.0f}) {
    g.push(v);
  }
  EXPECT_EQ((vector<float>{50.0f, 90.0f, 20.0f}), g.samples());
  EXPECT_EQ((vector<string>{"mid", "high", "low"}), texts(g));
}

TEST(Graph, emptySlotsBeforeTheFirstSamples) {
  graph none{levels(), nullptr, 3, ZERO_SPACE};
  none.push(100.0f);
  EXPECT_EQ((vector<string>{"<none>", "<none>", "high"}), texts(none));

  graph empty{levels(), std::make_shared<label>("_"), 3, ZERO_SPACE};
  EXPECT_EQ((vector<string>{"_", "_", "_"}), texts(empty));
}

TEST(Graph, clampsSamplesAndHistory) {
  graph g{levels(), nullptr, 0, ZERO_SPACE};
  EXPECT_EQ(1, g.history());
  g.push(-5.0f);
  g.push(250.0f);
  EXPECT_EQ((vector<float>{100.0f}), g.samples());
}

TEST(Graph, loadFromConfig) {
  const logger l = logger(loglevel::NONE);
  config conf{l, "/dev/zero", "top"};
  conf.set_sections({
      {"bar/top", {}},
      {"module/cpu",
          {{"graph-load-0", "a"}, {"graph-load-1", "b"}, {"graph-load-1-foreground", "#ff0000"},
              {"graph-load-history", "4"}, {"graph-load-empty", "."}, {"graph-load-spacing", "1"}}},
      {"module/bare", {{"graph-load-0", "a"}}},
      {"module/none", {}},
  });
  auto g = load_graph(conf, "module/cpu", "<graph-load>");
  EXPECT_EQ(4, g->history());
  EXPECT_TRUE(g->spacing());
  g->push(99.0f);
  auto labels = g->labels();
  ASSERT_EQ(4, labels.size());
  EXPECT_EQ(".", labels[0]->get());
  EXPECT_EQ("b", labels[3]->get());
  EXPECT_TRUE(labels[3]->m_foreground.has_color());

  auto bare = load_graph(conf, "module/bare", "graph-load");
  EXPECT_EQ(8, bare->history());
  EXPECT_FALSE(bare->labels()[0]);

  EXPECT_ANY_THROW(load_graph(conf, "module/none", "graph-load"));
}
