#include "modules/meta/base.hpp"

#include <cctype>
#include <utility>

#include "components/font_slots.hpp"
#include "components/builder.hpp"
#include "drawtypes/animation.hpp"
#include "drawtypes/label.hpp"

POLYBAR_NS

namespace modules {
  bool is_generic_animation_tag(const string& tag) {
    static const string prefix{"<animation-"};
    if (tag.size() <= prefix.size() + 1 || tag.compare(0, prefix.size(), prefix) != 0 || tag.back() != '>') {
      return false;
    }
    for (size_t i = prefix.size(); i + 1 < tag.size(); i++) {
      char c = tag[i];
      if (!std::isalnum(static_cast<unsigned char>(c)) && c != '-' && c != '_') {
        return false;
      }
    }
    return true;
  }

  // module_format {{{

  string module_format::decorate(builder* builder, string output) {
    if (output.empty()) {
      builder->flush();
      return "";
    }
    if (offset) {
      builder->offset(offset);
    }
    if (margin) {
      builder->spacing(margin);
    }
    if (bg.has_color()) {
      builder->background(bg);
    }
    if (fg.has_color()) {
      builder->foreground(fg);
    }
    if (ul.has_color()) {
      builder->underline(ul);
    }
    if (ol.has_color()) {
      builder->overline(ol);
    }
    if (font > 0) {
      builder->font(font);
    }
    builder->minwidth(minwidth, minwidth_side);
    if (padding) {
      builder->spacing(padding);
    }

    builder->node(prefix);

    if (bg.has_color()) {
      builder->background(bg);
    }
    if (fg.has_color()) {
      builder->foreground(fg);
    }
    if (ul.has_color()) {
      builder->underline(ul);
    }
    if (ol.has_color()) {
      builder->overline(ol);
    }

    builder->node(output);
    builder->node(suffix);

    if (padding) {
      // the suffix (a label) may have reset a color to the bar's: the padding
      // belongs to the format, so give it the format's colors again (#2814)
      if (bg.has_color()) {
        builder->background(bg);
      }
      if (fg.has_color()) {
        builder->foreground(fg);
      }
      if (ul.has_color()) {
        builder->underline(ul);
      }
      if (ol.has_color()) {
        builder->overline(ol);
      }
      builder->spacing(padding);
    }
    builder->minwidth_close();
    if (font > 0) {
      builder->font_close();
    }
    if (ol.has_color()) {
      builder->overline_close();
    }
    if (ul.has_color()) {
      builder->underline_close();
    }
    if (fg.has_color()) {
      builder->foreground_close();
    }
    if (bg.has_color()) {
      builder->background_close();
    }
    if (margin) {
      builder->spacing(margin);
    }

    return builder->flush();
  }

  // }}}
  // module_formatter {{{

