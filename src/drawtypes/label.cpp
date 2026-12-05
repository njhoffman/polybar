#include "drawtypes/label.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "components/font_slots.hpp"
#include "utils/string.hpp"

POLYBAR_NS

namespace drawtypes {
  namespace {
    /*
     * Literal text (replace_token_literal) carries each of its '%' as this
     * one-byte marker until get(), so that neither a later token replacement nor
     * the truncation to minlen/maxlen can see or split a tag in it: a marker
     * followed by '{' becomes the %{%} tag (a literal "%{"), any other marker
     * a plain '%'.
     */
    constexpr char LITERAL_PERCENT = '\x1a';

    string mark_literal_percent(string text) {
      // A marker already in outside text would only ever turn into a literal
      // '%', but drop it so the text shows what it said.
      text.erase(std::remove(text.begin(), text.end(), LITERAL_PERCENT), text.end());
      std::replace(text.begin(), text.end(), '%', LITERAL_PERCENT);
      return text;
    }

    string expand_literal_percent(string text) {
      if (text.find(LITERAL_PERCENT) == string::npos) {
        return text;
      }
      string out;
      out.reserve(text.size() + 8);
      for (size_t i = 0; i < text.size(); i++) {
        if (text[i] != LITERAL_PERCENT) {
          out += text[i];
        } else if (i + 1 < text.size() && text[i + 1] == '{') {
          out += "%{%}";
          i++;
        } else {
          out += '%';
        }
      }
      return out;
    }
    /*
     * Byte length of the formatting tag that starts at text[i] ("%{...}"), or 0
     * if none does (no closing brace). An action command runs to the next
     * unescaped ':', as in the parser, so a '}' inside one does not end the tag.
     */
    size_t tag_length(const string& text, size_t i) {
      if (text.compare(i, 2, "%{") != 0) {
        return 0;
      }
      for (size_t j = i + 2; j < text.size(); j++) {
        if (text[j] == '}') {
          return j + 1 - i;
        }
        if (text[j] == ':') {
          for (j++; j < text.size() && !(text[j] == ':' && text[j - 1] != '\\'); j++) {
          }
          if (j == text.size()) {
            return 0;
          }
        }
      }
      return 0;
    }

    /*
     * The unit of text at text[i]: its visible width and byte length. A tag is
     * not visible, %{%} is the text "%{" and stays whole, anything else is one
     * code point.
     */
    std::pair<size_t, size_t> next_unit(const string& text, size_t i) {
      if (size_t n = tag_length(text, i)) {
        return {text.compare(i, 4, "%{%}") == 0 ? 2 : 0, n};
      }
      size_t n = 1;
      while (i + n < text.size() && (text[i + n] & 0xC0) == 0x80) {
        n++;
      }
      return {1, n};
    }

    /*
     * Number of visible characters (code points) in text: formatting tags do not
     * count towards minlen and maxlen.
     */
    size_t visible_len(const string& text) {
      size_t len = 0;
      for (size_t i = 0; i < text.size();) {
        auto [width, n] = next_unit(text, i);
        len += width;
        i += n;
      }
      return len;
    }

    /*
     * Cuts text after `width` visible characters and puts `suffix` there. Every
     * tag is kept, also those after the cut, so colors, attributes and action
     * blocks opened before it are still closed.
     */
    string truncate_visible(const string& text, size_t width, const string& suffix) {
      string out;
      out.reserve(text.size() + suffix.size());
      size_t len = 0;
      bool cut = false;
      for (size_t i = 0; i < text.size();) {
        auto [w, n] = next_unit(text, i);
        if (!cut && len + w > width) {
          out += suffix;
          cut = true;
        }
        if (!cut || w == 0) {
          out.append(text, i, n);
          len += w;
        }
        i += n;
      }
      return out;
    }
  } // namespace

  /**
   * Gets the text from the label as it should be rendered
   *
   * Here tokens are replaced with values and minlen and maxlen properties are applied
   */
  string label::get() const {
    const size_t len = visible_len(m_tokenized);
    if (len >= m_minlen) {
      string text = m_tokenized;
      if (m_maxlen > 0 && len > m_maxlen) {
        if (m_ellipsis) {
          text = truncate_visible(text, m_maxlen - 3, "...");
        } else {
          text = truncate_visible(text, m_maxlen, "");
        }
      }
      return expand_literal_percent(std::move(text));
    }

    const size_t num_fill_chars = m_minlen - len;
    size_t right_fill_len = 0;
    size_t left_fill_len = 0;
    if (m_alignment == alignment::RIGHT) {
      left_fill_len = num_fill_chars;
    } else if (m_alignment == alignment::LEFT) {
      right_fill_len = num_fill_chars;
    } else {
      right_fill_len = std::ceil(num_fill_chars / 2.0);
      left_fill_len = right_fill_len;
      // The text is positioned one character to the left if we can't perfectly center it
      if (len + left_fill_len + right_fill_len > m_minlen) {
        --left_fill_len;
      }
    }
    return expand_literal_percent(string(left_fill_len, ' ') + m_tokenized + string(right_fill_len, ' '));
  }

