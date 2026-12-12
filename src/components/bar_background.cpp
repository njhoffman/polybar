#include "components/bar_background.hpp"

#include <cmath>

#include "utils/math.hpp"

POLYBAR_NS

namespace bar_background {
  std::optional<bool> parse_direction(const string& name) {
    if (name == "vertical") {
      return false;
    }
    if (name == "horizontal") {
      return true;
    }
    return std::nullopt;
  }

  style normalize(style s) {
    if (s.steps.size() == 1) {
      s.color = s.steps[0];
      s.steps.clear();
    }
    return s;
  }

  rgba fade(const rgba& color, double opacity) {
    if (opacity >= 1.0 || !color.has_color()) {
      return color;
    }
    auto alpha = static_cast<uint32_t>(std::lround(color.alpha_i() * math_util::cap(opacity, 0.0, 1.0)));
    return rgba{(alpha << 24) | (color.value() & 0x00FFFFFF), color.get_type()};
  }

  style inactive(const style& active, const std::optional<rgba>& color, const vector<rgba>& steps,
      std::optional<bool> horizontal, double opacity) {
    style result{active};
    if (!steps.empty()) {
      result.steps = steps;
      result.color = steps[0];
    } else if (color) {
      result.steps.clear();
      result.color = *color;
    }
    result.horizontal = horizontal.value_or(active.horizontal);
    result.color = fade(result.color, opacity);
    for (auto& step : result.steps) {
      step = fade(step, opacity);
    }
    return normalize(result);
  }
}  // namespace bar_background

POLYBAR_NS_END
