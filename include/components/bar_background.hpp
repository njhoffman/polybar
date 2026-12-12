#pragma once

#include <optional>

#include "common.hpp"
#include "utils/color.hpp"

POLYBAR_NS

/**
 * A bar's background: one color, or gradient stops (color is then the first
 * stop) drawn top to bottom or left to right
 */
namespace bar_background {
  struct style {
    rgba color{0xFF000000};
    vector<rgba> steps{};
    bool horizontal{false};
  };

  /// steps of a single stop as a solid color (a gradient needs two)
  style normalize(style s);

  /// A gradient direction's name: vertical (false), horizontal (true), else none
  std::optional<bool> parse_direction(const string& name);

  /// color with its alpha multiplied by opacity (0.0-1.0)
  rgba fade(const rgba& color, double opacity);

  /**
   * The background of a bar whose monitor is not the active one: the
   * inactive-background-N stops, else inactive-background, else the active
   * background (color and steps), drawn in direction (the active one when
   * unset), its alpha multiplied by opacity
   */
  style inactive(const style& active, const std::optional<rgba>& color, const vector<rgba>& steps,
      std::optional<bool> horizontal, double opacity);
}  // namespace bar_background

POLYBAR_NS_END
