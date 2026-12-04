#include "modules/meta/timer_module.hpp"

#include <thread>

#include "common/test.hpp"

using namespace polybar;
using namespace std::chrono_literals;
using modules::timer_util::wait_for_next_tick;
namespace timer_util = modules::timer_util;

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

// Waiting across a suspend {{{

namespace {
  // a boot clock and the slices slept on a clock that stops while suspended
  struct fake_clocks {
    chrono::nanoseconds boot{0};
    vector<chrono::nanoseconds> slept;
    // at this boot time the machine suspends for `suspend` (once)
    chrono::nanoseconds suspend_at{-1};
    chrono::nanoseconds suspend{0};
    // the nth sleep is woken early
    int woken_at{-1};

    void wait(chrono::nanoseconds deadline) {
      timer_util::wait_until(
          deadline, 1s, [&] { return boot; },
          [&](chrono::nanoseconds d) {
            slept.push_back(d);
            if (static_cast<int>(slept.size()) - 1 == woken_at) {
              boot += d / 2;
              return true;
            }
            if (suspend_at >= 0ns && boot <= suspend_at && suspend_at < boot + d) {
              // the stopped clock resumes where it left off; the boot clock
              // has moved on by the suspend
              boot += d + suspend;
              suspend_at = -1ns;
            } else {
              boot += d;
            }
            return false;
          });
    }
  };
}  // namespace

TEST(TimerWait, sleepsInSlices) {
  fake_clocks c;
  c.wait(2500ms);
  EXPECT_EQ((vector<chrono::nanoseconds>{1s, 1s, 500ms}), c.slept);
  EXPECT_EQ(2500ms, c.boot);
}

TEST(TimerWait, shortWaitIsOneSleep) {
  fake_clocks c;
  c.wait(300ms);
  EXPECT_EQ(vector<chrono::nanoseconds>{300ms}, c.slept);
}

TEST(TimerWait, pastDeadlineDoesNotSleep) {
  fake_clocks c;
  c.boot = 5s;
  c.wait(4s);
  EXPECT_TRUE(c.slept.empty());
}

TEST(TimerWait, suspendEndsTheWaitWithinASlice) {
  // interval = 60: before, the module slept out the 59 s it had left after a
  // ten-minute suspend
  fake_clocks c;
  c.suspend_at = 500ms;
  c.suspend = 600s;
  c.wait(60s);
  EXPECT_EQ(vector<chrono::nanoseconds>{1s}, c.slept);
  EXPECT_GE(c.boot, 60s);
}

TEST(TimerWait, wokenEndsTheWait) {
  // wakeup() (the date module's toggle) updates at once
  fake_clocks c;
  c.woken_at = 1;
  c.wait(10s);
  EXPECT_EQ(2u, c.slept.size());
  EXPECT_LT(c.boot, 10s);
}

TEST(TimerWait, boottimeMoves) {
  auto a = timer_util::boottime();
  EXPECT_GT(a, 0ns);
  EXPECT_GE(timer_util::boottime(), a);
}

// }}}

// The boot timer {{{

TEST(BootTimer, waitsUntilTheDeadline) {
  timer_util::boot_timer t;
  ASSERT_TRUE(t.valid());
  auto start = timer_util::boottime();
  EXPECT_FALSE(t.wait_until(start + 50ms));
  EXPECT_GE(timer_util::boottime(), start + 50ms);
}

TEST(BootTimer, pastDeadlineReturnsAtOnce) {
  timer_util::boot_timer t;
  auto start = timer_util::boottime();
  EXPECT_FALSE(t.wait_until(start - 1s));
  EXPECT_LT(timer_util::boottime(), start + 100ms);
}

TEST(BootTimer, wakeBeforeTheWaitIsKept) {
  // stop() can wake the module before it starts waiting
  timer_util::boot_timer t;
  t.wake();
  auto start = timer_util::boottime();
  EXPECT_TRUE(t.wait_until(start + 10s));
  EXPECT_LT(timer_util::boottime(), start + 1s);
  // and is used up: the next wait runs to its deadline
  EXPECT_FALSE(t.wait_until(timer_util::boottime() + 20ms));
}

TEST(BootTimer, wakeFromAnotherThread) {
  timer_util::boot_timer t;
  auto start = timer_util::boottime();
  std::thread waker([&] {
    std::this_thread::sleep_for(50ms);
    t.wake();
  });
  EXPECT_TRUE(t.wait_until(start + 10s));
  waker.join();
  EXPECT_LT(timer_util::boottime(), start + 2s);
}

// }}}
