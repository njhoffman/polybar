#pragma once

#include "modules/meta/base.hpp"

POLYBAR_NS

namespace modules {
  using interval_t = chrono::duration<double>;

  namespace timer_util {
    /*
     * How long to sleep, at wall-clock time `now` (since the epoch), until
     * `margin` past the next multiple of `interval` on the wall clock. Aligned
     * to the wall clock, `interval = 60` updates as the minute changes. The
     * margin lets time() (a coarse clock) see the new second; a wait that ends
     * early, before the margin has passed, goes on to the same boundary.
     */
    inline chrono::nanoseconds wait_for_next_tick(
        chrono::nanoseconds now, chrono::nanoseconds interval, chrono::nanoseconds margin) {
      auto since_tick = (now - margin) % interval;
      if (since_tick < 0ns) {
        since_tick += interval;
      }
      return interval - since_tick;
    }
  }  // namespace timer_util

  template <class Impl>
  class timer_module : public module<Impl> {
   public:
    using module<Impl>::module;

    void start() override {
      this->module<Impl>::start();
      this->m_mainthread = thread(&timer_module::runner, this);
    }

   protected:
    /**
     * Loads and sets the interval for this module.
     *
     * Will throw an exception if a non-positive (<= 0) number is given.
     */
    void set_interval(interval_t def) {
      m_interval = this->m_conf.template get<decltype(m_interval)>(this->name(), "interval", def);

      if (m_interval <= 0s) {
        throw module_error(
            this->name() + ": 'interval' must be larger than 0 (got '" + to_string(m_interval.count()) + "s')");
      }
    }

    void runner() {
      this->m_log.trace("%s: Thread id = %i", this->name(), concurrency_util::thread_id(this_thread::get_id()));

      // update() rewrites the labels that get_output() reads on the render
      // thread, so it holds the build lock too (#1732)
      const auto check = [&]() -> bool {
        std::lock(this->m_buildlock, this->m_updatelock);
        std::lock_guard<std::mutex> build_guard(this->m_buildlock, std::adopt_lock);
        std::lock_guard<std::mutex> update_guard(this->m_updatelock, std::adopt_lock);
        return CAST_MOD(Impl)->update();
      };

      try {
        // warm up module output before entering the loop
        check();
        CAST_MOD(Impl)->broadcast();

        while (this->running()) {
          if (check()) {
            CAST_MOD(Impl)->broadcast();
          }
          // Wait until the next full interval on the wall clock (#3192). The
          // steady clock's epoch is the boot time, so aligning to it put the
          // updates anywhere within the interval: a date with interval = 60
          // changed up to a minute late. The sleep itself runs on the steady
          // clock, which wall-clock steps do not disturb.
          auto wait = timer_util::wait_for_next_tick(chrono::system_clock::now().time_since_epoch(),
              std::max<chrono::nanoseconds>(chrono::duration_cast<chrono::nanoseconds>(m_interval), 1ms), 20ms);
          CAST_MOD(Impl)->sleep_until(chrono::steady_clock::now() + wait);
        }
      } catch (const exception& err) {
        CAST_MOD(Impl)->halt(err.what());
      }
    }

   protected:
    interval_t m_interval{1.0};
  };
}  // namespace modules

POLYBAR_NS_END
