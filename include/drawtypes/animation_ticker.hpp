#pragma once

#include <chrono>
#include <functional>

#include "common.hpp"
#include "drawtypes/animation.hpp"

POLYBAR_NS

namespace drawtypes {
  /**
   * Advances a set of animations, each at its own framerate.
   *
   * The ticker owns no thread: a module drives it by calling tick() and then sleeping until next_deadline(). This
   * decouples animation frames from the module's own update interval, so an animation can run faster (or slower) than
   * the data it decorates is refreshed.
   */
  class animation_ticker {
   public:
    using clock = chrono::steady_clock;
    using predicate = std::function<bool()>;

    /**
     * Registers an animation.
     *
     * `active` is evaluated on every due tick; the frame only advances (and counts as a change) while it returns
     * true. Throws std::invalid_argument for a null or frameless animation, a zero framerate or a missing predicate.
     */
    void add(animation_t anim, predicate active);

    bool empty() const;

    /**
     * Advances every animation whose deadline is at or before `now` and whose predicate holds.
     *
     * @returns true if at least one frame changed, i.e. the module needs to be redrawn.
     */
    bool tick(clock::time_point now);

    /**
     * Earliest deadline among all animations. Only meaningful after the first tick() and while not empty().
     */
    clock::time_point next_deadline() const;

   private:
    struct entry {
      animation_t anim;
      predicate active;
      clock::time_point next{};
      bool scheduled{false};
    };

    vector<entry> m_entries;
  };
} // namespace drawtypes

POLYBAR_NS_END
