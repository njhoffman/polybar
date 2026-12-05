#include <algorithm>
#include <fstream>
#include <iomanip>
#include <istream>
#include <map>

#include "drawtypes/graph.hpp"
#include "drawtypes/label.hpp"
#include "drawtypes/progressbar.hpp"
#include "drawtypes/ramp.hpp"
#include "modules/memory.hpp"
#include "utils/math.hpp"

#include "modules/meta/base.inl"

POLYBAR_NS

namespace modules {
  template class module<memory_module>;

  memory_module::memory_module(const bar_settings& bar, string name_, const config& config)
      : timer_module<memory_module>(bar, move(name_), config) {
    set_interval(1s);
    m_perc_memused_warn = m_conf.get(name(), "warn-percentage", 90);

    m_formatter->add(DEFAULT_FORMAT, TAG_LABEL, {TAG_LABEL, TAG_BAR_USED, TAG_BAR_FREE, TAG_RAMP_USED, TAG_RAMP_FREE,
                                                 TAG_BAR_SWAP_USED, TAG_BAR_SWAP_FREE, TAG_RAMP_SWAP_USED, TAG_RAMP_SWAP_FREE,
                                                 TAG_GRAPH_USED, TAG_GRAPH_SWAP_USED});
    m_formatter->add_optional(FORMAT_WARN, {TAG_LABEL_WARN, TAG_BAR_USED, TAG_BAR_FREE, TAG_RAMP_USED, TAG_RAMP_FREE,
                                                 TAG_BAR_SWAP_USED, TAG_BAR_SWAP_FREE, TAG_RAMP_SWAP_USED, TAG_RAMP_SWAP_FREE,
                                                 TAG_GRAPH_USED, TAG_GRAPH_SWAP_USED});

    if (m_formatter->has(TAG_LABEL)) {
      m_label = load_optional_label(m_conf, name(), TAG_LABEL, "%percentage_used%%");
    }
    if (m_formatter->has(TAG_LABEL_WARN)) {
      m_labelwarn = load_optional_label(m_conf, name(), TAG_LABEL_WARN, "%percentage_used%%");
    }
    if (m_formatter->has(TAG_BAR_USED)) {
      m_bar_memused = load_progressbar(m_bar, m_conf, name(), TAG_BAR_USED);
    }
    if (m_formatter->has(TAG_BAR_FREE)) {
      m_bar_memfree = load_progressbar(m_bar, m_conf, name(), TAG_BAR_FREE);
    }
    if(m_formatter->has(TAG_RAMP_USED)) {
      m_ramp_memused = load_ramp(m_conf, name(), TAG_RAMP_USED);
    }
    if(m_formatter->has(TAG_RAMP_FREE)) {
      m_ramp_memfree = load_ramp(m_conf, name(), TAG_RAMP_FREE);
    }
    if (m_formatter->has(TAG_BAR_SWAP_USED)) {
      m_bar_swapused = load_progressbar(m_bar, m_conf, name(), TAG_BAR_SWAP_USED);
    }
    if (m_formatter->has(TAG_BAR_SWAP_FREE)) {
      m_bar_swapfree = load_progressbar(m_bar, m_conf, name(), TAG_BAR_SWAP_FREE);
    }
    if(m_formatter->has(TAG_RAMP_SWAP_USED)) {
      m_ramp_swapused = load_ramp(m_conf, name(), TAG_RAMP_SWAP_USED);
    }
    if(m_formatter->has(TAG_RAMP_SWAP_FREE)) {
      m_ramp_swapfree = load_ramp(m_conf, name(), TAG_RAMP_SWAP_FREE);
    }
    if (m_formatter->has(TAG_GRAPH_USED)) {
      m_graph_memused = load_graph(m_conf, name(), TAG_GRAPH_USED);
    }
    if (m_formatter->has(TAG_GRAPH_SWAP_USED)) {
      m_graph_swapused = load_graph(m_conf, name(), TAG_GRAPH_SWAP_USED);
    }
  }

