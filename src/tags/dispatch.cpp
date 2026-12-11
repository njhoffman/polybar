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
    m_shrink.clear();
    render(bar, renderer, data);

    // The left block would push the others: again, with its shrinkable text cut
    if (!m_shrink.empty() && plan_shrink(renderer.left_overflow())) {
      renderer.restart();
      render(bar, renderer, data);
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
   * Draws the input string
   */
  void dispatch::render(const bar_settings& bar, renderer_interface& renderer, const string& data) {
    tags::parser p;
    p.set(string{data});

    m_action_ctxt.reset();
    m_ctxt = make_unique<context>(bar);
    m_regions.clear();
    m_shrink_count = 0;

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
              case tags::syntaxtag::S:
                handle_shrink(renderer, el.tag_data.shrink);
                // cutting it moved x back, over nothing
                continue;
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
    while (!m_regions.empty()) {
      close_region(renderer);
    }
  }

  /**
   * Shares out what the left block must lose among its shrinkable regions, by
   * their width. False when there is nothing to cut.
   */
  bool dispatch::plan_shrink(double overflow) {
    if (overflow < 0.5) {
      return false;
    }
    double total = 0;
    for (const auto& s : m_shrink) {
      total += s.drawn;
    }
    if (total <= 0) {
      return false;
    }
    for (auto& s : m_shrink) {
      if (s.drawn > 0) {
        s.width = std::max(0.0, s.drawn - overflow * s.drawn / total);
      }
    }
    return true;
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

    auto* cut = cutting();
    if (cut == nullptr) {
      renderer.render_text(*m_ctxt, std::move(data));
      return;
    }

    // one character at a time, to know where each ends
    for (size_t i = 0; i < data.size();) {
      size_t n = 1;
      while (i + n < data.size() && (static_cast<unsigned char>(data[i + n]) & 0xC0) == 0x80) {
        n++;
      }
      renderer.render_text(*m_ctxt, data.substr(i, n));
      cut->edges.push_back(renderer.get_x(*m_ctxt) - cut->x);
      i += n;
    }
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
      close_regions(renderer, false);
      return;
    }
    if (m_ctxt->get_alignment() == alignment::NONE) {
      return;
    }
    renderer.begin_minwidth(*m_ctxt);
    m_regions.push_back(
        region{m_ctxt->get_alignment(), renderer.get_x(*m_ctxt), m_action_ctxt.num_actions(), value});
  }

  /**
   * %{S} opens a shrinkable region, %{S+} marks the point in it to keep in view, %{S-} closes it. One inside
   * another shrinks with it.
   */
  void dispatch::handle_shrink(renderer_interface& renderer, shrinktag tag) {
    if (tag == shrinktag::CLOSE) {
      close_regions(renderer, true);
      return;
    }
    if (m_ctxt->get_alignment() == alignment::NONE) {
      return;
    }

    region* outer = nullptr;
    for (auto& r : m_regions) {
      if (r.shrink && r.index != NO_SHRINK) {
        outer = &r;
      }
    }

    if (tag == shrinktag::KEEP) {
      if (outer != nullptr) {
        outer->keep = renderer.get_x(*m_ctxt) - outer->x;
      }
      return;
    }

    region opened{m_ctxt->get_alignment(), renderer.get_x(*m_ctxt), m_action_ctxt.num_actions(),
        minwidth_value{ZERO_PX_EXTENT, 'l', false}};
    opened.shrink = true;
    opened.index = NO_SHRINK;
    if (outer == nullptr) {
      opened.index = m_shrink_count++;
      if (opened.index == m_shrink.size()) {
        m_shrink.push_back(shrink{0, -1});
      }
      if (m_shrink[opened.index].width >= 0) {
        renderer.begin_shrink(*m_ctxt);
      }
    }
    m_regions.push_back(std::move(opened));
  }

  dispatch::region* dispatch::cutting() {
    for (auto& r : m_regions) {
      if (r.shrink && r.index != NO_SHRINK && m_shrink[r.index].width >= 0) {
        return &r;
      }
    }
    return nullptr;
  }

  /**
   * Closes the innermost region of a kind and those opened in it; nothing when none is open
   */
  void dispatch::close_regions(renderer_interface& renderer, bool shrink) {
    auto found = std::find_if(
        m_regions.rbegin(), m_regions.rend(), [shrink](const region& r) { return r.shrink == shrink; });
    auto n = found == m_regions.rend() ? 0 : found - m_regions.rbegin() + 1;
    while (n-- > 0) {
      close_region(renderer);
    }
  }

  void dispatch::close_region(renderer_interface& renderer) {
    auto closed = std::move(m_regions.back());
    m_regions.pop_back();

    if (!closed.shrink) {
      double moved = renderer.end_minwidth(*m_ctxt, closed.value.width, closed.value.side);
      if (moved > 0) {
        m_action_ctxt.shift_since(closed.align, closed.first_action, closed.x, moved);
      }
      return;
    }

    if (closed.index == NO_SHRINK) {
      return;
    }
    auto& plan = m_shrink[closed.index];
    if (plan.width >= 0) {
      auto window = renderer.end_shrink(*m_ctxt, plan.width, closed.keep, closed.edges);
      m_action_ctxt.cut_region(closed.align, closed.x, window);
    } else if (closed.align == alignment::LEFT) {
      plan.drawn = renderer.get_x(*m_ctxt) - closed.x;
    }
  }

  void dispatch::handle_alignment(renderer_interface& renderer, alignment a) {
    m_regions.clear();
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
