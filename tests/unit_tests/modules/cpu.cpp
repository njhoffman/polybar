#include "modules/cpu.hpp"

#include <fstream>

#include "common/test.hpp"

using namespace polybar;
using modules::cpu_time;
using namespace modules::cpu_util;

TEST(CpuParse, fullLine) {
  auto t = parse_stat_line("cpu0 817249 23238 360161 417570 13530 7 10374 3 2 1");
  ASSERT_TRUE(t.has_value());
  EXPECT_EQ(817249ULL, t->user);
  EXPECT_EQ(23238ULL, t->nice);
  EXPECT_EQ(360161ULL, t->system);
  EXPECT_EQ(417570ULL, t->idle);
  EXPECT_EQ(13530ULL, t->iowait);
  EXPECT_EQ(7ULL, t->irq);
  EXPECT_EQ(10374ULL, t->softirq);
  EXPECT_EQ(3ULL, t->steal);
}

TEST(CpuParse, oldKernelWithFewerFields) {
  // the old code read values[8] (steal) regardless of the line length
  auto t = parse_stat_line("cpu1 100 0 50 850");
  ASSERT_TRUE(t.has_value());
  EXPECT_EQ(850ULL, t->idle);
  EXPECT_EQ(0ULL, t->iowait);
  EXPECT_EQ(0ULL, t->steal);
}

TEST(CpuParse, rejects) {
  EXPECT_FALSE(parse_stat_line(""));
  EXPECT_FALSE(parse_stat_line("intr 1 2 3 4 5"));
  EXPECT_FALSE(parse_stat_line("cpu0 1 2 3"));
  // stoull threw std::invalid_argument here, which nothing caught
  EXPECT_FALSE(parse_stat_line("cpu0 1 2 x 4"));
  EXPECT_FALSE(parse_stat_line("cpu0 1 2 -3 4"));
  EXPECT_FALSE(parse_stat_line("cpu0 1 2 3 99999999999999999999999"));
}

TEST(CpuParse, thisSystem) {
  std::ifstream stat("/proc/stat");
  string line;
  size_t cpus = 0;
  while (std::getline(stat, line) && line.compare(0, 3, "cpu") == 0) {
    EXPECT_TRUE(parse_stat_line(line).has_value()) << line;
    ++cpus;
  }
  EXPECT_GT(cpus, 1u);
}

namespace {
  cpu_time sample(unsigned long long user, unsigned long long system, unsigned long long idle,
      unsigned long long iowait = 0, unsigned long long irq = 0, unsigned long long softirq = 0,
      unsigned long long steal = 0, unsigned long long nice = 0) {
    cpu_time t;
    t.user = user;
    t.nice = nice;
    t.system = system;
    t.idle = idle;
    t.iowait = iowait;
    t.irq = irq;
    t.softirq = softirq;
    t.steal = steal;
    return t;
  }
} // namespace

TEST(CpuLoad, userAndSystemAgainstIdle) {
  EXPECT_FLOAT_EQ(25.0f, load_percentage(sample(0, 0, 0), sample(20, 5, 75)));
}

TEST(CpuLoad, iowaitIsIdle) {
  // upstream PR #3202's case: 5% user, 50% iowait, 45% idle reads 5% like htop, not 10% (old) or 55%
  EXPECT_FLOAT_EQ(5.0f, load_percentage(sample(0, 0, 0), sample(5, 0, 45, 50)));
}

TEST(CpuLoad, irqSoftirqStealAndNiceAreBusy) {
  EXPECT_FLOAT_EQ(40.0f, load_percentage(sample(0, 0, 0), sample(10, 0, 60, 0, 5, 10, 10, 5)));
}

TEST(CpuLoad, countersGoingBackwardsCountAsNoChange) {
  // iowait can decrease between reads on some kernels
  EXPECT_FLOAT_EQ(50.0f, load_percentage(sample(100, 0, 100, 500), sample(150, 0, 150, 400)));
}

TEST(CpuLoad, noTimePassed) {
  EXPECT_FLOAT_EQ(0.0f, load_percentage(sample(10, 10, 10), sample(10, 10, 10)));
}

TEST(CpuLoad, fullyBusy) {
  EXPECT_FLOAT_EQ(100.0f, load_percentage(sample(0, 0, 0), sample(60, 40, 0)));
}
