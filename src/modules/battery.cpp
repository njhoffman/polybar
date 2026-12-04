#include "modules/battery.hpp"

#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <limits>
#include <sstream>

#include "drawtypes/animation.hpp"
#include "drawtypes/label.hpp"
#include "drawtypes/progressbar.hpp"
#include "drawtypes/ramp.hpp"
#include "modules/meta/base.inl"
#include "utils/file.hpp"
#include "utils/math.hpp"
#include "utils/string.hpp"

POLYBAR_NS

namespace modules {
  template class module<battery_module>;

  namespace battery_util {
    std::optional<long long> parse_sysfs_value(const string& contents) {
      string value = string_util::trim(contents, [](char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; });
      if (value.empty()) {
        return std::nullopt;
      }
      char* end = nullptr;
      errno = 0;
      long long parsed = std::strtoll(value.c_str(), &end, 10);
      if (errno == ERANGE || end != value.c_str() + value.size()) {
        return std::nullopt;
      }
      return parsed;
    }

    unsigned long seconds_remaining(long long now, long long full, long long rate, bool charging) {
      // in double: no wrap-around for now > full, and std::abs(LLONG_MIN) is not an issue
      double left = charging ? static_cast<double>(full) - static_cast<double>(now) : static_cast<double>(now);
      double speed = std::fabs(static_cast<double>(rate));
      if (left <= 0 || speed == 0) {
        return 0UL;
      }
      double seconds = 3600.0 * left / speed;
      double max = static_cast<double>(std::numeric_limits<unsigned long>::max());
      return seconds >= max ? std::numeric_limits<unsigned long>::max() : static_cast<unsigned long>(seconds);
    }

    double consumption_watts(long long rate, long long voltage, bool from_current) {
      double watts = from_current ? (static_cast<double>(rate) / 1e6) * (static_cast<double>(voltage) / 1e6)
                                  : static_cast<double>(rate) / 1e6;
      return std::fabs(watts);
    }

    string format_watts(double watts) {
      std::ostringstream out;
      out << std::fixed << std::setprecision(2) << watts;
      return out.str();
    }

    status parse_status(const string& contents) {
      auto value = string_util::trim(contents, [](char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; });
      if (value == "Charging") {
        return status::CHARGING;
      } else if (value == "Discharging") {
        return status::DISCHARGING;
      } else if (value == "Not charging") {
        return status::NOT_CHARGING;
      } else if (value == "Full") {
        return status::FULL;
      }
      return status::UNKNOWN;
    }

    bool zero_rate_hold::update(
        std::optional<long long> rate, int charge, chrono::steady_clock::time_point now) {
      if (!rate || *rate != 0) {
        m_since.reset();
        return false;
      }
      if (!m_since || charge > m_charge) {
        m_since = now;
        m_charge = charge;
      }
      return now - *m_since >= m_hold;
    }

    battery_module::state battery_state(status st, int charge, int full_at, int low_at, bool stalled) {
      if (charge >= full_at || st == status::FULL) {
        return battery_module::state::FULL;
      }
      if (st == status::NOT_CHARGING || (st == status::CHARGING && stalled)) {
        return charge <= low_at ? battery_module::state::LOW : battery_module::state::FULL;
      }
      if (st == status::CHARGING) {
        return battery_module::state::CHARGING;
      }
      return charge <= low_at ? battery_module::state::LOW : battery_module::state::DISCHARGING;
    }
  } // namespace battery_util

  template <typename ValueReader>
  typename ValueReader::return_type read(ValueReader& reader) {
    std::lock_guard<ValueReader> guard(reader);
    return reader.read();
  }

