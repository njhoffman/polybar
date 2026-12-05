#include "cairo/utils.hpp"

#include <map>

POLYBAR_NS

namespace cairo {
namespace utils {

  // implementation : device_lock {{{

  device_lock::device_lock(cairo_device_t* device) {
    auto status = cairo_device_acquire(device);
    if (status == CAIRO_STATUS_SUCCESS) {
      m_device = device;
    }
  }
  device_lock::~device_lock() {
    cairo_device_release(m_device);
  }
  device_lock::operator bool() const {
    return m_device != nullptr;
  }
  device_lock::operator cairo_device_t*() const {
    return m_device;
  }

  // }}}
  // implementation : ft_face_lock {{{

  ft_face_lock::ft_face_lock(cairo_scaled_font_t* font) : m_font(font) {
    m_face = cairo_ft_scaled_font_lock_face(m_font);
  }
  ft_face_lock::~ft_face_lock() {
    cairo_ft_scaled_font_unlock_face(m_font);
  }
  ft_face_lock::operator FT_Face() const {
    return m_face;
  }

  // }}}

  /**
   * @see <cairo/cairo.h>
   */
  cairo_operator_t str2operator(const string& mode, cairo_operator_t fallback) {
    if (mode.empty()) {
      return fallback;
    }
    static std::map<string, cairo_operator_t> modes;
    if (modes.empty()) {
      modes["clear"s] = CAIRO_OPERATOR_CLEAR;
      modes["source"s] = CAIRO_OPERATOR_SOURCE;
      modes["over"s] = CAIRO_OPERATOR_OVER;
      modes["in"s] = CAIRO_OPERATOR_IN;
      modes["out"s] = CAIRO_OPERATOR_OUT;
      modes["atop"s] = CAIRO_OPERATOR_ATOP;
      modes["dest"s] = CAIRO_OPERATOR_DEST;
      modes["dest-over"s] = CAIRO_OPERATOR_DEST_OVER;
      modes["dest-in"s] = CAIRO_OPERATOR_DEST_IN;
      modes["dest-out"s] = CAIRO_OPERATOR_DEST_OUT;
      modes["dest-atop"s] = CAIRO_OPERATOR_DEST_ATOP;
      modes["xor"s] = CAIRO_OPERATOR_XOR;
      modes["add"s] = CAIRO_OPERATOR_ADD;
      modes["saturate"s] = CAIRO_OPERATOR_SATURATE;
      modes["multiply"s] = CAIRO_OPERATOR_MULTIPLY;
      modes["screen"s] = CAIRO_OPERATOR_SCREEN;
      modes["overlay"s] = CAIRO_OPERATOR_OVERLAY;
      modes["darken"s] = CAIRO_OPERATOR_DARKEN;
      modes["lighten"s] = CAIRO_OPERATOR_LIGHTEN;
      modes["color-dodge"s] = CAIRO_OPERATOR_COLOR_DODGE;
      modes["color-burn"s] = CAIRO_OPERATOR_COLOR_BURN;
      modes["hard-light"s] = CAIRO_OPERATOR_HARD_LIGHT;
      modes["soft-light"s] = CAIRO_OPERATOR_SOFT_LIGHT;
      modes["difference"s] = CAIRO_OPERATOR_DIFFERENCE;
      modes["exclusion"s] = CAIRO_OPERATOR_EXCLUSION;
      modes["hsl-hue"s] = CAIRO_OPERATOR_HSL_HUE;
      modes["hsl-saturation"s] = CAIRO_OPERATOR_HSL_SATURATION;
      modes["hsl-color"s] = CAIRO_OPERATOR_HSL_COLOR;
      modes["hsl-luminosity"s] = CAIRO_OPERATOR_HSL_LUMINOSITY;
    }
    auto it = modes.find(mode);
    return it != modes.end() ? it->second : fallback;
  }

  vector<size_t> font_order(size_t count, int preferred) {
    vector<size_t> order;
    order.reserve(count);
    bool in_range = preferred > 0 && static_cast<size_t>(preferred) <= count;
    if (in_range) {
      order.push_back(preferred - 1);
    }
    for (size_t i = 0; i < count; i++) {
      if (!in_range || i != static_cast<size_t>(preferred - 1)) {
        order.push_back(i);
      }
    }
    return order;
  }

  string invalid_utf8_bytes(const string& utf8, const string_util::unicode_charlist& chars) {
    vector<bool> covered(utf8.size(), false);
    for (const auto& c : chars) {
      for (int i = 0; i < c.length && static_cast<size_t>(c.offset + i) < utf8.size(); i++) {
        covered[c.offset + i] = true;
      }
    }
    std::set<unsigned char> bad;
    for (size_t i = 0; i < utf8.size(); i++) {
      if (!covered[i]) {
        bad.insert(static_cast<unsigned char>(utf8[i]));
      }
    }
    string out;
    static const char* digits = "0123456789abcdef";
    for (unsigned char b : bad) {
      out += (out.empty() ? "" : " ");
      out += digits[b >> 4];
      out += digits[b & 0xf];
    }
    return out;
  }

  bool font_warnings::unmatched(uint32_t codepoint) {
    return m_unmatched.insert(codepoint).second;
  }

  bool font_warnings::fallback(int preferred, uint32_t codepoint) {
    return m_fallback.emplace(preferred, codepoint).second;
  }

  bool font_warnings::missing_font(int index) {
    return m_missing.insert(index).second;
  }

  bool font_warnings::invalid_utf8(const string& bytes) {
    return m_invalid.insert(bytes).second;
  }
} // namespace utils
} // namespace cairo

POLYBAR_NS_END
