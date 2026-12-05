#include "tags/dispatch.hpp"

#include <algorithm>

#include "components/renderer.hpp"
#include "events/signal.hpp"
#include "settings.hpp"
#include "tags/parser.hpp"
#include "utils/color.hpp"
#include "components/logger.hpp"

POLYBAR_NS

namespace tags {
  /**
   * Create instance
   */
  dispatch::make_type dispatch::make(action_context& action_ctxt) {
    return std::make_unique<dispatch>(logger::make(), action_ctxt);
  }

  /**
   * Construct parser instance
   */
  dispatch::dispatch(const logger& logger, action_context& action_ctxt) : m_log(logger), m_action_ctxt(action_ctxt) {}

  /**
   * The index of the font the bar names name; the default font (0), with a
   * warning once per name, when it names none
   */
  int dispatch::named_font(const bar_settings& bar, const string& name) {
    auto it = bar.font_slots.find(name);
    if (it != bar.font_slots.end()) {
      return it->second;
    }
    if (m_unknown_fonts.insert(name).second) {
      m_log.warn("%%{T:%s}: the bar has no font-%s; using the default font", name, name);
    }
    return 0;
  }

  /**
   * Process input string
   */
  void dispatch::parse(const bar_settings& bar, renderer_interface& renderer, const string&& data) {
    tags::parser p;
    p.set(std::move(data));

    m_action_ctxt.reset();
    m_ctxt = make_unique<context>(bar);
    m_minwidth.clear();

    while (p.has_next_element()) {
      tags::element el;
      try {
        el = p.next_element();
      } catch (const tags::error& e) {
        m_log.err("Parser error (reason: %s)", e.what());
        continue;
      }

      alignment old_alignment = m_ctxt->get_alignment();
      double old_x = old_alignment == alignment::NONE ? 0 : renderer.get_x(*m_ctxt);

      if (el.is_tag) {
        switch (el.tag_data.type) {
          case tags::tag_type::FORMAT:
            switch (el.tag_data.subtype.format) {
              case tags::syntaxtag::A:
                handle_action(renderer, el.tag_data.action.btn, el.tag_data.action.closing, std::move(el.data));
                break;
              case tags::syntaxtag::B:
                m_ctxt->apply_bg(el.tag_data.color);
                break;
              case tags::syntaxtag::F:
                m_ctxt->apply_fg(el.tag_data.color);
                break;
              case tags::syntaxtag::T:
                m_ctxt->apply_font(el.tag_data.font == FONT_NAMED ? named_font(bar, el.data) : el.tag_data.font);
                break;
              case tags::syntaxtag::O:
                handle_offset(renderer, el.tag_data.offset);
                break;
              case tags::syntaxtag::R:
                m_ctxt->apply_reverse();
                break;
              case tags::syntaxtag::o:
                m_ctxt->apply_ol(el.tag_data.color);
                break;
              case tags::syntaxtag::u:
                m_ctxt->apply_ul(el.tag_data.color);
                break;
              case tags::syntaxtag::P:
                handle_control(renderer, el.tag_data.ctrl);
                break;
              case tags::syntaxtag::W:
                handle_minwidth(renderer, el.tag_data.minwidth);
                break;
              case tags::syntaxtag::l:
                handle_alignment(renderer, alignment::LEFT);
                break;
              case tags::syntaxtag::r:
                handle_alignment(renderer, alignment::RIGHT);
                break;
              case tags::syntaxtag::c:
                handle_alignment(renderer, alignment::CENTER);
                break;
              default:
                throw runtime_error(
                    "Unrecognized tag format: " + to_string(static_cast<int>(el.tag_data.subtype.format)));
            }
            break;
          case tags::tag_type::ATTR:
            m_ctxt->apply_attr(el.tag_data.subtype.activation, el.tag_data.attr);
            break;
        }
      } else {
        handle_text(renderer, std::move(el.data));
      }

      if (old_alignment == m_ctxt->get_alignment()) {
        double new_x = renderer.get_x(*m_ctxt);
        if (new_x < old_x) {
          m_action_ctxt.compensate_for_negative_move(old_alignment, old_x, new_x);
        }
      }
    }

    // regions left open end with the text
    while (!m_minwidth.empty()) {
      close_minwidth(renderer);
    }

    /*
     * After rendering, we need to tell the action context about the position
     * of the alignment blocks so that it can do intersection tests.
     */
    for (auto a : {alignment::LEFT, alignment::CENTER, alignment::RIGHT}) {
      m_action_ctxt.set_alignment_start(a, renderer.get_alignment_start(a));
    }
    renderer.apply_tray_position(*m_ctxt);

    auto num_unclosed = m_action_ctxt.num_unclosed();

    if (num_unclosed != 0) {
      throw runtime_error(to_string(num_unclosed) + " unclosed action block(s)");
    }
  }

  /**
   * Process text contents
   */
  void dispatch::handle_text(renderer_interface& renderer, string&& data) {
#ifdef DEBUG_WHITESPACE
    string::size_type p;
    while ((p = data.find(' ')) != string::npos) {
      data.replace(p, 1, "-"s);
    }
#endif

    renderer.render_text(*m_ctxt, std::move(data));
  }

  void dispatch::handle_action(renderer_interface& renderer, mousebtn btn, bool closing, const string&& cmd) {
    if (closing) {
      m_action_ctxt.action_close(btn, m_ctxt->get_alignment(), renderer.get_x(*m_ctxt));
    } else {
      m_action_ctxt.action_open(btn, std::move(cmd), m_ctxt->get_alignment(), renderer.get_x(*m_ctxt));
    }
  }

  void dispatch::handle_offset(renderer_interface& renderer, extent_val offset) {
    renderer.render_offset(*m_ctxt, offset);
  }

  /**
   * %{W<width>[:side]} opens a minimum width region, %{W-} closes the innermost
   */
  void dispatch::handle_minwidth(renderer_interface& renderer, const minwidth_value& value) {
    if (value.closing) {
      if (!m_minwidth.empty()) {
        close_minwidth(renderer);
      }
      return;
    }
    if (m_ctxt->get_alignment() == alignment::NONE) {
      return;
    }
    renderer.begin_minwidth(*m_ctxt);
    m_minwidth.push_back(minwidth_region{
        m_ctxt->get_alignment(), renderer.get_x(*m_ctxt), m_action_ctxt.num_actions(), value});
  }

  void dispatch::close_minwidth(renderer_interface& renderer) {
    auto region = m_minwidth.back();
    m_minwidth.pop_back();
    if (region.align != m_ctxt->get_alignment()) {
      // the renderer dropped it when the alignment changed
      return;
    }
    double moved = renderer.end_minwidth(*m_ctxt, region.value.width, region.value.side);
    if (moved > 0) {
      m_action_ctxt.shift_since(region.align, region.first_action, region.x, moved);
    }
  }

  void dispatch::handle_alignment(renderer_interface& renderer, alignment a) {
    m_minwidth.clear();
    m_ctxt->apply_alignment(a);
    renderer.change_alignment(*m_ctxt);
  }

  void dispatch::handle_control(renderer_interface& renderer, controltag ctrl) {
    switch (ctrl) {
      case controltag::R:
        m_ctxt->apply_reset();
        break;
      case controltag::t:
        m_ctxt->store_tray_position(renderer.get_x(*m_ctxt));
        break;
      default:
        throw runtime_error("Unrecognized polybar control tag: " + to_string(static_cast<int>(ctrl)));
    }
  }

} // namespace tags

POLYBAR_NS_END
