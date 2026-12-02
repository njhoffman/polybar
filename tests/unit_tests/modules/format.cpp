#include "common/test.hpp"
#include "components/builder.hpp"
#include "components/config.hpp"
#include "components/logger.hpp"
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

// Format keys that no format reads (#3246) {{{

namespace {
  class FormatKeys : public ::testing::Test {
   protected:
    const logger l = logger(loglevel::NONE);
    config conf{l, "/dev/zero", "t"};
    modules::module_formatter formatter{conf, "module/n"};

    void SetUp() override {
      conf.set_sections({{"module/n", {{"format-connected", "<label-connected>"}}}});
      formatter.add("format-connected", "<label-connected>", {"<label-connected>"});
      formatter.add("format-disconnected", "<label-disconnected>", {"<label-disconnected>"});
      formatter.add_optional("format-packetloss", {"<label-connected>"});
    }
  };
}  // namespace

TEST_F(FormatKeys, keysOfFormatsAreKnown) {
  EXPECT_EQ(vector<string>{}, formatter.unknown_format_keys({"format-connected", "format-connected-prefix",
                                  "format-connected-prefix-foreground", "format-disconnected-padding",
                                  // optional and not set: its keys are still read if it is set
                                  "format-packetloss-foreground"}));
}

TEST_F(FormatKeys, keysOfNoFormat) {
  // the module has no plain "format"
  EXPECT_EQ((vector<string>{"format", "format-prefix", "format-connectd-prefix"}),
      formatter.unknown_format_keys({"format", "format-prefix", "format-connectd-prefix", "label-connected"}));
}

TEST_F(FormatKeys, declaredKnown) {
  formatter.add_known("format-online");
  EXPECT_EQ(vector<string>{}, formatter.unknown_format_keys({"format-online", "format-online-foreground"}));
}

// }}}