  /**
   * Bootstrap module by setting up required components
   */
  battery_module::battery_module(const bar_settings& bar, string name_, const config& config)
      : inotify_module<battery_module>(bar, move(name_), config) {
    // Load configuration values
    m_fullat = std::min(m_conf.get(name(), "full-at", m_fullat), 100);
    m_lowat = std::max(m_conf.get(name(), "low-at", m_lowat), 0);
    m_interval = m_conf.get<decltype(m_interval)>(name(), "poll-interval", 5s);
    m_lastpoll = chrono::steady_clock::now();

    auto path_adapter = string_util::replace(PATH_ADAPTER, "%adapter%", m_conf.get(name(), "adapter", "ADP1"s)) + "/";
    auto path_battery = string_util::replace(PATH_BATTERY, "%battery%", m_conf.get(name(), "battery", "BAT0"s)) + "/";

    // Make state reader
    if (file_util::exists((m_fstate = path_battery + "status"))) {
      m_state_reader =
          make_unique<state_reader>([=] { return battery_util::parse_status(file_util::contents(m_fstate)); });
    } else if (file_util::exists((m_fstate = path_adapter + "online"))) {
      m_state_reader = make_unique<state_reader>([=] {
        return file_util::contents(m_fstate).compare(0, 1, "1") == 0 ? battery_util::status::CHARGING
                                                                       : battery_util::status::DISCHARGING;
      });
    } else {
      throw module_error("No suitable way to get current charge state");
    }

    // Make capacity reader
    //
    // The rate and full-capacity files are taken from the family of the *_now
    // file found: charge (uAh) goes with current (uA), energy (uWh) with power
    // (uW). Mixing them is off by a factor of the voltage.
    if ((m_fcapnow = file_util::pick({path_battery + "charge_now", path_battery + "energy_now"})).empty()) {
      throw module_error("No suitable way to get current capacity value");
    }
    const bool from_current = m_fcapnow == path_battery + "charge_now";
    if (!file_util::exists((m_fcapfull = path_battery + (from_current ? "charge_full" : "energy_full")))) {
      throw module_error("No suitable way to get max capacity value (" + m_fcapfull + " is missing)");
    }

    m_capacity_reader = make_unique<capacity_reader>([=] {
      auto cap_now = std::strtoul(file_util::contents(m_fcapnow).c_str(), nullptr, 10);
      auto cap_max = std::strtoul(file_util::contents(m_fcapfull).c_str(), nullptr, 10);
      return math_util::percentage(cap_now, 0UL, cap_max);
    });

    // Make rate and consumption readers; without a rate file (or, for current,
    // a voltage) %time% and %consumption% are left empty
    if (!file_util::exists((m_frate = path_battery + (from_current ? "current_now" : "power_now")))) {
      m_log.warn("%s: %s is missing; %%time%% and %%consumption%% will be empty", name(), m_frate);
      m_frate.clear();
    }
    if (!file_util::exists((m_fvoltage = path_battery + "voltage_now"))) {
      m_fvoltage.clear();
      if (from_current && !m_frate.empty()) {
        m_log.warn("%s: %svoltage_now is missing; %%consumption%% will be empty", name(), path_battery);
      }
    }

    m_rate_reader = make_unique<rate_reader>([this]() -> std::optional<unsigned long> {
      if (m_frate.empty()) {
        return std::nullopt;
      }
      auto rate = battery_util::parse_sysfs_value(file_util::contents(m_frate));
      auto now = battery_util::parse_sysfs_value(file_util::contents(m_fcapnow));
      auto full = battery_util::parse_sysfs_value(file_util::contents(m_fcapfull));
      if (!rate || !now || !full) {
        return std::nullopt;
      }
      return battery_util::seconds_remaining(
          *now, *full, *rate, read(*m_state_reader) == battery_util::status::CHARGING);
    });

    m_consumption_reader = make_unique<consumption_reader>([this, from_current]() -> string {
      if (m_frate.empty() || (from_current && m_fvoltage.empty())) {
        return "";
      }
      auto rate = battery_util::parse_sysfs_value(file_util::contents(m_frate));
      std::optional<long long> voltage{0};
      if (from_current) {
        voltage = battery_util::parse_sysfs_value(file_util::contents(m_fvoltage));
      }
      if (!rate || !voltage) {
        return "";
      }
      return battery_util::format_watts(battery_util::consumption_watts(*rate, *voltage, from_current));
    });

    // Load state and capacity level
    m_state = current_state();
    m_percentage = current_percentage();

    // Add formats and elements
    m_formatter->add(FORMAT_CHARGING, TAG_LABEL_CHARGING,
        {TAG_BAR_CAPACITY, TAG_RAMP_CAPACITY, TAG_RAMP_CHARGING, TAG_ANIMATION_CHARGING, TAG_LABEL_CHARGING});
    m_formatter->add(FORMAT_DISCHARGING, TAG_LABEL_DISCHARGING,
        {TAG_BAR_CAPACITY, TAG_RAMP_CAPACITY, TAG_ANIMATION_DISCHARGING, TAG_LABEL_DISCHARGING});
    m_formatter->add_optional(FORMAT_LOW, {TAG_BAR_CAPACITY, TAG_RAMP_CAPACITY, TAG_ANIMATION_LOW, TAG_LABEL_LOW});
    m_formatter->add(FORMAT_FULL, TAG_LABEL_FULL, {TAG_BAR_CAPACITY, TAG_RAMP_CAPACITY, TAG_LABEL_FULL});

    if (m_formatter->has(TAG_ANIMATION_CHARGING, FORMAT_CHARGING)) {
      m_animation_charging = load_animation(m_conf, name(), TAG_ANIMATION_CHARGING);
    }
    if (m_formatter->has(TAG_ANIMATION_DISCHARGING, FORMAT_DISCHARGING)) {
      m_animation_discharging = load_animation(m_conf, name(), TAG_ANIMATION_DISCHARGING);
    }
    if (m_formatter->has(TAG_ANIMATION_LOW, FORMAT_LOW)) {
      m_animation_low = load_animation(m_conf, name(), TAG_ANIMATION_LOW);
    }
    if (m_formatter->has(TAG_BAR_CAPACITY)) {
      m_bar_capacity = load_progressbar(m_bar, m_conf, name(), TAG_BAR_CAPACITY);
    }
    if (m_formatter->has(TAG_RAMP_CAPACITY)) {
      m_ramp_capacity = load_ramp(m_conf, name(), TAG_RAMP_CAPACITY);
    }
    if (m_formatter->has(TAG_RAMP_CHARGING)) {
      m_ramp_charging = load_ramp(m_conf, name(), TAG_RAMP_CHARGING);
    }
    if (m_formatter->has(TAG_LABEL_CHARGING, FORMAT_CHARGING)) {
      m_label_charging = load_optional_label(m_conf, name(), TAG_LABEL_CHARGING, "%percentage%%");
    }
    if (m_formatter->has(TAG_LABEL_DISCHARGING, FORMAT_DISCHARGING)) {
      m_label_discharging = load_optional_label(m_conf, name(), TAG_LABEL_DISCHARGING, "%percentage%%");
    }
    if (m_formatter->has(TAG_LABEL_LOW, FORMAT_LOW)) {
      m_label_low = load_optional_label(m_conf, name(), TAG_LABEL_LOW, "%percentage%%");
    }
    if (m_formatter->has(TAG_LABEL_FULL, FORMAT_FULL)) {
      m_label_full = load_optional_label(m_conf, name(), TAG_LABEL_FULL, "%percentage%%");
    }

    // Create inotify watches
    watch(m_fcapnow, IN_ACCESS);
    watch(m_fstate, IN_ACCESS);

    // Setup time if token is used
    if ((m_label_charging && m_label_charging->has_token("%time%")) ||
        (m_label_discharging && m_label_discharging->has_token("%time%")) ||
        (m_label_low && m_label_low->has_token("%time%"))) {
      if (!m_bar.locale.empty()) {
        setlocale(LC_TIME, m_bar.locale.c_str());
      }
      m_timeformat = m_conf.get(name(), "time-format", "%H:%M:%S"s);
    }
  }

