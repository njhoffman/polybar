#include "adapters/net.hpp"

#include <limits>

#include "common/test.hpp"
#include "utils/file.hpp"

using namespace polybar;
using net::format_speedrate;

TEST(NetSpeedrate, units) {
  EXPECT_EQ("  0 KB/s", format_speedrate(0, 1, 3, "B/s"));
  EXPECT_EQ("  5 KB/s", format_speedrate(5000, 1, 3, "B/s"));
  EXPECT_EQ("999 KB/s", format_speedrate(999000, 1, 3, "B/s"));
  EXPECT_EQ("5.0 MB/s", format_speedrate(5e6, 1, 3, "B/s"));
  EXPECT_EQ("2.50 GB/s", format_speedrate(2.5e9, 1, 3, "B/s"));
}

TEST(NetSpeedrate, perSecond) {
  EXPECT_EQ("  5 KB/s", format_speedrate(10000, 2, 3, "B/s"));
  EXPECT_EQ("1.5 MB/s", format_speedrate(750000, 0.5, 3, "B/s"));
}

TEST(NetSpeedrate, widthAndUnit) {
  EXPECT_EQ("    5 Kb", format_speedrate(5000, 1, 5, "b"));
  EXPECT_EQ("5 KB/s", format_speedrate(5000, 1, 0, "B/s"));
}

TEST(NetSpeedrate, noTimePassed) {
  // inf from a zero interval drove the unit loop past its end
  EXPECT_EQ("  0 KB/s", format_speedrate(5000, 0, 3, "B/s"));
  EXPECT_EQ("  0 KB/s", format_speedrate(5000, -1, 3, "B/s"));
  EXPECT_EQ("  0 KB/s", format_speedrate(std::numeric_limits<double>::quiet_NaN(), 1, 3, "B/s"));
}

TEST(NetSpeedrate, aboveGigaStaysInGiga) {
  EXPECT_EQ("5000.00 GB/s", format_speedrate(5e12, 1, 3, "B/s"));
}
