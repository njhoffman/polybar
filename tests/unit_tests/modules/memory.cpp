#include "modules/memory.hpp"

#include <sstream>

#include "common/test.hpp"

using namespace polybar;
using namespace modules::memory_util;

namespace {
  std::map<string, unsigned long long> parse(const string& text) {
    std::istringstream in(text);
    return parse_meminfo(in);
  }
} // namespace

TEST(MemoryParse, fields) {
  auto p = parse(
      "MemTotal:       16314560 kB\n"
      "MemFree:          811020 kB\n"
      "MemAvailable:    9637244 kB\n"
      "HugePages_Total:       0\n"
      "garbage\n"
      "SwapTotal:       2097148 kB\n");
  EXPECT_EQ(16314560ULL, p["MemTotal"]);
  EXPECT_EQ(811020ULL, p["MemFree"]);
  EXPECT_EQ(9637244ULL, p["MemAvailable"]);
  EXPECT_EQ(2097148ULL, p["SwapTotal"]);
  EXPECT_EQ(0ULL, p.count("garbage"));
}

TEST(MemoryParse, zeroIsAValue) {
  // the old scan began at the first non-zero digit and skipped these lines
  auto p = parse("SwapFree:              0 kB\nMemAvailable:          0 kB\n");
  ASSERT_EQ(1U, p.count("SwapFree"));
  EXPECT_EQ(0ULL, p["SwapFree"]);
  ASSERT_EQ(1U, p.count("MemAvailable"));
}

TEST(MemorySummary, memAvailableWins) {
  auto m = summarize({{"MemTotal", 1000}, {"MemAvailable", 600}, {"MemFree", 10}, {"SwapTotal", 50}, {"SwapFree", 20}});
  EXPECT_EQ(1000ULL, m.total);
  EXPECT_EQ(600ULL, m.available);
  EXPECT_EQ(50ULL, m.swap_total);
  EXPECT_EQ(20ULL, m.swap_free);
}

TEST(MemorySummary, zeroMemAvailableIsNotMissing) {
  auto m = summarize({{"MemTotal", 1000}, {"MemAvailable", 0}, {"MemFree", 500}});
  EXPECT_EQ(0ULL, m.available);
}

TEST(MemorySummary, oldKernelEstimate) {
  auto m = summarize({{"MemTotal", 1000}, {"MemFree", 100}, {"Buffers", 50}, {"Cached", 300}, {"SReclaimable", 50},
      {"Shmem", 100}});
  EXPECT_EQ(400ULL, m.available);
}

TEST(MemorySummary, oldKernelEstimateDoesNotWrap) {
  auto m = summarize({{"MemTotal", 1000}, {"MemFree", 10}, {"Shmem", 500}});
  EXPECT_EQ(0ULL, m.available);
}

TEST(MemorySummary, availableCappedAtTotal) {
  auto m = summarize({{"MemTotal", 1000}, {"MemAvailable", 5000}, {"SwapTotal", 10}, {"SwapFree", 20}});
  EXPECT_EQ(1000ULL, m.available);
  EXPECT_EQ(10ULL, m.swap_free);
}

TEST(MemorySummary, emptyInput) {
  auto m = summarize({});
  EXPECT_EQ(0ULL, m.total);
  EXPECT_EQ(0ULL, m.available);
}

TEST(MemoryPercentage, values) {
  EXPECT_EQ(60, percentage(600, 1000));
  EXPECT_EQ(100, percentage(1000, 1000));
  EXPECT_EQ(0, percentage(0, 1000));
  EXPECT_EQ(33, percentage(1, 3));
}

TEST(MemoryPercentage, zeroTotal) {
  // an unreadable meminfo: was 0/0 into an int
  EXPECT_EQ(0, percentage(0, 0));
  EXPECT_EQ(0, percentage(5, 0));
}
