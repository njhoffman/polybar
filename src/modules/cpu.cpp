#include "modules/cpu.hpp"

#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <istream>

#include "drawtypes/label.hpp"
#include "drawtypes/progressbar.hpp"
#include "drawtypes/graph.hpp"
#include "drawtypes/ramp.hpp"
#include "modules/meta/base.inl"
#include "utils/math.hpp"
#include "utils/string.hpp"

POLYBAR_NS

namespace modules {
  template class module<cpu_module>;

  namespace cpu_util {
    std::optional<cpu_time> parse_stat_line(const string& line) {
      auto cols = string_util::split(line, ' ');
      // "cpuN" and at least user, nice, system and idle
      if (cols.size() < 5 || cols[0].compare(0, 3, "cpu") != 0) {
        return std::nullopt;
      }
      cpu_time t;
      unsigned long long* order[] = {&t.user, &t.nice, &t.system, &t.idle, &t.iowait, &t.irq, &t.softirq, &t.steal};
      for (size_t i = 0; i < sizeof(order) / sizeof(order[0]) && i + 1 < cols.size(); ++i) {
        const string& col = cols[i + 1];
        if (col.empty() || col.find_first_not_of("0123456789") != string::npos) {
          return std::nullopt;
        }
        errno = 0;
        *order[i] = std::strtoull(col.c_str(), nullptr, 10);
        if (errno == ERANGE) {
          return std::nullopt;
        }
      }
      return t;
    }

    float load_percentage(const cpu_time& prev, const cpu_time& now) {
      auto delta = [](unsigned long long before, unsigned long long after) {
        return after > before ? after - before : 0ULL;
      };
      auto busy = delta(prev.user, now.user) + delta(prev.nice, now.nice) + delta(prev.system, now.system) +
                  delta(prev.irq, now.irq) + delta(prev.softirq, now.softirq) + delta(prev.steal, now.steal);
      auto idle = delta(prev.idle, now.idle) + delta(prev.iowait, now.iowait);
      if (busy + idle == 0) {
        return 0;
      }
      return math_util::cap<float>(100.0f * static_cast<float>(busy) / static_cast<float>(busy + idle), 0, 100);
    }
  } // namespace cpu_util

  cpu_module::cpu_module(const bar_settings& bar, string name_, const config& config)
      : timer_module<cpu_module>(bar, move(name_), config) {
    set_interval(1s);
    m_totalwarn = m_conf.get(name(), "warn-percentage", m_totalwarn);
    m_ramp_padding = m_conf.get(name(), "ramp-coreload-spacing", m_ramp_padding);

    m_formatter->add(
        DEFAULT_FORMAT, TAG_LABEL, {TAG_LABEL, TAG_BAR_LOAD, TAG_RAMP_LOAD, TAG_RAMP_LOAD_PER_CORE, TAG_GRAPH_LOAD});
    m_formatter->add_optional(
        FORMAT_WARN, {TAG_LABEL_WARN, TAG_BAR_LOAD, TAG_RAMP_LOAD, TAG_RAMP_LOAD_PER_CORE, TAG_GRAPH_LOAD});

    // warmup cpu times
    read_values();
    read_values();

    if (m_formatter->has(TAG_LABEL)) {
      m_label = load_optional_label(m_conf, name(), TAG_LABEL, "%percentage%%");
    }
    if (m_formatter->has(TAG_LABEL_WARN)) {
      m_labelwarn = load_optional_label(m_conf, name(), TAG_LABEL_WARN, "%percentage%%");
    }
    if (m_formatter->has(TAG_BAR_LOAD)) {
      m_barload = load_progressbar(m_bar, m_conf, name(), TAG_BAR_LOAD);
    }
    if (m_formatter->has(TAG_RAMP_LOAD)) {
      m_rampload = load_ramp(m_conf, name(), TAG_RAMP_LOAD);
    }
    if (m_formatter->has(TAG_RAMP_LOAD_PER_CORE)) {
      m_rampload_core = load_ramp(m_conf, name(), TAG_RAMP_LOAD_PER_CORE);
    }
    if (m_formatter->has(TAG_GRAPH_LOAD)) {
      m_graphload = load_graph(m_conf, name(), TAG_GRAPH_LOAD);
    }
  }

