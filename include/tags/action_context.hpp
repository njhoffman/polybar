#pragma once

#include <map>

#include "common.hpp"
#include "components/types.hpp"
#include "tags/shrink.hpp"

POLYBAR_NS

namespace tags {
  /**
   * An identifier for an action block.
   *
   * A value of NO_ACTION denotes an undefined identifier and is guaranteed to
   * be smaller (<) than any valid identifier.
   *
   * If two action blocks overlap, the action with the higher identifier will
   * be above.
   *
   * Except for NO_ACTION, negative values are not allowed
   */
  using action_t = int;

  static constexpr action_t NO_ACTION = -1;

  /**
   * Defines a clickable (or scrollable) action block.
   *
   * An action block is an area on the bar that executes some command when clicked.
   */
  struct action_block {
    action_block(const string&& cmd, mousebtn button, alignment align, bool is_open)
        : cmd(std::move(cmd)), button(button), align(align), is_open(is_open){};

    string cmd;
    /**
     * Start position of the action block (inclusive), relative to the alignment.
     */
    double start_x{0};

    /**
     * End position of the action block (exclusive), relative to the alignment.
     *
     * May be incrementally updated while the action block is still open
     */
    double end_x{0};
    mousebtn button;
    alignment align;
    /**
     * Tracks whether this block is still open or whether it already has a
     * corresponding closing tag.
     *
     * After rendering, all action blocks should be closed.
     */
    bool is_open;

    unsigned int width() const {
      return static_cast<unsigned int>(end_x - start_x + 0.5);
    }

    /**
     * Tests whether a given point is inside this block.
     *
     * This additionally needs the position of the start of the alignment
     * because the given point is relative to the bar window.
     */
    bool test(double align_start, int point) const {
      return static_cast<int>(start_x + align_start) <= point && static_cast<int>(end_x + align_start) > point;
    }
  };

  /**
   * Stores information about all action blocks on the bar.
   *
   * This class is used during rendering to open and close action blocks and
   * in between render cycles to look up actions at certain positions.
   */
  class action_context {
   public:
    void reset();

    action_t action_open(mousebtn btn, const string&& cmd, alignment align, double x);
    std::pair<action_t, mousebtn> action_close(mousebtn btn, alignment align, double x);

    /**
     * Compensate for the current position moving backwards in the renderer.
     *
     * This can happen if negative offsets are used.
     *
     * The policy is that an action block's start is the smallest x position observed while the block is open.
     * And its end is the largest x position observed while it is open.
     *
     * @param a The current alignment
     * @param old_x The x position before the backwards move
     * @param new_x The x position after the backwards move new_x < old_x
     */
    void compensate_for_negative_move(alignment a, double old_x, double new_x);

    void set_alignment_start(const alignment a, const double x);

    /**
     * Moves the action blocks drawn in a minimum width region (%{W}) by dx,
     * when the region's contents were moved right to pad them: the blocks
     * opened since there were first blocks (both ends, or the start of one
     * still open), and the end of an older block of alignment a closed inside
     * the region (after region_x).
     */
    void shift_since(alignment a, size_t first, double region_x, double dx);

    /**
     * Moves the ends of the action blocks of alignment a drawn after region_x,
     * in a shrinkable region (%{S}) that shows only window.
     */
    void cut_region(alignment a, double region_x, const shrink_window& window);

    std::map<mousebtn, tags::action_t> get_actions(int x) const;
    action_t has_action(mousebtn btn, int x) const;

    string get_action(action_t id) const;
    bool has_double_click() const;

    size_t num_actions() const;
    size_t num_unclosed() const;

    const std::vector<action_block>& get_blocks() const;

   protected:
    void set_start(action_t id, double x);
    void set_end(action_t id, double x);

    /**
     * Stores all currently known action blocks.
     *
     * The action_t type is an index into this vector.
     */
    std::vector<action_block> m_action_blocks;

    /**
     * Stores the x-coordinate for the start of all the alignment blocks.
     *
     * This is needed because the action block coordinates are relative to the
     * alignment blocks and thus need the alignment block coordinates for
     * intersection tests.
     */
    std::map<alignment, double> m_align_start{
        {alignment::NONE, 0}, {alignment::LEFT, 0}, {alignment::CENTER, 0}, {alignment::RIGHT, 0}};
  };

} // namespace tags

POLYBAR_NS_END
