#pragma once

#include <optional>

#include "common.hpp"
#include "modules/meta/inotify_module.hpp"
#include "modules/meta/types.hpp"

POLYBAR_NS

namespace modules {
  /**
   * Battery math, kept free of sysfs so it can be tested.
   *
   * Units follow the kernel (sysfs-class-power): charge in uAh with current in
   * uA, or energy in uWh with power in uW; voltage in uV. A rate is negative
   * on some drivers while discharging.
   */
  namespace battery_util {
    /**
     * Whether a zero charging rate has lasted: rate 0 for `hold` with the charge
     * not rising. Fed every reading; a non-zero or unknown rate, or a rising
     * charge, starts it over. A charge limit (a laptop that stops at 80% and
     * goes on saying Charging, upstream #3157) holds; a charger just plugged
     * in, or a driver that reports 0 while the charge goes up, does not.
     */
    class zero_rate_hold {
     public:
      explicit zero_rate_hold(chrono::steady_clock::duration hold) : m_hold(hold) {}
      bool update(std::optional<long long> rate, int charge, chrono::steady_clock::time_point now);

     private:
      chrono::steady_clock::duration m_hold;
      std::optional<chrono::steady_clock::time_point> m_since;
      int m_charge{0};
    };

    /**
     * Integer value of a sysfs attribute (surrounding whitespace allowed);
     * nullopt if it is empty, not a number or out of range
     */
    std::optional<long long> parse_sysfs_value(const string& contents);

    /**
     * Seconds until full (charging) or empty (discharging) at the given rate;
     * 0 when the rate is 0 or nothing is left to charge or discharge
     */
    unsigned long seconds_remaining(long long now, long long full, long long rate, bool charging);

    /**
     * Watts drawn or supplied: rate is current (uA, with voltage in uV) when
     * from_current is set, else power (uW, voltage unused). Always positive.
     */
    double consumption_watts(long long rate, long long voltage, bool from_current);

    /**
     * Watts with two decimals
     */
    string format_watts(double watts);

    /**
     * The charge status the kernel reports (sysfs `status`)
     */
    enum class status { UNKNOWN = 0, CHARGING, DISCHARGING, NOT_CHARGING, FULL };

    /**
     * Status from the contents of a battery's `status` file
     */
    status parse_status(const string& contents);
  } // namespace battery_util

  class battery_module : public inotify_module<battery_module> {
   public:
    enum class state {
      NONE = 0,
      CHARGING,
      DISCHARGING,
      LOW,
      FULL,
    };

    enum class value {
      NONE = 0,
      ADAPTER,
      CAPACITY,
      CAPACITY_MAX,
      VOLTAGE,
      RATE,
    };

    template <typename ReturnType>
    struct value_reader {
      using return_type = ReturnType;

      explicit value_reader() = default;
      explicit value_reader(function<ReturnType()>&& fn) : m_fn(forward<decltype(fn)>(fn)) {}

      ReturnType read() const {
        return m_fn();
      }

     private:
      const function<ReturnType()> m_fn;
    };

    using state_reader = mutex_wrapper<value_reader<battery_util::status>>;
    using capacity_reader = mutex_wrapper<value_reader<int /* percentage */>>;
    using rate_reader = mutex_wrapper<value_reader<std::optional<unsigned long> /* seconds, nullopt if unknown */>>;
    using consumption_reader = mutex_wrapper<value_reader<string /* watts, empty if unknown */>>;

   public:
    explicit battery_module(const bar_settings&, string, const config&);

    void start() override;
    void teardown();
    void idle();
    bool on_event(const inotify_event& event);
    string get_format() const;
    bool build(builder* builder, const string& tag) const;

    static constexpr auto TYPE = BATTERY_TYPE;

   protected:
    state current_state();
    int current_percentage();
    int clamp_percentage(int percentage, state state) const;
    string current_time();
    string current_consumption();
    void subthread();

   private:
    static constexpr const char* FORMAT_CHARGING{"format-charging"};
    static constexpr const char* FORMAT_DISCHARGING{"format-discharging"};
    static constexpr const char* FORMAT_FULL{"format-full"};
    static constexpr const char* FORMAT_LOW{"format-low"};

    static constexpr const char* TAG_ANIMATION_CHARGING{"<animation-charging>"};
    static constexpr const char* TAG_ANIMATION_DISCHARGING{"<animation-discharging>"};
    static constexpr const char* TAG_ANIMATION_LOW{"<animation-low>"};
    static constexpr const char* TAG_BAR_CAPACITY{"<bar-capacity>"};
    static constexpr const char* TAG_RAMP_CAPACITY{"<ramp-capacity>"};
    static constexpr const char* TAG_RAMP_CHARGING{"<ramp-charging>"};
    static constexpr const char* TAG_LABEL_CHARGING{"<label-charging>"};
    static constexpr const char* TAG_LABEL_DISCHARGING{"<label-discharging>"};
    static constexpr const char* TAG_LABEL_FULL{"<label-full>"};
    static constexpr const char* TAG_LABEL_LOW{"<label-low>"};

    static const size_t SKIP_N_UNCHANGED{3_z};

    unique_ptr<state_reader> m_state_reader;
    unique_ptr<capacity_reader> m_capacity_reader;
    unique_ptr<rate_reader> m_rate_reader;
    unique_ptr<consumption_reader> m_consumption_reader;

    label_t m_label_charging;
    label_t m_label_discharging;
    label_t m_label_full;
    label_t m_label_low;
    animation_t m_animation_charging;
    animation_t m_animation_discharging;
    animation_t m_animation_low;
    progressbar_t m_bar_capacity;
    ramp_t m_ramp_capacity;
    ramp_t m_ramp_charging;

    string m_fstate;
    string m_fcapnow;
    string m_fcapfull;
    string m_frate;
    string m_fvoltage;

    state m_state{state::DISCHARGING};
    int m_percentage{0};

    int m_fullat{100};
    int m_lowat{10};
    string m_timeformat;
    size_t m_unchanged{SKIP_N_UNCHANGED};
    chrono::duration<double> m_interval{};
    chrono::steady_clock::time_point m_lastpoll;
    battery_util::zero_rate_hold m_zero_rate{chrono::seconds{60}};
    thread m_subthread;
  };

  namespace battery_util {

    /**
     * The module state for a charge (percent) and status. At or above full-at,
     * or reported Full (often below 100%): full. Plugged in and not gaining
     * charge, Not charging (a charge threshold, or a weak charger or a heat
     * hold) or Charging with `stalled` (a zero rate that held, see
     * zero_rate_hold): full, but low at or below low-at, where the battery
     * needs attention whatever the reason.
     */
    battery_module::state battery_state(status st, int charge, int full_at, int low_at, bool stalled);
  } // namespace battery_util
} // namespace modules

POLYBAR_NS_END