  bool cpu_module::update() {
    if (!read_values()) {
      return false;
    }

    m_total = 0.0f;
    m_load.clear();

    auto cores_n = m_cputimes.size();
    if (!cores_n) {
      return false;
    }

    vector<string> percentage_cores;
    for (size_t i = 0; i < cores_n; i++) {
      auto load = get_load(i);
      m_total += load;
      m_load.emplace_back(load);

      if (m_label || m_labelwarn) {
        percentage_cores.emplace_back(to_string(static_cast<int>(load + 0.5)));
      }
    }

    m_total = m_total / static_cast<float>(cores_n);
    if (m_graphload) {
      m_graphload->push(m_total);
    }

    const auto replace_tokens = [&](label_t& label) {
      label->reset_tokens();
      label->replace_token("%percentage%", to_string(static_cast<int>(m_total + 0.5)));
      label->replace_token(
          "%percentage-sum%", to_string(static_cast<int>(m_total * static_cast<float>(cores_n) + 0.5)));
      label->replace_token("%percentage-cores%", string_util::join(percentage_cores, "% ") + "%");

      for (size_t i = 0; i < percentage_cores.size(); i++) {
        label->replace_token("%percentage-core" + to_string(i + 1) + "%", percentage_cores[i]);
      }
    };

    if (m_label) {
      replace_tokens(m_label);
    }
    if (m_labelwarn) {
      replace_tokens(m_labelwarn);
    }

    return true;
  }

  string cpu_module::get_format() const {
    if (m_total >= m_totalwarn && m_formatter->has_format(FORMAT_WARN)) {
      return FORMAT_WARN;
    } else {
      return DEFAULT_FORMAT;
    }
  }

  bool cpu_module::build(builder* builder, const string& tag) const {
    if (tag == TAG_LABEL) {
      builder->node(m_label);
    } else if (tag == TAG_LABEL_WARN) {
      builder->node(m_labelwarn);
    } else if (tag == TAG_BAR_LOAD) {
      builder->node(m_barload->output(m_total));
    } else if (tag == TAG_RAMP_LOAD) {
      builder->node(m_rampload->get_by_percentage_with_borders(m_total, 0.0f, m_totalwarn));
    } else if (tag == TAG_RAMP_LOAD_PER_CORE) {
      auto i = 0;
      for (auto&& load : m_load) {
        if (i++ > 0) {
          builder->spacing(m_ramp_padding);
        }
        builder->node(m_rampload_core->get_by_percentage_with_borders(load, 0.0f, m_totalwarn));
      }
      builder->node(builder->flush());
    } else if (tag == TAG_GRAPH_LOAD) {
      builder->node(*m_graphload);
    } else {
      return false;
    }
    return true;
  }

  bool cpu_module::read_values() {
    m_cputimes_prev.swap(m_cputimes);
    m_cputimes.clear();

    try {
      std::ifstream in(PATH_CPU_INFO);
      string str;

      while (std::getline(in, str) && str.compare(0, 3, "cpu") == 0) {
        // skip line with accumulated value
        if (str.compare(0, 4, "cpu ") == 0) {
          continue;
        }

        auto parsed = cpu_util::parse_stat_line(str);
        if (!parsed) {
          m_log.err("%s: Unexpected line in %s: %s", name(), PATH_CPU_INFO, str);
          m_cputimes.clear();
          return false;
        }
        m_cputimes.emplace_back(make_unique<cpu_time>(*parsed));
      }
    } catch (const std::ios_base::failure& e) {
      m_log.err("Failed to read CPU values (what: %s)", e.what());
    }

    return !m_cputimes.empty();
  }

  float cpu_module::get_load(size_t core) const {
    if (m_cputimes.empty() || m_cputimes_prev.empty()) {
      return 0;
    } else if (core >= m_cputimes.size() || core >= m_cputimes_prev.size()) {
      return 0;
    }

    return cpu_util::load_percentage(*m_cputimes_prev[core], *m_cputimes[core]);
  }
}  // namespace modules

POLYBAR_NS_END
