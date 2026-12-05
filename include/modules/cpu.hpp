#pragma once

#include <optional>

#include "modules/meta/timer_module.hpp"
#include "modules/meta/types.hpp"
#include "settings.hpp"

POLYBAR_NS

namespace modules {
  enum class cpu_state { NORMAL = 0, WARN };

  /**
   * Times from one /proc/stat cpu line (see proc(5)), in clock ticks; fields an
   * older kernel does not report are 0. guest and guest_nice are already
   * included in user and nice.
   */
  struct cpu_time {
    unsigned long long user{0};
    unsigned long long nice{0};
    unsigned long long system{0};
    unsigned long long idle{0};
    unsigned long long iowait{0};
    unsigned long long irq{0};
    unsigned long long softirq{0};
    unsigned long long steal{0};
  };

  namespace cpu_util {
    /**
     * Parse a /proc/stat "cpu..." line; nullopt if it is not one or a field is
     * not a number
     */
    std::optional<cpu_time> parse_stat_line(const string& line);

    /**
     * Percentage of the time between two samples the cpu was busy, counted
     * like htop: iowait is idle; irq, softirq and steal are busy. A counter that
     * went backwards (iowait can) counts as no change.
     */
    float load_percentage(const cpu_time& prev, const cpu_time& now);
  } // namespace cpu_util

  using cpu_time_t = unique_ptr<cpu_time>;

  class cpu_module : public timer_module<cpu_module> {
   public:
    explicit cpu_module(const bar_settings&, string, const config&);

    bool update();
    string get_format() const;
    bool build(builder* builder, const string& tag) const;

    static constexpr auto TYPE = CPU_TYPE;

   protected:
    bool read_values();
    float get_load(size_t core) const;

   private:
    static constexpr auto TAG_LABEL = "<label>";
    static constexpr auto TAG_LABEL_WARN = "<label-warn>";
    static constexpr auto TAG_BAR_LOAD = "<bar-load>";
    static constexpr auto TAG_RAMP_LOAD = "<ramp-load>";
    static constexpr auto TAG_RAMP_LOAD_PER_CORE = "<ramp-coreload>";
    static constexpr auto TAG_GRAPH_LOAD = "<graph-load>";
    static constexpr auto FORMAT_WARN = "format-warn";

    label_t m_label;
    label_t m_labelwarn;
    progressbar_t m_barload;
    ramp_t m_rampload;
    ramp_t m_rampload_core;
    graph_t m_graphload;
    spacing_val m_ramp_padding{spacing_type::SPACE, 1U};

    vector<cpu_time_t> m_cputimes;
    vector<cpu_time_t> m_cputimes_prev;

    float m_totalwarn = 80;
    float m_total = 0;
    vector<float> m_load;
  };
}  // namespace modules

POLYBAR_NS_END
