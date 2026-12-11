#pragma once

#include <vector>

#include "common.hpp"

POLYBAR_NS

namespace tags {
  /// What is shown of a shrinkable region (%{S}), in pixels from where it starts as drawn whole
  struct shrink_window {
    /// the part of it shown
    double from;
    double to;
    /// the width of the ellipsis before and after that part; 0 for none
    double lead;
    double tail;

    /// the width the region takes
    double width() const;

    /// where a point of the whole region ends up: a hidden one at the nearest end
    double map(double x) const;
  };

  /**
   * The part of a region of total pixels to show in at most width pixels, cut
   * only at edges (where its characters start and end), with an ellipsis of
   * dots pixels at each cut. keep is a point to show, about two thirds in;
   * without one (negative) the end is cut.
   */
  shrink_window fit_shrink_window(double total, double width, double dots, double keep, std::vector<double> edges);
} // namespace tags

POLYBAR_NS_END
