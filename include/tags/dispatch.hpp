#pragma once

#include <set>

#include "common.hpp"
#include "components/renderer_interface.hpp"
#include "components/types.hpp"
#include "errors.hpp"

POLYBAR_NS

class signal_emitter;

enum class mousebtn;
struct bar_settings;
class logger;

namespace tags {
  enum class attribute;
  enum class controltag;

  /**
   * Calls into the tag parser to parse the given formatting string and then
   * sends the right signals for each tag.
   */
  class dispatch {
   public:
    using make_type = unique_ptr<dispatch>;
    static make_type make(action_context& action_ctxt);

    explicit dispatch(const logger& logger, action_context& action_ctxt);
    void parse(const bar_settings& bar, renderer_interface&, const string&& data);

   protected:
    void handle_text(renderer_interface& renderer, string&& data);
    void handle_action(renderer_interface& renderer, mousebtn btn, bool closing, const string&& cmd);
    void handle_offset(renderer_interface& renderer, extent_val offset);
    void handle_alignment(renderer_interface& renderer, alignment a);
    void handle_control(renderer_interface& renderer, controltag ctrl);
    int named_font(const bar_settings& bar, const string& name);
    void handle_minwidth(renderer_interface& renderer, const minwidth_value& value);
    void close_region(renderer_interface& renderer);
    void close_regions(renderer_interface& renderer, bool shrink);
    void handle_shrink(renderer_interface& renderer, shrinktag tag);
    void render(const bar_settings& bar, renderer_interface& renderer, const string& data);
    bool plan_shrink(double overflow);

   private:
    const logger& m_log;

    unique_ptr<context> m_ctxt;
    action_context& m_action_ctxt;
    std::set<string> m_unknown_fonts;

    /// The open %{W} and %{S} regions, innermost last
    struct region {
      alignment align;
      double x;
      size_t first_action;
      minwidth_value value;
      /// for %{S}: which of m_shrink it is (NO_SHRINK for one inside another), a point to keep in view, and
      /// where its characters start and end, both from x
      bool shrink{false};
      size_t index{0};
      double keep{-1};
      vector<double> edges{};
    };
    vector<region> m_regions;

    static constexpr size_t NO_SHRINK = -1;

    /// The %{S} regions in order: their width drawn whole, and the width to cut them to (negative: not cut)
    struct shrink {
      double drawn;
      double width;
    };
    vector<shrink> m_shrink;
    size_t m_shrink_count{0};
    /// the region on m_regions being cut, if any
    region* cutting();
  };
} // namespace tags

POLYBAR_NS_END
