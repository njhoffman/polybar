#include "tags/shrink.hpp"

#include "common/test.hpp"

using namespace polybar;
using namespace tags;

// ten characters of 10 px
static const std::vector<double> EDGES{10, 20, 30, 40, 50, 60, 70, 80, 90, 100};

static void expect_window(const shrink_window& w, double from, double to, double lead, double tail) {
  EXPECT_DOUBLE_EQ(from, w.from);
  EXPECT_DOUBLE_EQ(to, w.to);
  EXPECT_DOUBLE_EQ(lead, w.lead);
  EXPECT_DOUBLE_EQ(tail, w.tail);
}

TEST(ShrinkTest, fits) {
  expect_window(fit_shrink_window(100, 100, 8, -1, EDGES), 0, 100, 0, 0);
  expect_window(fit_shrink_window(100, 150, 8, 90, EDGES), 0, 100, 0, 0);
  expect_window(fit_shrink_window(0, 0, 8, -1, {}), 0, 0, 0, 0);
}

TEST(ShrinkTest, cutsTheEndAtACharacter) {
  // 58 - 8 px for the ellipsis: five characters; 57 leaves room for four
  expect_window(fit_shrink_window(100, 58, 8, -1, EDGES), 0, 50, 0, 8);
  expect_window(fit_shrink_window(100, 57, 8, -1, EDGES), 0, 40, 0, 8);
}

TEST(ShrinkTest, noRoom) {
  expect_window(fit_shrink_window(100, 7, 8, -1, EDGES), 0, 0, 0, 0);
  expect_window(fit_shrink_window(100, 0, 8, 50, EDGES), 0, 0, 0, 0);
  // the ellipsis alone
  expect_window(fit_shrink_window(100, 8, 8, -1, EDGES), 0, 0, 0, 8);
}

TEST(ShrinkTest, keepsAPointInView) {
  // early: as without one
  expect_window(fit_shrink_window(100, 60, 8, 30, EDGES), 0, 50, 0, 8);
  // in the middle: cut at both ends
  auto middle = fit_shrink_window(100, 60, 5, 60, EDGES);
  expect_window(middle, 30, 70, 5, 5);
  // at the end: the start is cut
  expect_window(fit_shrink_window(100, 60, 8, 100, EDGES), 50, 100, 8, 0);
}

TEST(ShrinkTest, neverWiderThanAsked) {
  for (double width = 0; width <= 110; width += 1) {
    for (double keep = -1; keep <= 100; keep += 1) {
      auto w = fit_shrink_window(100, width, 8, keep, EDGES);
      EXPECT_LE(w.width(), width < 100 ? width : 100);
      EXPECT_LE(w.from, w.to);
      // room for the ellipsis and a character after the point
      if (keep >= 0 && width >= 60) {
        EXPECT_LE(w.from, keep);
        EXPECT_GE(w.to, keep);
      }
    }
  }
}

TEST(ShrinkTest, noEdges) {
  expect_window(fit_shrink_window(100, 50, 8, -1, {}), 0, 0, 0, 8);
}

TEST(ShrinkTest, map) {
  shrink_window w{20, 50, 8, 8};
  EXPECT_DOUBLE_EQ(46, w.width());
  EXPECT_DOUBLE_EQ(0, w.map(5));
  EXPECT_DOUBLE_EQ(0, w.map(20));
  EXPECT_DOUBLE_EQ(18, w.map(30));
  EXPECT_DOUBLE_EQ(46, w.map(50));
  EXPECT_DOUBLE_EQ(46, w.map(90));
}
