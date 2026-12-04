#include "drawtypes/animation_ticker.hpp"

#include <stdexcept>

#include "common/test.hpp"
#include "components/config.hpp"
#include "components/logger.hpp"
#include "drawtypes/animation.hpp"
#include "drawtypes/label.hpp"

using namespace polybar::drawtypes;
using namespace polybar;
using namespace std::chrono_literals;

namespace {
  animation_t make_animation(vector<string> frames, unsigned int framerate_ms) {
    vector<label_t> labels;
    for (auto& f : frames) {
      labels.emplace_back(std::make_shared<label>(f, 0));
    }
    return std::make_shared<animation>(move(labels), framerate_ms);
  }

  string frame(const animation_t& anim) {
    return anim->get()->get();
  }
} // namespace

TEST(Animation, startsOnLastFrameAndWraps) {
  auto anim = make_animation({"a", "b", "c"}, 100);
  EXPECT_EQ("c", frame(anim));
  anim->increment();
  EXPECT_EQ("a", frame(anim));
  anim->increment();
  anim->increment();
  EXPECT_EQ("c", frame(anim));
  anim->increment();
  EXPECT_EQ("a", frame(anim));
}

TEST(Animation, incrementWithoutFramesIsNoop) {
  animation anim(100);
  EXPECT_FALSE(static_cast<bool>(anim));
  anim.increment();
  EXPECT_FALSE(static_cast<bool>(anim));
}

class LoadAnimation : public ::testing::Test {
 protected:
  logger m_log{loglevel::NONE};
  config m_conf{m_log, "/dev/null", "example"};

  void set(valuemap_t values) {
    m_conf.set_sections({{"module/test", move(values)}});
  }
};

TEST_F(LoadAnimation, readsFramesAndFramerate) {
  set({{"animation-spin-0", "a"}, {"animation-spin-1", "b"}, {"animation-spin-framerate", "50"}});
  auto anim = load_animation(m_conf, "module/test", "<animation-spin>");
  ASSERT_TRUE(static_cast<bool>(*anim));
  EXPECT_EQ(50u, anim->framerate());
  anim->increment();
  EXPECT_EQ("a", frame(anim));
}

TEST_F(LoadAnimation, defaultFramerateIsOneSecond) {
  set({{"animation-spin-0", "a"}});
  EXPECT_EQ(1000u, load_animation(m_conf, "module/test", "animation-spin")->framerate());
}

TEST_F(LoadAnimation, rejectsNonPositiveFramerate) {
  set({{"animation-spin-0", "a"}, {"animation-spin-framerate", "0"}});
  EXPECT_THROW(load_animation(m_conf, "module/test", "animation-spin"), value_error);
  set({{"animation-spin-0", "a"}, {"animation-spin-framerate", "-5"}});
  EXPECT_THROW(load_animation(m_conf, "module/test", "animation-spin"), value_error);
}

TEST_F(LoadAnimation, missingFramesThrowWhenRequired) {
  set({{"other", "x"}});
  EXPECT_THROW(load_animation(m_conf, "module/test", "animation-spin"), key_error);
  EXPECT_FALSE(static_cast<bool>(*load_animation(m_conf, "module/test", "animation-spin", false)));
}

using clk = animation_ticker::clock;

TEST(AnimationTicker, emptyByDefault) {
  animation_ticker ticker;
  EXPECT_TRUE(ticker.empty());
  EXPECT_FALSE(ticker.tick(clk::now()));
}

TEST(AnimationTicker, rejectsInvalidAnimations) {
  animation_ticker ticker;
  auto always = [] { return true; };
  EXPECT_THROW(ticker.add(nullptr, always), std::invalid_argument);
  EXPECT_THROW(ticker.add(std::make_shared<animation>(100), always), std::invalid_argument);
  EXPECT_THROW(ticker.add(make_animation({"a"}, 0), always), std::invalid_argument);
  EXPECT_THROW(ticker.add(make_animation({"a"}, 100), nullptr), std::invalid_argument);
  EXPECT_TRUE(ticker.empty());
}

TEST(AnimationTicker, firstTickAdvancesImmediately) {
  animation_ticker ticker;
  auto anim = make_animation({"a", "b"}, 100);
  ticker.add(anim, [] { return true; });

  auto t0 = clk::now();
  EXPECT_TRUE(ticker.tick(t0));
  EXPECT_EQ("a", frame(anim));
  EXPECT_EQ(t0 + 100ms, ticker.next_deadline());
}

TEST(AnimationTicker, onlyAdvancesWhenDue) {
  animation_ticker ticker;
  auto anim = make_animation({"a", "b", "c"}, 100);
  ticker.add(anim, [] { return true; });

  auto t0 = clk::now();
  ticker.tick(t0);
  EXPECT_FALSE(ticker.tick(t0 + 99ms));
  EXPECT_EQ("a", frame(anim));
  EXPECT_TRUE(ticker.tick(t0 + 100ms));
  EXPECT_EQ("b", frame(anim));
  // Deadline stays on the original grid, not relative to the late wake-up
  ticker.tick(t0 + 210ms);
  EXPECT_EQ(t0 + 300ms, ticker.next_deadline());
}

TEST(AnimationTicker, independentFramerates) {
  animation_ticker ticker;
  auto fast = make_animation({"f0", "f1", "f2", "f3"}, 50);
  auto slow = make_animation({"s0", "s1", "s2", "s3"}, 200);
  ticker.add(fast, [] { return true; });
  ticker.add(slow, [] { return true; });

  auto t0 = clk::now();
  ticker.tick(t0);
  EXPECT_EQ(t0 + 50ms, ticker.next_deadline());
  for (auto t = t0 + 50ms; t <= t0 + 150ms; t += 50ms) {
    EXPECT_TRUE(ticker.tick(t));
  }
  EXPECT_EQ("f3", frame(fast));
  EXPECT_EQ("s0", frame(slow));
  ticker.tick(t0 + 200ms);
  EXPECT_EQ("f0", frame(fast));
  EXPECT_EQ("s1", frame(slow));
}

TEST(AnimationTicker, inactiveAnimationKeepsFrameButStillSchedules) {
  animation_ticker ticker;
  bool active = false;
  auto anim = make_animation({"a", "b"}, 100);
  ticker.add(anim, [&] { return active; });

  auto t0 = clk::now();
  EXPECT_FALSE(ticker.tick(t0));
  EXPECT_EQ("b", frame(anim));
  EXPECT_EQ(t0 + 100ms, ticker.next_deadline());

  active = true;
  EXPECT_TRUE(ticker.tick(t0 + 100ms));
  EXPECT_EQ("a", frame(anim));
}

TEST(AnimationTicker, skipsMissedFramesAfterStall) {
  animation_ticker ticker;
  auto anim = make_animation({"a", "b", "c"}, 100);
  ticker.add(anim, [] { return true; });

  auto t0 = clk::now();
  ticker.tick(t0);
  EXPECT_TRUE(ticker.tick(t0 + 10s));
  EXPECT_EQ("b", frame(anim));
  EXPECT_EQ(t0 + 10s + 100ms, ticker.next_deadline());
}
