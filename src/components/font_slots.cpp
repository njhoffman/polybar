#include "components/font_slots.hpp"

#include <algorithm>
#include <cctype>

#include "components/config.hpp"
#include "components/logger.hpp"

POLYBAR_NS

namespace font_slots {
  bool is_index(const string& value) {
    return !value.empty() &&
           std::all_of(value.begin(), value.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)); });
  }

  vector<string> names(const vector<string>& keys) {
    vector<string> out;
    for (const auto& key : keys) {
      if (key.size() > 5 && key.compare(0, 5, "font-") == 0 && !is_index(key.substr(5))) {
        out.push_back(key.substr(5));
      }
    }
    return out;
  }

  std::map<string, int> indexes(size_t numbered, const vector<string>& names) {
    std::map<string, int> out;
    int next = static_cast<int>(std::max<size_t>(numbered, 1)) + 1;
    for (const auto& name : names) {
      if (out.emplace(name, next).second) {
        next++;
      }
    }
    return out;
  }

  std::map<string, int> of(const config& conf) {
    const string& bar = conf.section();
    return indexes(conf.get_list<string>(bar, "font", {}).size(), names(conf.keys(bar)));
  }

  int resolve(const std::map<string, int>& slots, const string& value) {
    if (value.empty()) {
      return 0;
    }
    if (is_index(value)) {
      try {
        return std::stoi(value);
      } catch (const std::out_of_range&) {
        return -1;
      }
    }
    auto it = slots.find(value);
    return it == slots.end() ? -1 : it->second;
  }

  int index_of(const config& conf, const string& value) {
    int index = resolve(of(conf), value);
    if (index < 0) {
      logger::make().warn(
          "%s has no font-%s; using the default font (named fonts: font-NAME = PATTERN in the bar's section)",
          conf.section(), value);
      return 0;
    }
    return index;
  }
} // namespace font_slots

POLYBAR_NS_END
