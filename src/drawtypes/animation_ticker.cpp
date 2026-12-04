#include "drawtypes/animation_ticker.hpp"

#include <algorithm>
#include <stdexcept>

POLYBAR_NS

namespace drawtypes {
  void animation_ticker::add(animation_t anim, predicate active) {
    if (!anim || !*anim) {
      throw std::invalid_argument("animation_ticker: animation has no frames");
    }
    if (anim->framerate() == 0) {
      throw std::invalid_argument("animation_ticker: framerate must be larger than 0");
    }
    if (!active) {
      throw std::invalid_argument("animation_ticker: missing activity predicate");
    }
    m_entries.push_back(entry{move(anim), move(active)});
  }

  bool animation_ticker::empty() const {
    return m_entries.empty();
  }

  bool animation_ticker::tick(clock::time_point now) {
    bool changed = false;

    for (auto& e : m_entries) {
      if (!e.scheduled) {
        e.next = now;
        e.scheduled = true;
      }

      if (now < e.next) {
        continue;
      }

      if (e.active()) {
        e.anim->increment();
        changed = true;
      }

      const auto framerate = chrono::milliseconds(e.anim->framerate());
      e.next += framerate;

      // After a stall (suspend, heavy load) skip the missed frames instead of replaying them in a burst
      if (e.next <= now) {
        e.next = now + framerate;
      }
    }

    return changed;
  }

  animation_ticker::clock::time_point animation_ticker::next_deadline() const {
    auto it = std::min_element(
        m_entries.begin(), m_entries.end(), [](const entry& a, const entry& b) { return a.next < b.next; });
    return it == m_entries.end() ? clock::time_point::max() : it->next;
  }
} // namespace drawtypes

POLYBAR_NS_END
