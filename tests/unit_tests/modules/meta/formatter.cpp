#include "common/test.hpp"
#include "components/config.hpp"
#include "components/logger.hpp"
#include "drawtypes/animation.hpp"
#include "drawtypes/label.hpp"
#include "modules/meta/base.hpp"

using namespace polybar;
using namespace polybar::modules;

TEST(GenericAnimationTag, matches) {
  EXPECT_TRUE(is_generic_animation_tag("<animation-spin>"));
  EXPECT_TRUE(is_generic_animation_tag("<animation-a>"));
  EXPECT_TRUE(is_generic_animation_tag("<animation-warn_2-x>"));
}

TEST(GenericAnimationTag, rejects) {
  EXPECT_FALSE(is_generic_animation_tag("<animation>"));
  EXPECT_FALSE(is_generic_animation_tag("<animation->"));
  EXPECT_FALSE(is_generic_animation_tag("<animation-a b>"));
  EXPECT_FALSE(is_generic_animation_tag("<animation-a"));
  EXPECT_FALSE(is_generic_animation_tag("animation-a>"));
  EXPECT_FALSE(is_generic_animation_tag("<ramp-load>"));
  EXPECT_FALSE(is_generic_animation_tag("<label>"));
}

class Formatter : public ::testing::Test {
 protected:
  logger m_log{loglevel::NONE};
  config m_conf{m_log, "/dev/null", "example"};

  unique_ptr<module_formatter> make(valuemap_t values) {
    m_conf.set_sections({{"settings", {}}, {"module/test", move(values)}});
    return make_unique<module_formatter>(m_conf, "module/test");
  }
};

TEST_F(Formatter, loadsGenericAnimation) {
  auto f = make({{"format", "<animation-spin> <label>"}, {"animation-spin-0", "a"}, {"animation-spin-1", "b"},
      {"animation-spin-framerate", "120"}});
  f->add("format", "<label>", {"<label>"});

  ASSERT_EQ(1u, f->animations().size());
  auto anim = f->animations().at("<animation-spin>");
  EXPECT_EQ(120u, anim->framerate());
  EXPECT_EQ(1u, f->get("format")->animations.count("<animation-spin>"));
}

TEST_F(Formatter, sharesAnimationAcrossFormats) {
  auto f = make({{"format", "<animation-spin> <label>"}, {"format-warn", "<animation-spin> <animation-alert>"},
      {"animation-spin-0", "a"}, {"animation-alert-0", "!"}});
  f->add("format", "<label>", {"<label>"});
  f->add_optional("format-warn", {"<label>"});

  ASSERT_EQ(2u, f->animations().size());
  EXPECT_EQ(f->get("format")->animations.at("<animation-spin>"), f->get("format-warn")->animations.at("<animation-spin>"));
  EXPECT_EQ(0u, f->get("format")->animations.count("<animation-alert>"));
  EXPECT_EQ(1u, f->get("format-warn")->animations.count("<animation-alert>"));
}

TEST_F(Formatter, moduleTagsAreNotGeneric) {
  auto f = make({{"format", "<animation-charging>"}});
  f->add("format", "<label>", {"<animation-charging>"});
  EXPECT_TRUE(f->animations().empty());
  EXPECT_TRUE(f->get("format")->animations.empty());
}

TEST_F(Formatter, genericAnimationWithoutFramesThrows) {
  auto f = make({{"format", "<animation-spin>"}});
  EXPECT_THROW(f->add("format", "<label>", {"<label>"}), key_error);
}

TEST_F(Formatter, genericAnimationWithZeroFramerateThrows) {
  auto f = make({{"format", "<animation-spin>"}, {"animation-spin-0", "a"}, {"animation-spin-framerate", "0"}});
  EXPECT_THROW(f->add("format", "<label>", {"<label>"}), value_error);
}

TEST_F(Formatter, unknownTagStillThrows) {
  auto f = make({{"format", "<ramp-bogus>"}});
  EXPECT_THROW(f->add("format", "<label>", {"<label>"}), undefined_format_tag);
}
