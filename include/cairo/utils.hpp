#pragma once

#include <cairo/cairo-ft.h>

#include <cstdint>
#include <set>

#include "common.hpp"
#include "utils/string.hpp"

POLYBAR_NS

namespace cairo {
namespace utils {
  /**
   * @brief RAII wrapper used acquire cairo_device_t
   */
  class device_lock {
   public:
    explicit device_lock(cairo_device_t* device);
    ~device_lock();
    operator bool() const;
    operator cairo_device_t*() const;

   private:
    cairo_device_t* m_device{nullptr};
  };

  /**
   * @brief RAII wrapper used to access the underlying
   * FT_Face of a scaled font face
   */
  class ft_face_lock {
   public:
    explicit ft_face_lock(cairo_scaled_font_t* font);
    ~ft_face_lock();
    operator FT_Face() const;

   private:
    cairo_scaled_font_t* m_font;
    FT_Face m_face;
  };

  /**
   * @see <cairo/cairo.h>
   */
  cairo_operator_t str2operator(const string& mode, cairo_operator_t fallback);

  /**
   * @brief Order in which a text block tries the bar's fonts
   *
   * The font its %{Tn} asks for (1-based, 0 for the default) comes first, then
   * the others in config order. An index out of range gives config order.
   */
  vector<size_t> font_order(size_t count, int preferred);

  /**
   * @brief The bytes of utf8 that none of chars (its decoded characters) covers:
   * the invalid ones, each distinct byte once in ascending order as hex ("c3 e9").
   * Empty when every byte is covered.
   */
  string invalid_utf8_bytes(const string& utf8, const string_util::unicode_charlist& chars);

  /**
   * @brief Remembers the font warnings already given, so each is logged once
   *
   * Each method returns true the first time it sees its key.
   */
  class font_warnings {
   public:
    /// A character no font can draw
    bool unmatched(uint32_t codepoint);
    /// A character the font asked for by %{Tn} cannot draw, drawn by another
    bool fallback(int preferred, uint32_t codepoint);
    /// A %{Tn} beyond the bar's fonts
    bool missing_font(int index);
    /// Text with these invalid UTF-8 bytes (as invalid_utf8_bytes gives them)
    bool invalid_utf8(const string& bytes);

   private:
    std::set<uint32_t> m_unmatched;
    std::set<std::pair<int, uint32_t>> m_fallback;
    std::set<int> m_missing;
    std::set<string> m_invalid;
  };
} // namespace utils
} // namespace cairo

POLYBAR_NS_END