  void module_formatter::add_value(string&& name, string&& value, vector<string>&& tags, vector<string>&& whitelist) {
    const auto formatdef = [&](const string& param, const auto& fallback) {
      return m_conf.get("settings", "format-" + param, fallback);
    };

    auto format = make_unique<module_format>();
    format->value = std::move(value);
    format->fg = m_conf.get(m_modname, name + "-foreground", formatdef("foreground", format->fg));
    format->bg = m_conf.get(m_modname, name + "-background", formatdef("background", format->bg));
    format->ul = m_conf.get(m_modname, name + "-underline", formatdef("underline", format->ul));
    format->ol = m_conf.get(m_modname, name + "-overline", formatdef("overline", format->ol));
    format->ulsize = m_conf.get(m_modname, name + "-underline-size", formatdef("underline-size", format->ulsize));
    format->olsize = m_conf.get(m_modname, name + "-overline-size", formatdef("overline-size", format->olsize));
    format->spacing = m_conf.get(m_modname, name + "-spacing", formatdef("spacing", format->spacing));
    format->padding = m_conf.get(m_modname, name + "-padding", formatdef("padding", format->padding));
    format->margin = m_conf.get(m_modname, name + "-margin", formatdef("margin", format->margin));
    format->offset = m_conf.get(m_modname, name + "-offset", formatdef("offset", format->offset));
    format->minwidth = m_conf.get(m_modname, name + "-minwidth", formatdef("minwidth", format->minwidth));
    {
      auto side = m_conf.get(m_modname, name + "-minwidth-align", formatdef("minwidth-align", string{"left"}));
      if (side == "left" || side == "l") {
        format->minwidth_side = 'l';
      } else if (side == "center" || side == "c") {
        format->minwidth_side = 'c';
      } else if (side == "right" || side == "r") {
        format->minwidth_side = 'r';
      } else {
        throw application_error(
            m_modname + "." + name + "-minwidth-align is '" + side + "'; it takes left, center or right");
      }
    }
    format->font = font_slots::index_of(
        m_conf, m_conf.get<string>(m_modname, name + "-font", formatdef("font", to_string(format->font))));

    try {
      format->prefix = load_label(m_conf, m_modname, name + "-prefix");
    } catch (const key_error& err) {
      // prefix not defined
    }

    try {
      format->suffix = load_label(m_conf, m_modname, name + "-suffix");
    } catch (const key_error& err) {
      // suffix not defined
    }

    vector<string> tag_collection;
    tag_collection.reserve(tags.size() + whitelist.size());
    tag_collection.insert(tag_collection.end(), tags.begin(), tags.end());
    tag_collection.insert(tag_collection.end(), whitelist.begin(), whitelist.end());

    size_t start = 0;
    size_t end = 0;
    while ((start = format->value.find('<', start)) != string::npos && (end = format->value.find('>', start)) != string::npos) {
      string tag{format->value.substr(start, end - start + 1)};
      if (find(tag_collection.begin(), tag_collection.end(), tag) == tag_collection.end()) {
        if (!is_generic_animation_tag(tag)) {
          throw undefined_format_tag(tag + " is not a valid format tag for \"" + name + "\"");
        }
        auto it = m_animations.find(tag);
        if (it == m_animations.end()) {
          auto anim = load_animation(m_conf, m_modname, tag);
          if (!*anim) {
            throw undefined_format_tag(tag + " in \"" + name + "\" has no frames");
          }
          it = m_animations.emplace(tag, move(anim)).first;
        }
        format->animations.emplace(tag, it->second);
      }
      start = end + 1;
    }

    m_formats.insert(make_pair(move(name), move(format)));
  }

  void module_formatter::add(string name, string fallback, vector<string>&& tags, vector<string>&& whitelist) {
    add_known(name);
    string value = m_conf.get(m_modname, name, move(fallback));
    add_value(move(name), move(value), forward<vector<string>>(tags), forward<vector<string>>(whitelist));
  }

  void module_formatter::add_optional(string name, vector<string>&& tags, vector<string>&& whitelist) {
    add_known(name);
    if (m_conf.has(m_modname, name)) {
      string value = m_conf.get(m_modname, name);
      add_value(move(name), move(value), move(tags), move(whitelist));
    }
  }

  void module_formatter::add_known(string name) {
    if (std::find(m_known.begin(), m_known.end(), name) == m_known.end()) {
      m_known.emplace_back(move(name));
    }
  }

  vector<string> module_formatter::unknown_format_keys(const vector<string>& keys) const {
    vector<string> unknown;
    for (const auto& key : keys) {
      if (key != DEFAULT_FORMAT && key.compare(0, 7, "format-") != 0) {
        continue;
      }
      bool known = false;
      for (const auto& name : m_known) {
        // the format itself, or one of its keys (format-connected-prefix, ...)
        if (key == name || key.compare(0, name.size() + 1, name + "-") == 0) {
          known = true;
          break;
        }
      }
      if (!known) {
        unknown.push_back(key);
      }
    }
    return unknown;
  }

  bool module_formatter::has(const string& tag, const string& format_name) {
    auto format = m_formats.find(format_name);
    if (format == m_formats.end()) {
      return false;
    }
    return format->second->value.find(tag) != string::npos;
  }

  bool module_formatter::has(const string& tag) {
    for (auto&& format : m_formats) {
      if (format.second->value.find(tag) != string::npos) {
        return true;
      }
    }
    return false;
  }

  const map<string, animation_t>& module_formatter::animations() const {
    return m_animations;
  }

  bool module_formatter::has_format(const string& format_name) {
    return m_formats.find(format_name) != m_formats.end();
  }

  shared_ptr<module_format> module_formatter::get(const string& format_name) {
    auto format = m_formats.find(format_name);
    if (format == m_formats.end()) {
      throw undefined_format("Format \"" + format_name + "\" has not been added");
    }
    return format->second;
  }

  // }}}
} // namespace modules

POLYBAR_NS_END