  /**
   * Dispatch the subthread used to update the
   * charging animation when the module is started
   */
  void battery_module::start() {
    this->inotify_module::start();
    // We only start animation thread if there is at least one animation.
    if (m_animation_charging || m_animation_discharging || m_animation_low) {
      m_subthread = thread(&battery_module::subthread, this);
    }
  }

  /**
   * Release wake lock when stopping the module
   */
  void battery_module::teardown() {
    if (m_subthread.joinable()) {
      m_subthread.join();
    }
  }

  /**
   * Idle between polling inotify watches for events.
   *
   * If the defined interval has been reached, trigger a manual
   * poll in case the inotify events aren't fired.
   *
   * This fallback is needed because some systems won't
   * report inotify events for files on sysfs.
   */
  void battery_module::idle() {
    if (m_interval.count() > 0) {
      auto now = chrono::steady_clock::now();
      if (chrono::duration_cast<decltype(m_interval)>(now - m_lastpoll) > m_interval) {
        m_lastpoll = now;
        m_log.info("%s: Polling values (inotify fallback)", name());
        on_event({});
      }
    }

    this->inotify_module::idle();
  }

  /**
   * Update values when tracked files have changed
   */
  bool battery_module::on_event(const inotify_event& event) {
    auto state = current_state();
    auto percentage = current_percentage();

    // Reset timer to avoid unnecessary polling
    m_lastpoll = chrono::steady_clock::now();

    if (event.is_valid) {
      m_log.trace("%s: Inotify event reported for %s", name(), event.filename);

      if (state == m_state && percentage == m_percentage && m_unchanged--) {
        return false;
      }

      m_unchanged = SKIP_N_UNCHANGED;
    }

    m_state = state;
    m_percentage = percentage;

    const auto replace_tokens = [&](label_t& label) {
      if (!label) {
        return;
      }

      label->reset_tokens();
      label->replace_token("%percentage%", to_string(clamp_percentage(m_percentage, m_state)));
      label->replace_token("%percentage_raw%", to_string(m_percentage));
      label->replace_token("%consumption%", current_consumption());

      if (m_state != battery_module::state::FULL && !m_timeformat.empty()) {
        label->replace_token("%time%", current_time());
      }
    };

    replace_tokens(m_label_full);
    replace_tokens(m_label_discharging);
    replace_tokens(m_label_low);
    replace_tokens(m_label_charging);

    return true;
  }