  namespace memory_util {
    std::map<string, unsigned long long> parse_meminfo(std::istream& in) {
      std::map<string, unsigned long long> parsed;
      string line;
      while (std::getline(in, line)) {
        size_t sep_off = line.find(':');
        if (sep_off == string::npos) {
          continue;
        }
        // 0-9: the old scan started at the first non-zero digit, so a field of 0
        // was skipped (and a MemAvailable of 0 read as missing)
        size_t value_off = line.find_first_of("0123456789", sep_off);
        if (value_off == string::npos) {
          continue;
        }
        parsed[line.substr(0, sep_off)] = std::strtoull(&line[value_off], nullptr, 10);
      }
      return parsed;
    }

    meminfo summarize(const std::map<string, unsigned long long>& parsed) {
      const auto get = [&](const char* key) {
        auto it = parsed.find(key);
        return it == parsed.end() ? 0ULL : it->second;
      };
      meminfo m;
      m.total = get("MemTotal");
      m.swap_total = get("SwapTotal");
      m.swap_free = std::min(get("SwapFree"), m.swap_total);

      // newer kernels (3.4+) have an accurate available memory field,
      // see https://git.kernel.org/cgit/linux/kernel/git/torvalds/linux.git/commit/?id=34e431b0ae398fc54ea69ff85ec700722c9da773
      // for details
      if (parsed.count("MemAvailable")) {
        m.available = get("MemAvailable");
      } else {
        // old kernel; give a best-effort approximation of available memory
        unsigned long long sum = get("MemFree") + get("Buffers") + get("Cached") + get("SReclaimable");
        unsigned long long shmem = get("Shmem");
        m.available = sum > shmem ? sum - shmem : 0;
      }
      m.available = std::min(m.available, m.total);
      return m;
    }

    int percentage(unsigned long long part, unsigned long long total) {
      if (total == 0) {
        return 0;
      }
      return math_util::percentage<double, int>(static_cast<double>(part), 0.0, static_cast<double>(total));
    }
  } // namespace memory_util

  bool memory_module::update() {
    meminfo m;
    try {
      std::ifstream in(PATH_MEMORY_INFO);
      m = memory_util::summarize(memory_util::parse_meminfo(in));
    } catch (const std::exception& err) {
      m_log.err("Failed to read memory values (what: %s)", err.what());
    }
    const unsigned long long kb_total = m.total;
    const unsigned long long kb_avail = m.available;
    const unsigned long long kb_swap_total = m.swap_total;
    const unsigned long long kb_swap_free = m.swap_free;

    m_perc_memfree = memory_util::percentage(kb_avail, kb_total);
    m_perc_memused = kb_total == 0 ? 0 : 100 - m_perc_memfree;
    m_perc_swap_free = memory_util::percentage(kb_swap_free, kb_swap_total);
    m_perc_swap_used = kb_swap_total == 0 ? 0 : 100 - m_perc_swap_free;
    if (m_graph_memused) {
      m_graph_memused->push(m_perc_memused);
    }
    if (m_graph_swapused) {
      m_graph_swapused->push(m_perc_swap_used);
    }

    // replace tokens
    const auto replace_tokens = [&](label_t& label) {
      label->reset_tokens();
      label->replace_token("%gb_used%", string_util::filesize_gib(kb_total - kb_avail, 2, m_bar.locale));
      label->replace_token("%gb_free%", string_util::filesize_gib(kb_avail, 2, m_bar.locale));
      label->replace_token("%gb_total%", string_util::filesize_gib(kb_total, 2, m_bar.locale));
      label->replace_token("%mb_used%", string_util::filesize_mib(kb_total - kb_avail, 0, m_bar.locale));
      label->replace_token("%mb_free%", string_util::filesize_mib(kb_avail, 0, m_bar.locale));
      label->replace_token("%mb_total%", string_util::filesize_mib(kb_total, 0, m_bar.locale));
      label->replace_token("%percentage_used%", to_string(m_perc_memused));
      label->replace_token("%percentage_free%", to_string(m_perc_memfree));
      label->replace_token("%percentage_swap_used%", to_string(m_perc_swap_used));
      label->replace_token("%percentage_swap_free%", to_string(m_perc_swap_free));
      label->replace_token("%mb_swap_total%", string_util::filesize_mib(kb_swap_total, 0, m_bar.locale));
      label->replace_token("%mb_swap_free%", string_util::filesize_mib(kb_swap_free, 0, m_bar.locale));
      label->replace_token("%mb_swap_used%", string_util::filesize_mib(kb_swap_total - kb_swap_free, 0, m_bar.locale));
      label->replace_token("%gb_swap_total%", string_util::filesize_gib(kb_swap_total, 2, m_bar.locale));
      label->replace_token("%gb_swap_free%", string_util::filesize_gib(kb_swap_free, 2, m_bar.locale));
      label->replace_token("%gb_swap_used%", string_util::filesize_gib(kb_swap_total - kb_swap_free, 2, m_bar.locale));
      label->replace_token("%used%", string_util::filesize_gib_mib(kb_total - kb_avail, 0, 2, m_bar.locale));
      label->replace_token("%free%", string_util::filesize_gib_mib(kb_avail, 0, 2, m_bar.locale));
      label->replace_token("%total%", string_util::filesize_gib_mib(kb_total, 0, 2, m_bar.locale));
      label->replace_token("%swap_total%", string_util::filesize_gib_mib(kb_swap_total, 0, 2, m_bar.locale));
      label->replace_token("%swap_free%", string_util::filesize_gib_mib(kb_swap_free, 0, 2, m_bar.locale));
      label->replace_token("%swap_used%", string_util::filesize_gib_mib(kb_swap_total - kb_swap_free, 0, 2, m_bar.locale));
    };

    if (m_label) {
      replace_tokens(m_label);
    }

    if (m_labelwarn) {
      replace_tokens(m_labelwarn);
    }

    return true;
  }

