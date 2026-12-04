#pragma once

#include <arpa/inet.h>
#include <ifaddrs.h>

#include <chrono>
#include <cstdlib>

#include "common.hpp"
#include "components/logger.hpp"
#include "errors.hpp"
#include "settings.hpp"
#include "utils/math.hpp"

#if WITH_LIBNL
#include <net/if.h>

struct nl_msg;
struct nlattr;
#else
#include <iwlib.h>

/*
 * wirless_tools 29 (and possibly earlier) redefines 'inline' in iwlib.h
 * With clang this leads to a conflict in the POLYBAR_NS macro
 * wirless_tools 30 doesn't have that issue anymore
 */
#ifdef inline
#undef inline
#endif
#endif

POLYBAR_NS

class file_descriptor;

namespace net {
  /**
   * A transfer rate: bytes over seconds in K, M or G (1000-based, 0, 1 and 2
   * decimals), padded to minwidth, followed by unit ("B/s"). A rate that cannot
   * be computed (no time passed) is 0; above 999 G it stays in G.
   */
  string format_speedrate(double bytes, double seconds, int minwidth, const string& unit);

  /**
   * Link speed of a bridge in Mbit/s: the fastest of its member ports (the
   * entries of NET_PATH/bridge/brif/) whose operstate is up, or -1 if none
   * reports a speed (wireless and virtual ports such as veth have none).
   * net_path is the sysfs directory, for tests.
   */
  int bridge_link_speed(const string& bridge, const string& net_path = "/sys/class/net/");

  /**
   * Whether a wired interface is connected, from what the kernel reports.
   *
   * ethtool_link is ETHTOOL_GLINK's answer (1 link, 0 none), or -1 if the
   * ioctl failed with ethtool_errno. state_up is the operstate check (always
   * true for tun/tap). Drivers without a link query (WireGuard, dummy, some VPN
   * drivers) fail it with EOPNOTSUPP and report operstate "unknown"; for them
   * the interface's flags decide: up and running (`ip link`'s UP and LOWER_UP).
   */
  /**
   * The SSID in a list of 802.11 information elements (each one ID byte, one
   * length byte and the data): the bytes of the first SSID element, as they
   * are, or "" if there is none or it runs past the end of the list.
   */
  string ssid_from_ies(const unsigned char* ies, size_t len);

  bool wired_connected(int ethtool_link, int ethtool_errno, bool state_up, unsigned int flags);

  DEFINE_ERROR(network_error);

  bool is_interface_valid(const string& ifname);
  std::pair<string, bool> get_canonical_interface(const string& ifname);
  bool is_wireless_interface(const string& ifname);
  std::string find_wireless_interface();
  std::string find_wired_interface();

  // types {{{

  struct quality_range {
    int val{0};
    int max{0};

    int percentage() const {
      if (val < 0) {
        return std::max(std::min(std::abs(math_util::percentage(val, max, -20)), 100), 0);
      }
      return std::max(std::min(math_util::percentage(val, 0, max), 100), 0);
    }
  };

  using bytes_t = unsigned int;

  struct link_activity {
    bytes_t transmitted{0};
    bytes_t received{0};
    std::chrono::steady_clock::time_point time;
  };

  struct link_status {
    string ip;
    string ip6;
    string mac;
    link_activity previous{};
    link_activity current{};
  };

  // }}}
  // class : network {{{

  class network {
   public:
    explicit network(string interface);
    virtual ~network() {}

    virtual bool query(bool accumulate = false);
    virtual bool connected() const = 0;
    virtual bool ping() const;

    string ip() const;
    string ip6() const;
    string mac() const;
    string downspeed(int minwidth = 3, const string& unit = "B/s") const;
    string upspeed(int minwidth = 3, const string& unit = "B/s") const;
    string netspeed(int minwidth = 3, const string& unit = "B/s") const;
    void set_unknown_up(bool unknown = true);

   protected:
    void check_tuntap_or_bridge();
    bool test_interface() const;
    string format_speedrate(float bytes_diff, int minwidth, const string& unit) const;
    void query_ip6();

    const logger& m_log;
    unique_ptr<file_descriptor> m_socketfd;
    link_status m_status{};
    string m_interface;
    bool m_tuntap{false};
    bool m_bridge{false};
    bool m_unknown_up{false};
  };

  // }}}
  // class : wired_network {{{

  class wired_network : public network {
   public:
    explicit wired_network(string interface) : network(interface) {}

    bool query(bool accumulate = false) override;
    bool connected() const override;
    string linkspeed() const;

   private:
    int m_linkspeed{0};
  };

  // }}}

#if WITH_LIBNL
  // class : wireless_network {{{

  class wireless_network : public network {
   public:
    wireless_network(string interface) : network(interface), m_ifid(if_nametoindex(interface.c_str())){};

    bool query(bool accumulate = false) override;
    bool connected() const override;
    string essid() const;
    int signal() const;
    int quality() const;

   protected:
    static int scan_cb(struct nl_msg* msg, void* instance);

    bool associated_or_joined(struct nlattr** bss);
    void parse_essid(struct nlattr** bss);
    void parse_frequency(struct nlattr** bss);
    void parse_quality(struct nlattr** bss);
    void parse_signal(struct nlattr** bss);

   private:
    unsigned int m_ifid{};
    string m_essid{};
    int m_frequency{};
    quality_range m_signalstrength{};
    quality_range m_linkquality{};
  };

  // }}}
#else
  // class : wireless_network {{{

  class wireless_network : public network {
   public:
    wireless_network(string interface) : network(interface) {}

    bool query(bool accumulate = false) override;
    bool connected() const override;

    string essid() const;
    int signal() const;
    int quality() const;

   protected:
    void query_essid(const int& socket_fd);
    void query_quality(const int& socket_fd);

   private:
    shared_ptr<wireless_info> m_info{};
    string m_essid{};
    quality_range m_signalstrength{};
    quality_range m_linkquality{};
  };

  // }}}
#endif

  using wireless_t = unique_ptr<wireless_network>;
  using wired_t = unique_ptr<wired_network>;
}  // namespace net

POLYBAR_NS_END
