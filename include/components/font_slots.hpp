#pragma once

#include <map>

#include "common.hpp"

POLYBAR_NS

class config;

/**
 * Named fonts: a bar's `font-NAME = PATTERN;OFFSET` keys (NAME not a number)
 * load after its numbered fonts, so `%{T:NAME}`, `label-font = NAME` and
 * `format-font = NAME` mean the same font in every bar that names it, at
 * whatever index each bar gives it.
 */
namespace font_slots {
  /// The NAMEs of the `font-NAME` keys among keys, in the order given
  vector<string> names(const vector<string>& keys);

  /**
   * NAME to its `%{T}` index: after the numbered fonts (count of them; the
   * renderer's fallback font when 0), in the order of names
   */
  std::map<string, int> indexes(size_t numbered, const vector<string>& names);

  /// The bar section's named fonts and their indexes
  std::map<string, int> of(const config& conf);

  /// Whether value is a font index (digits) rather than a name
  bool is_index(const string& value);

  /**
   * The `%{T}` index value means: its number, or the index of the font it
   * names; -1 for a name the bar does not define
   */
  int resolve(const std::map<string, int>& slots, const string& value);

  /**
   * The font index a `*-font` key's value means in conf's bar: 0 (the default
   * font, with a warning) for a name the bar does not define
   */
  int index_of(const config& conf, const string& value);
} // namespace font_slots

POLYBAR_NS_END
