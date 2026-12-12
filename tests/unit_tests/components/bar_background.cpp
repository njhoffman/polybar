#include "components/bar_background.hpp"

#include "common/test.hpp"

using namespace polybar;
using bar_background::style;

namespace {
  const rgba red{0xFFFF0000};
  const rgba blue{0xFF0000FF};
  const rgba clear_red{0x00FF0000};
  const style solid{red, {}, false};
  const style gradient{red, {red, blue}, false};
}  // namespace

TEST(BarBackground, parseDirection) {
  EXPECT_EQ(std::optional<bool>{false}, bar_background::parse_direction("vertical"));
  EXPECT_EQ(std::optional<bool>{true}, bar_background::parse_direction("horizontal"));
  EXPECT_EQ(std::nullopt, bar_background::parse_direction("Horizontal"));
  EXPECT_EQ(std::nullopt, bar_background::parse_direction(""));
}

TEST(BarBackground, normalizeTurnsOneStopIntoAColor) {
  auto s = bar_background::normalize(style{rgba{}, {blue}, true});
  EXPECT_EQ(blue, s.color);
  EXPECT_TRUE(s.steps.empty());
  // two stops stay a gradient, none stays the color
  EXPECT_EQ((vector<rgba>{red, blue}), bar_background::normalize(gradient).steps);
  EXPECT_EQ(red, bar_background::normalize(solid).color);
}

TEST(BarBackground, inactiveOneStopIsAColor) {
  auto s = bar_background::inactive(gradient, std::nullopt, {blue}, std::nullopt, 0.5);
  EXPECT_EQ(rgba{0x800000FF}, s.color);
  EXPECT_TRUE(s.steps.empty());
}

TEST(BarBackground, fade) {
  EXPECT_EQ(rgba{0x80FF0000}, bar_background::fade(red, 0.5));
  EXPECT_EQ(rgba{0x40FF0000}, bar_background::fade(rgba{0x80FF0000}, 0.5));
  EXPECT_EQ(clear_red, bar_background::fade(red, 0.0));
  EXPECT_EQ(red, bar_background::fade(red, 1.0));
  // out of range: capped
  EXPECT_EQ(clear_red, bar_background::fade(red, -1.0));
  EXPECT_EQ(red, bar_background::fade(red, 2.0));
  // no color stays none
  EXPECT_FALSE(bar_background::fade(rgba{}, 0.5).has_color());
}

TEST(BarBackground, inactiveKeepsTheActiveBackgroundWhenNothingIsSet) {
  auto s = bar_background::inactive(gradient, std::nullopt, {}, std::nullopt, 1.0);
  EXPECT_EQ(red, s.color);
  EXPECT_EQ((vector<rgba>{red, blue}), s.steps);
  EXPECT_FALSE(s.horizontal);
}

TEST(BarBackground, inactiveColorReplacesTheActiveGradient) {
  auto s = bar_background::inactive(gradient, blue, {}, std::nullopt, 1.0);
  EXPECT_EQ(blue, s.color);
  EXPECT_TRUE(s.steps.empty());
}

TEST(BarBackground, inactiveStepsWinOverTheColorAndReplaceTheActiveOnes) {
  // fewer stops than the active gradient: replaced outright, not merged
  auto s = bar_background::inactive(
      style{red, {red, blue, red}, false}, rgba{0xFF00FF00}, {blue, clear_red}, std::nullopt, 1.0);
  EXPECT_EQ(blue, s.color);
  EXPECT_EQ((vector<rgba>{blue, clear_red}), s.steps);
}

TEST(BarBackground, inactiveDirectionDefaultsToTheActiveOne) {
  style horizontal{red, {red, blue}, true};
  EXPECT_TRUE(bar_background::inactive(horizontal, std::nullopt, {}, std::nullopt, 1.0).horizontal);
  EXPECT_FALSE(bar_background::inactive(horizontal, std::nullopt, {}, false, 1.0).horizontal);
  EXPECT_TRUE(bar_background::inactive(solid, std::nullopt, {red, clear_red}, true, 1.0).horizontal);
}

TEST(BarBackground, inactiveOpacityFadesTheColorAndEveryStep) {
  auto s = bar_background::inactive(solid, std::nullopt, {}, std::nullopt, 0.5);
  EXPECT_EQ(rgba{0x80FF0000}, s.color);

  s = bar_background::inactive(solid, std::nullopt, {red, clear_red, blue}, std::nullopt, 0.5);
  EXPECT_EQ(rgba{0x80FF0000}, s.color);
  EXPECT_EQ((vector<rgba>{rgba{0x80FF0000}, clear_red, rgba{0x800000FF}}), s.steps);
}
