#pragma once

#include <deque>
#include <mutex>

#include "common.hpp"
#include "components/config.hpp"
#include "drawtypes/label.hpp"
#include "drawtypes/ramp.hpp"

POLYBAR_NS

namespace drawtypes {
  /**
   * A history graph (`<graph-load>`, `<graph-used>`): the last N samples, oldest
   * first, each drawn with the ramp level of its own value, so a ramp whose
   * levels have their own colors colors each sample by its value. Slots without
   * a sample yet show the empty label, or nothing when it is not set.
   *
   * Config, for NAME = graph-load:
   *   NAME-0..N        the levels, as a ramp (NAME-N-foreground, -weight, ...)
   *   NAME-history     the number of samples (default 8)
   *   NAME-empty       the label of a slot without a sample (optional)
   *   NAME-spacing     the space between samples (default 0)
   */
  class graph : public non_copyable_mixin {
   public:
    graph(ramp_t levels, label_t empty, size_t history, spacing_val spacing);

    /// Adds a sample (a percentage, 0-100), dropping the oldest beyond the history
    void push(float percentage);

    /// The samples, oldest first (at most history of them)
    vector<float> samples() const;

    /// One label per slot, oldest first: the empty label (or nullptr) for slots without a sample
    vector<label_t> labels() const;

    size_t history() const;
    spacing_val spacing() const;

   protected:
    ramp_t m_levels;
    label_t m_empty;
    size_t m_history;
    spacing_val m_spacing;

    mutable std::mutex m_mutex;
    std::deque<float> m_samples;
  };

  using graph_t = shared_ptr<graph>;

  graph_t load_graph(const config& conf, const string& section, string name);
} // namespace drawtypes

POLYBAR_NS_END