  /**
   * Get the output format based on state
   */
  string battery_module::get_format() const {
    switch (m_state) {
      case battery_module::state::FULL:
        return FORMAT_FULL;
      case battery_module::state::LOW:
        if (m_formatter->has_format(FORMAT_LOW)) {
          return FORMAT_LOW;
        }
        return FORMAT_DISCHARGING;
      case battery_module::state::DISCHARGING:
        return FORMAT_DISCHARGING;
      default:
        return FORMAT_CHARGING;
    }
  }

  /**
   * Generate module output using defined drawtypes
   */
  bool battery_module::build(builder* builder, const string& tag) const {
    if (tag == TAG_ANIMATION_CHARGING) {
      builder->node(m_animation_charging->get());
    } else if (tag == TAG_ANIMATION_DISCHARGING) {
      builder->node(m_animation_discharging->get());
    } else if (tag == TAG_ANIMATION_LOW) {
      builder->node(m_animation_low->get());
    } else if (tag == TAG_BAR_CAPACITY) {
      builder->node(m_bar_capacity->output(clamp_percentage(m_percentage, m_state)));
    } else if (tag == TAG_RAMP_CAPACITY) {
      builder->node(m_ramp_capacity->get_by_percentage_with_borders(m_percentage, m_lowat, m_fullat));
    } else if (tag == TAG_RAMP_CHARGING) {
      builder->node(m_ramp_charging->get_by_percentage_with_borders(m_percentage, m_lowat, m_fullat));
    } else if (tag == TAG_LABEL_CHARGING) {
      builder->node(m_label_charging);
    } else if (tag == TAG_LABEL_DISCHARGING) {
      builder->node(m_label_discharging);
    } else if (tag == TAG_LABEL_LOW) {
      builder->node(m_label_low);
    } else if (tag == TAG_LABEL_FULL) {
      builder->node(m_label_full);
    } else {
      return false;
    }

    return true;
  }

  /**
   * Get the current battery state
   */
  battery_module::state battery_module::current_state() {
    auto charge = read(*m_capacity_reader);
    std::optional<long long> rate;
    if (!m_frate.empty()) {
      rate = battery_util::parse_sysfs_value(file_util::contents(m_frate));
    }
    bool stalled = m_zero_rate.update(rate, charge, chrono::steady_clock::now());
    return battery_util::battery_state(read(*m_state_reader), charge, m_fullat, m_lowat, stalled);
  }

  /**
   * Get the current capacity level
   */
  int battery_module::current_percentage() {
    return read(*m_capacity_reader);
  }

  int battery_module::clamp_percentage(int percentage, state state) const {
    if (state == battery_module::state::FULL && percentage >= m_fullat) {
      return 100;
    }
    return percentage;
  }

  /**
   * Get the current power consumption
   */
  string battery_module::current_consumption() {
    return read(*m_consumption_reader);
  }

  /**
   * Get estimate of remaining time until fully dis-/charged
   */
  string battery_module::current_time() {
    struct tm t {
      0, 0, 0, 0, 0, 0, 0, 0, 0, 0, nullptr
    };

    auto seconds = read(*m_rate_reader);
    if (!seconds) {
      return "";
    }
    chrono::seconds sec{*seconds};
    if (sec.count() > 0) {
      t.tm_hour = chrono::duration_cast<chrono::hours>(sec).count();
      sec -= chrono::seconds{3600 * t.tm_hour};
      t.tm_min = chrono::duration_cast<chrono::minutes>(sec).count();
      sec -= chrono::seconds{60 * t.tm_min};
      t.tm_sec = chrono::duration_cast<chrono::seconds>(sec).count();
    }

    char buffer[256]{0};
    strftime(buffer, sizeof(buffer), m_timeformat.c_str(), &t);
    return {buffer};
  }

  /**
   * Subthread runner that emits update events to refresh <animation-charging>
   * or <animation-discharging> in case they are used. Note, that it is ok to
   * use a single thread, because the two animations are never shown at the
   * same time.
   */
  void battery_module::subthread() {
    m_log.trace("%s: Start of subthread", name());

    while (running()) {
      auto now = chrono::steady_clock::now();
      auto framerate = 1000U; // milliseconds
      if (m_state == battery_module::state::CHARGING && m_animation_charging) {
        m_animation_charging->increment();
        broadcast();
        framerate = m_animation_charging->framerate();
      } else if (m_state == battery_module::state::DISCHARGING && m_animation_discharging) {
        m_animation_discharging->increment();
        broadcast();
        framerate = m_animation_discharging->framerate();
      } else if (m_state == battery_module::state::LOW && m_animation_low) {
        m_animation_low->increment();
        broadcast();
        framerate = m_animation_low->framerate();
      }

      // We don't count the the first part of the loop to be as close as possible to the framerate.
      now += chrono::milliseconds(framerate);
      this_thread::sleep_until(now);
    }

    m_log.trace("%s: End of subthread", name());
  }
} // namespace modules

POLYBAR_NS_END
