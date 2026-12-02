#include "components/config.hpp"

#include <algorithm>

#include "common/test.hpp"
#include "components/logger.hpp"

using namespace polybar;

/**
 * Local references (${section.key}), including cycles (#783), which used to
 * recurse until the stack overflowed.
 */
class ConfigReferences : public ::testing::Test {
 protected:
  const logger l = logger(loglevel::NONE);
  config conf{l, "/dev/zero", "top"};

  void SetUp() override {
    conf.set_sections({
        {"colors",
            {
                {"red", "#ff0000"},
                {"primary", "${colors.red}"},
                {"accent", "${colors.primary}"},
                {"self", "${colors.self}"},
                {"a", "${colors.b}"},
                {"b", "${colors.c}"},
                {"c", "${colors.a}"},
                {"with-fallback", "${colors.missing:#00ff00}"},
                {"existing-fallback", "${colors.red:#00ff00}"},
                {"cycle-fallback", "${colors.cycle-fallback:#0000ff}"},
            }},
        {"bar/top",
            {
                {"background", "${bar/top.background}"},
                {"foreground", "${self.foreground}"},
                {"color", "${colors.accent}"},
            }},
    });
  }
};

TEST_F(ConfigReferences, resolvesChain) {
  EXPECT_EQ("#ff0000", conf.get<string>("colors", "primary"));
  EXPECT_EQ("#ff0000", conf.get<string>("colors", "accent"));
  EXPECT_EQ("#ff0000", conf.get<string>("bar/top", "color"));
}

TEST_F(ConfigReferences, fallbackForMissingKey) {
  EXPECT_EQ("#00ff00", conf.get<string>("colors", "with-fallback"));
}

TEST_F(ConfigReferences, existingKeyIgnoresFallback) {
  EXPECT_EQ("#ff0000", conf.get<string>("colors", "existing-fallback"));
}

TEST_F(ConfigReferences, selfReferenceIsAnError) {
  EXPECT_THROW(conf.get<string>("colors", "self"), value_error);
  EXPECT_THROW(conf.get<string>("bar/top", "background"), value_error);
  EXPECT_THROW(conf.get<string>("bar/top", "foreground"), value_error);
}

TEST_F(ConfigReferences, cycleIsAnErrorNamingIt) {
  try {
    conf.get<string>("colors", "a");
    FAIL() << "no error for a cycle";
  } catch (const value_error& err) {
    EXPECT_EQ(
        "Circular reference: ${colors.b} -> ${colors.c} -> ${colors.a} -> ${colors.b}", string{err.what()});
  }
}

TEST_F(ConfigReferences, cycleIsNotHiddenByFallback) {
  EXPECT_THROW(conf.get<string>("colors", "cycle-fallback"), value_error);
}

TEST_F(ConfigReferences, cycleWithDefaultValue) {
  EXPECT_EQ("#123456", conf.get<string>("colors", "a", "#123456"));
}

TEST_F(ConfigReferences, chainUnwindsAfterError) {
  EXPECT_THROW(conf.get<string>("colors", "a"), value_error);
  EXPECT_EQ("#ff0000", conf.get<string>("colors", "accent"));
  EXPECT_THROW(conf.get<string>("colors", "a"), value_error);
}

/**
 * References that cannot resolve, found when the config is loaded
 */
namespace {
  vector<string> missing(const config& conf) {
    vector<string> out;
    for (const auto& m : conf.find_missing_references()) {
      out.push_back(m.section + "." + m.key + " = " + m.reference);
    }
    std::sort(out.begin(), out.end());
    return out;
  }
}  // namespace

TEST(ConfigMissingReferences, findsTyposInUsedSections) {
  const logger l = logger(loglevel::NONE);
  config conf{l, "/dev/zero", "top"};
  conf.set_sections({
      {"colors", {{"bg", "#000000"}, {"fg", "${colors.fgg}"}}},
      {"bar/top",
          {
              {"background", "${colors.bg}"},
              {"foreground", "${colors.fg}"},
              {"border-color", "${colours.bg}"},
              {"padding", "${self.pad}"},
              {"margin", "${root.margin-x:2}"},
              {"font-0", "${env:POLYBAR_FONT}"},
              {"modules-left", "date ${colors.bg}"},
              {"modules-right", "cpu"},
          }},
      {"module/date", {{"type", "internal/date"}, {"label", "${root.lable}"}}},
      {"module/cpu", {{"type", "internal/cpu"}, {"format", "${self.format-x}"}}},
      // not used by bar/top: not checked
      {"module/unused", {{"label", "${nothing.here}"}}},
  });

  EXPECT_EQ((vector<string>{
                "bar/top.border-color = ${colours.bg}",
                "bar/top.padding = ${self.pad}",
                // found through the chain from bar/top.foreground
                "colors.fg = ${colors.fgg}",
                "module/cpu.format = ${self.format-x}",
                "module/date.label = ${root.lable}",
            }),
      missing(conf));
}

TEST(ConfigMissingReferences, inheritedAndCycles) {
  const logger l = logger(loglevel::NONE);
  config conf{l, "/dev/zero", "narrow"};
  conf.set_sections({
      {"bar/wide", {{"height", "20"}, {"width", "${self.size}"}, {"a", "${self.b}"}, {"b", "${self.a}"}}},
      // self in an inherited value is the inheriting section
      {"bar/narrow", {{"inherit", "bar/wide"}, {"size", "50%"}}},
  });
  EXPECT_EQ(vector<string>{}, missing(conf));
}

TEST(ConfigMissingReferences, noneInValidConfig) {
  const logger l = logger(loglevel::NONE);
  config conf{l, "/dev/zero", "top"};
  conf.set_sections({{"colors", {{"red", "#ff0000"}}}, {"bar/top", {{"background", "${colors.red}"}}}});
  EXPECT_TRUE(conf.find_missing_references().empty());
}
