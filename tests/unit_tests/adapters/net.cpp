#include "adapters/net.hpp"

#include <net/if.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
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

// Bridge link speed {{{

namespace {
  // a fake /sys/class/net/ under a temporary directory
  class BridgeSpeed : public ::testing::Test {
   protected:
    void SetUp() override {
      char tmpl[] = "/tmp/polybar-net-XXXXXX";
      ASSERT_NE(nullptr, mkdtemp(tmpl));
      root = string(tmpl) + "/";
      mkdir((root + "br0").c_str(), 0755);
      mkdir((root + "br0/brif").c_str(), 0755);
    }
    void TearDown() override {
      ASSERT_EQ(0, std::system(("rm -rf '" + root + "'").c_str()));
    }
    // a member port; speed "" leaves the file out
    void port(const string& name, const string& operstate, const string& speed) {
      mkdir((root + name).c_str(), 0755);
      file_util::write_contents(root + name + "/operstate", operstate + "\n");
      if (!speed.empty()) {
        file_util::write_contents(root + name + "/speed", speed + "\n");
      }
      ASSERT_EQ(0, symlink(("../../" + name).c_str(), (root + "br0/brif/" + name).c_str()));
    }
    string root;
  };
}  // namespace

TEST_F(BridgeSpeed, fastestUpPort) {
  port("eth0", "up", "1000");
  port("eth1", "up", "2500");
  port("eth2", "down", "10000");
  EXPECT_EQ(2500, net::bridge_link_speed("br0", root));
}

TEST_F(BridgeSpeed, portsWithoutSpeed) {
  // wireless and virtual ports: no speed file, or -1, or garbage
  port("wlan0", "up", "");
  port("veth0", "up", "-1");
  port("tap0", "up", "fast");
  EXPECT_EQ(-1, net::bridge_link_speed("br0", root));
  port("eth0", "up", "100");
  EXPECT_EQ(100, net::bridge_link_speed("br0", root));
}

TEST_F(BridgeSpeed, noPorts) {
  EXPECT_EQ(-1, net::bridge_link_speed("br0", root));
  EXPECT_EQ(-1, net::bridge_link_speed("missing", root));
}

// }}}

// Wired link state {{{

TEST(NetWiredConnected, ethtoolDecides) {
  using net::wired_connected;
  EXPECT_TRUE(wired_connected(1, 0, true, 0));
  EXPECT_FALSE(wired_connected(0, 0, true, IFF_UP | IFF_RUNNING));
  // operstate down (or unknown without unknown-as-up) wins over a link
  EXPECT_FALSE(wired_connected(1, 0, false, IFF_UP | IFF_RUNNING));
}

TEST(NetWiredConnected, noLinkQueryUsesFlags) {
  // WireGuard and dummy interfaces: no ETHTOOL_GLINK, operstate "unknown"
  using net::wired_connected;
  EXPECT_TRUE(wired_connected(-1, EOPNOTSUPP, false, IFF_UP | IFF_RUNNING));
  EXPECT_FALSE(wired_connected(-1, EOPNOTSUPP, false, IFF_UP));
  EXPECT_FALSE(wired_connected(-1, EOPNOTSUPP, false, IFF_RUNNING));
  EXPECT_FALSE(wired_connected(-1, EOPNOTSUPP, false, 0));
}

TEST(NetWiredConnected, otherFailureIsDisconnected) {
  // the interface went away between the checks
  EXPECT_FALSE(net::wired_connected(-1, ENODEV, true, IFF_UP | IFF_RUNNING));
}

// }}}
