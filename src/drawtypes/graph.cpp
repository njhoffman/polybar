#include "drawtypes/graph.hpp"

#include <algorithm>

#include "errors.hpp"
#include "utils/string.hpp"

POLYBAR_NS

namespace drawtypes {
  graph::graph(ramp_t levels, label_t empty, size_t history, spacing_val spacing)
      : m_levels(move(levels)), m_empty(move(empty)), m_history(std::max<size_t>(history, 1)), m_spacing(spacing) {}

  void graph::push(float percentage) {
    std::lock_guard<std::mutex> guard(m_mutex);
    m_samples.push_back(std::min(100.0f, std::max(0.0f, percentage)));
    while (m_samples.size() > m_history) {
      m_samples.pop_front();
    }
  }

  vector<float> graph::samples() const {
    std::lock_guard<std::mutex> guard(m_mutex);
    return vector<float>(m_samples.begin(), m_samples.end());
  }

  vector<label_t> graph::labels() const {
    auto values = samples();
    vector<label_t> out;
    for (size_t i = values.size(); i < m_history; i++) {
      out.push_back(m_empty);
    }
    for (float v : values) {
      out.push_back(m_levels->get_by_percentage(v));
    }
    return out;
  }

  size_t graph::history() const {
    return m_history;
  }

  spacing_val graph::spacing() const {
    return m_spacing;
  }

  graph_t load_graph(const config& conf, const string& section, string name) {
    name = string_util::ltrim(string_util::rtrim(move(name), '>'), '<');
    auto levels = load_ramp(conf, section, name);
    if (!*levels) {
      throw application_error("The " + section + " " + name + " has no levels (" + name + "-0, ...)");
    }
    label_t empty;
    if (conf.has(section, name + "-empty")) {
      empty = load_optional_label(conf, section, name + "-empty");
    }
    auto history = conf.get<size_t>(section, name + "-history", 8);
    auto spacing = conf.get(section, name + "-spacing", ZERO_SPACE);
    return std::make_shared<graph>(move(levels), move(empty), history, spacing);
  }
} // namespace drawtypes

POLYBAR_NS_END