  label::operator bool() {
    return !m_tokenized.empty();
  }

  label_t label::clone() {
    vector<token> tokens;
    if (!m_tokens.empty()) {
      std::back_insert_iterator<decltype(tokens)> back_it(tokens);
      std::copy(m_tokens.begin(), m_tokens.end(), back_it);
    }
    return std::make_shared<label>(m_text, m_foreground, m_background, m_underline, m_overline, m_font, m_padding,
        m_margin, m_minlen, m_maxlen, m_alignment, m_ellipsis, move(tokens));
  }

  void label::clear() {
    m_tokenized.clear();
  }

  void label::reset_tokens() {
    m_tokenized = m_text;
  }

  void label::reset_tokens(const string& tokenized) {
    m_tokenized = tokenized;
  }

  bool label::has_token(const string& token) const {
    return m_tokenized.find(token) != string::npos;
  }

  void label::replace_token(const string& token, string replacement) {
    replace_token_impl(token, std::move(replacement), false);
  }

  void label::replace_token_literal(const string& token, string replacement) {
    replace_token_impl(token, std::move(replacement), true);
  }

  void label::replace_token_impl(const string& token, string replacement, bool literal) {
    if (!has_token(token)) {
      return;
    }

    if (literal) {
      replacement = mark_literal_percent(std::move(replacement));
    }

    for (auto&& tok : m_tokens) {
      string repl{replacement};
      size_t len = visible_len(repl);
      if (token == tok.token) {
        if (tok.max != 0_z && len > tok.max) {
          repl = truncate_visible(repl, tok.max, tok.suffix);
        } else if (tok.min != 0_z && len < tok.min) {
          if (tok.rpadding) {
            repl.append(tok.min - len, ' ');
          } else {
            repl.insert(0_z, tok.min - len, tok.zpad ? '0' : ' ');
          }
        }

        /*
         * Only replace first occurence, so that the proper token objects can be used
         */
        m_tokenized = string_util::replace(m_tokenized, token, move(repl));
      }
    }
  }

  void label::replace_defined_values(const label_t& label) {
    if (label->m_foreground.has_color()) {
      m_foreground = label->m_foreground;
    }
    if (label->m_background.has_color()) {
      m_background = label->m_background;
    }
    if (label->m_underline.has_color()) {
      m_underline = label->m_underline;
    }
    if (label->m_overline.has_color()) {
      m_overline = label->m_overline;
    }
    if (label->m_font != 0) {
      m_font = label->m_font;
    }
    if (label->m_padding.left) {
      m_padding.left = label->m_padding.left;
    }
    if (label->m_padding.right) {
      m_padding.right = label->m_padding.right;
    }
    if (label->m_margin.left) {
      m_margin.left = label->m_margin.left;
    }
    if (label->m_margin.right) {
      m_margin.right = label->m_margin.right;
    }
    if (label->m_maxlen != 0_z) {
      m_maxlen = label->m_maxlen;
      m_ellipsis = label->m_ellipsis;
    }
  }

  void label::copy_undefined(const label_t& label) {
    if (!m_foreground.has_color() && label->m_foreground.has_color()) {
      m_foreground = label->m_foreground;
    }
    if (!m_background.has_color() && label->m_background.has_color()) {
      m_background = label->m_background;
    }
    if (!m_underline.has_color() && label->m_underline.has_color()) {
      m_underline = label->m_underline;
    }
    if (!m_overline.has_color() && label->m_overline.has_color()) {
      m_overline = label->m_overline;
    }
    if (m_font == 0 && label->m_font != 0) {
      m_font = label->m_font;
    }
    if (!m_padding.left && label->m_padding.left) {
      m_padding.left = label->m_padding.left;
    }
    if (!m_padding.right && label->m_padding.right) {
      m_padding.right = label->m_padding.right;
    }
    if (!m_margin.left && label->m_margin.left) {
      m_margin.left = label->m_margin.left;
    }
    if (!m_margin.right && label->m_margin.right) {
      m_margin.right = label->m_margin.right;
    }
    if (m_maxlen == 0_z && label->m_maxlen != 0_z) {
      m_maxlen = label->m_maxlen;
      m_ellipsis = label->m_ellipsis;
    }
  }

