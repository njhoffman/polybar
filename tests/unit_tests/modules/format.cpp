#include "common/test.hpp"
#include "components/builder.hpp"
#include "drawtypes/label.hpp"
#include "modules/meta/base.hpp"

using namespace polybar;
using modules::module_format;

class FormatDecorate : public ::testing::Test {
 protected:
  void SetUp() override {
    opts.foreground = rgba("#00ff00");
    opts.background = rgba("#ff0000");
    opts.spacing = ZERO_SPACE;
    fmt.bg = rgba("#0000ff");
    fmt.padding = {spacing_type::PIXEL, 5};
  }

  bar_settings opts{};
  builder b{opts};
  module_format fmt{};
};

TEST_F(FormatDecorate, paddingInFormatBackground) {
  EXPECT_EQ("%{B#00f}%{O5px}%{B#00f}out%{B#00f}%{O5px}%{B-}%{B-}", fmt.decorate(&b, "out"));
}

TEST_F(FormatDecorate, paddingAfterColoredSuffix) {
  // #2814: the suffix ends its own background; the right padding must not get the bar's
  fmt.suffix = std::make_shared<drawtypes::label>("s", rgba{}, rgba("#00ffff"));
  string out = fmt.decorate(&b, "out");
  EXPECT_EQ("%{B#00f}%{O5px}%{B#00f}out%{B#0ff}s%{B-}%{B#00f}%{O5px}%{B-}%{B-}", out);
}

TEST_F(FormatDecorate, emptyOutputIsEmpty) {
  EXPECT_EQ("", fmt.decorate(&b, ""));
}