  string memory_module::get_format() const {
    if (m_perc_memused>= m_perc_memused_warn && m_formatter->has_format(FORMAT_WARN)) {
      return FORMAT_WARN;
    } else {
      return DEFAULT_FORMAT;
    }
  }

  bool memory_module::build(builder* builder, const string& tag) const {
    if (tag == TAG_BAR_USED) {
      builder->node(m_bar_memused->output(m_perc_memused));
    } else if (tag == TAG_BAR_FREE) {
      builder->node(m_bar_memfree->output(m_perc_memfree));
    } else if (tag == TAG_LABEL) {
      builder->node(m_label);
    } else if (tag == TAG_LABEL_WARN) {
      builder->node(m_labelwarn);
    } else if (tag == TAG_RAMP_FREE) {
      builder->node(m_ramp_memfree->get_by_percentage_with_borders(m_perc_memfree, 0, m_perc_memused_warn));
    } else if (tag == TAG_RAMP_USED) {
      builder->node(m_ramp_memused->get_by_percentage_with_borders(m_perc_memused, 0, m_perc_memused_warn));
    } else if (tag == TAG_BAR_SWAP_USED) {
      builder->node(m_bar_swapused->output(m_perc_swap_used));
    } else if (tag == TAG_BAR_SWAP_FREE) {
      builder->node(m_bar_swapfree->output(m_perc_swap_free));
    } else if (tag == TAG_RAMP_SWAP_FREE) {
      builder->node(m_ramp_swapfree->get_by_percentage_with_borders(m_perc_swap_free, 0, m_perc_memused_warn));
    } else if (tag == TAG_RAMP_SWAP_USED) {
      builder->node(m_ramp_swapused->get_by_percentage_with_borders(m_perc_swap_used, 0, m_perc_memused_warn));
    } else if (tag == TAG_GRAPH_USED) {
      builder->node(*m_graph_memused);
    } else if (tag == TAG_GRAPH_SWAP_USED) {
      builder->node(*m_graph_swapused);
    } else {
      return false;
    }
    return true;
  }
}

POLYBAR_NS_END