  /**
   * Create a label by loading values from the configuration
   */
  label_t load_label(const config& conf, const string& section, string name, bool required, string def) {
    vector<token> tokens;
    size_t start, end, pos;

    name = string_util::ltrim(string_util::rtrim(move(name), '>'), '<');

    string text;

    struct side_values padding {
    }, margin{};

    if (required) {
      text = conf.get(section, name);
    } else {
      text = conf.get(section, name, def);
    }

    const auto get_left_right = [&](string&& key) {
      const auto parse_or_throw = [&](const string& key, spacing_val default_value) {
        try {
          return conf.get(section, key, default_value);
        } catch (const std::exception& err) {
          throw application_error(
              sstream() << "Failed to set " << section << "." << key << " (reason: " << err.what() << ")");
        }
      };

      auto value = parse_or_throw(key, ZERO_SPACE);
      auto left = parse_or_throw(key + "-left", value);
      auto right = parse_or_throw(key + "-right", value);
      return side_values{left, right};
    };

    padding = get_left_right(name + "-padding");
    margin = get_left_right(name + "-margin");

    string line{text};

    while ((start = line.find('%')) != string::npos && (end = line.find('%', start + 1)) != string::npos) {
      auto token_str = line.substr(start, end - start + 1);

      // ignore false positives
      //   lemonbar tags %{...}
      //   trailing percentage signs %token%%
      if (token_str.find_first_of("abcdefghijklmnopqrstuvwxyz") != 1) {
        line.erase(0, end);
        continue;
      }

      line.erase(start, end - start + 1);
      tokens.emplace_back(token{token_str, 0_z, 0_z});
      auto& token = tokens.back();

      // find min delimiter
      if ((pos = token_str.find(':')) == string::npos) {
        continue;
      }

      // strip min/max specifiers from the label string token
      token.token = token_str.substr(0, pos) + '%';
      text = string_util::replace(text, token_str, token.token);

      try {
        if (token_str[pos + 1] == '-') {
          token.rpadding = true;
          pos++;
        }
        token.min = std::stoul(&token_str[pos + 1], nullptr, 10);
        // When the number starts with 0 the string is 0-padded
        token.zpad = token_str[pos + 1] == '0';
      } catch (const std::invalid_argument& err) {
        continue;
      }

      // find max delimiter
      if ((pos = token_str.find(':', pos + 1)) == string::npos) {
        continue;
      }

      try {
        token.max = std::stoul(&token_str[pos + 1], nullptr, 10);
      } catch (const std::invalid_argument& err) {
        continue;
      }

      // ignore max lengths less than min
      if (token.max < token.min) {
        token.max = 0_z;
      }

      // find suffix delimiter
      if ((pos = token_str.find(':', pos + 1)) != string::npos) {
        token.suffix = token_str.substr(pos + 1, token_str.size() - pos - 2);
      }
    }
    size_t minlen = conf.get(section, name + "-minlen", 0_z);
    string alignment_conf_value = conf.get(section, name + "-alignment", "left"s);
    alignment label_alignment;
    if (alignment_conf_value == "right") {
      label_alignment = alignment::RIGHT;
    } else if (alignment_conf_value == "left") {
      label_alignment = alignment::LEFT;
    } else if (alignment_conf_value == "center") {
      label_alignment = alignment::CENTER;
    } else {
      throw application_error(sstream() << "Label " << section << "." << name << " has invalid alignment "
                                        << alignment_conf_value << ", expecting one of: right, left, center.");
    }

    size_t maxlen = conf.get(section, name + "-maxlen", 0_z);
    if (maxlen > 0 && maxlen < minlen) {
      throw application_error(sstream() << "Label " << section << "." << name << " has maxlen " << maxlen
                                        << " which is smaller than minlen " << minlen);
    }
    bool ellipsis = conf.get(section, name + "-ellipsis", true);

    // clang-format off
    if (ellipsis && maxlen > 0 && maxlen < 3) {
      throw application_error(sstream() << "Label " << section << "." << name << " has maxlen " << maxlen
                                        << ", which is smaller than length of ellipsis (3)");
    }
    // clang-format on

    // clang-format off
    return std::make_shared<label>(text,
        conf.get(section, name + "-foreground", rgba{}),
        conf.get(section, name + "-background", rgba{}),
        conf.get(section, name + "-underline", rgba{}),
        conf.get(section, name + "-overline", rgba{}),
        font_slots::index_of(conf, conf.get<string>(section, name + "-font", "0")),
        padding,
        margin,
        minlen,
        maxlen,
        label_alignment,
        ellipsis,
        move(tokens));
    // clang-format on
  }

  /**
   * Create a label by loading optional values from the configuration
   */
  label_t load_optional_label(const config& conf, string section, string name, string def) {
    return load_label(conf, section, move(name), false, move(def));
  }

} // namespace drawtypes

POLYBAR_NS_END
