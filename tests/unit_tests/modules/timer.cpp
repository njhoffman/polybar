#include "modules/meta/timer_module.hpp"

#include "common/test.hpp"

using namespace polybar;
using namespace std::chrono_literals;
using modules::timer_util::wait_for_next_tick;

// 2026-12-02 14:00:00 UTC
static constexpr auto minute = std::chrono::nanoseconds(std::chrono::seconds(1796220000));

TEST(TimerTick, minuteFromAnywhereInIt) {
  // interval = 60 wakes just after the minute changes, wherever it starts (#3192)
  EXPECT_EQ(60s - 17s + 20ms, wait_for_next_tick(minute + 17s, 60s, 20ms));
  EXPECT_EQ(1s + 20ms, wait_for_next_tick(minute + 59s, 60s, 20ms));
}

TEST(TimerTick, wokenAtTheTarget) {
  // already past the margin: the next minute
  EXPECT_EQ(60s, wait_for_next_tick(minute + 20ms, 60s, 20ms));
}

TEST(TimerTick, wokenEarly) {
  // just before the boundary, or after it but within the margin: the same boundary
  EXPECT_EQ(25ms, wait_for_next_tick(minute - 5ms, 60s, 20ms));
  EXPECT_EQ(15ms, wait_for_next_tick(minute + 5ms, 60s, 20ms));
}

TEST(TimerTick, subsecondInterval) {
  EXPECT_EQ(170ms, wait_for_next_tick(minute + 350ms, 250ms, 20ms));
}

TEST(TimerTick, intervalBelowMargin) {
  EXPECT_EQ(5ms, wait_for_next_tick(minute + 5ms, 10ms, 20ms));
}
