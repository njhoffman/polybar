#include "tags/shrink.hpp"

#include <algorithm>

POLYBAR_NS

namespace tags {
  double shrink_window::width() const {
    return lead + (to - from) + tail;
  }

  double shrink_window::map(double x) const {
    if (x <= from) {
      return 0;
    }
    if (x >= to) {
      return width();
    }
    return lead + x - from;
  }

  shrink_window fit_shrink_window(double total, double width, double dots, double keep, std::vector<double> edges) {
    if (total <= width) {
      return {0, total, 0, 0};
    }
    if (width < dots) {
      return {0, 0, 0, 0};
    }

    // the window in the whole region, ellipses included
    double start = 0;
    if (keep >= 0) {
      start = std::max(0.0, std::min(keep - width * 2 / 3, total - width));
    }
    bool head = start > 0;
    bool tail = start + width < total;
    if (head && tail && width < 2 * dots) {
      tail = false;
    }

    double first = head ? start + dots : 0;
    double last = start + width - (tail ? dots : 0);
    edges.push_back(0);
    edges.push_back(total);
    std::sort(edges.begin(), edges.end());

    double from = *std::lower_bound(edges.begin(), edges.end() - 1, first);
    double to = *(std::upper_bound(edges.begin() + 1, edges.end(), last) - 1);
    return {from, std::max(from, to), head ? dots : 0, tail ? dots : 0};
  }
} // namespace tags

POLYBAR_NS_END
