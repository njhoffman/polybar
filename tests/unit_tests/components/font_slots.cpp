#include "components/font_slots.hpp"

#include "common/test.hpp"
#include "components/config.hpp"
#include "components/logger.hpp"

using namespace polybar;

TEST(FontSlots, names) {
  EXPECT_EQ((vector<string>{"small", "icons"}),
      font_slots::names({"background", "font-0", "font-small", "font-12", "font-icons", "font-", "fonts"}));
}

TEST(FontSlots, indexesFollowTheNumberedFonts) {
  // three numbered fonts are %{T1}..%{T3}
  EXPECT_EQ((std::map<string, int>{{"icons", 4}, {"small", 5}}), font_slots::indexes(3, {"icons", "small"}));
  // none: the renderer loads "fixed" as T1
  EXPECT_EQ((std::map<string, int>{{"a", 2}}), font_slots::indexes(0, {"a"}));
  EXPECT_EQ((std::map<string, int>{{"a", 2}}), font_slots::indexes(1, {"a", "a"}));
}

TEST(FontSlots, resolve) {
  std::map<string, int> slots{{"small", 4}};
  EXPECT_EQ(4, font_slots::resolve(slots, "small"));
  EXPECT_EQ(2, font_slots::resolve(slots, "2"));
  EXPECT_EQ(0, font_slots::resolve(slots, ""));
  EXPECT_EQ(0, font_slots::resolve(slots, "0"));
  EXPECT_EQ(-1, font_slots::resolve(slots, "big"));
  EXPECT_EQ(-1, font_slots::resolve(slots, "99999999999999999999"));
}

TEST(FontSlots, ofTheBarSection) {
  const logger l = logger(loglevel::NONE);
  config conf{l, "/dev/zero", "top"};
  conf.set_sections({
      {"bar/top", {{"font-0", "a"}, {"font-1", "b"}, {"font-text", "c;2"}, {"font-icon", "d"}}},
  });
  // keys are sorted: icon before text
  EXPECT_EQ((std::map<string, int>{{"icon", 3}, {"text", 4}}), font_slots::of(conf));
  EXPECT_EQ(4, font_slots::index_of(conf, "text"));
  EXPECT_EQ(2, font_slots::index_of(conf, "2"));
  EXPECT_EQ(0, font_slots::index_of(conf, "missing"));
}
