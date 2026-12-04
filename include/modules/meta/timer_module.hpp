#pragma once

#include <ctime>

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

    /*
     * Time since boot, suspend included (CLOCK_BOOTTIME). The steady clock
     * (CLOCK_MONOTONIC) stops while the machine is suspended.
     */
    inline chrono::nanoseconds boottime() {
      struct timespec ts {};
      clock_gettime(CLOCK_BOOTTIME, &ts);
      return chrono::seconds(ts.tv_sec) + chrono::nanoseconds(ts.tv_nsec);
    }

    /*
     * Waits until `now()` reaches `deadline`, in sleeps of at most `slice`:
     * `sleep(d)` sleeps for d on a clock that may stop (and returns true if it
     * was woken early, which ends the wait), `now()` reads one that does not.
     * After a resume the wait ends within a slice instead of sleeping out the
     * time the suspend took from it.
     */
    template <class Now, class Sleep>
    void wait_until(chrono::nanoseconds deadline, chrono::nanoseconds slice, Now&& now, Sleep&& sleep) {
      for (auto left = deadline - now(); left > 0ns; left = deadline - now()) {
        if (sleep(std::min(left, slice))) {
          return;
        }
      }
    }

    /*
     * A wait on the boot clock that another thread can end: a timerfd on
     * CLOCK_BOOTTIME (absolute, so it fires on time after a resume) polled
     * together with an eventfd that wake() writes. One wakeup per wait,
     * where sleeping in slices on the steady clock woke once a second. A
     * wake() before the wait starts is kept and ends the next wait at once.
     * valid() is false if either descriptor could not be made.
     */
    class boot_timer {
     public:
      boot_timer();
      ~boot_timer();
      boot_timer(const boot_timer&) = delete;
      boot_timer& operator=(const boot_timer&) = delete;

      bool valid() const;
      // waits until boottime() reaches deadline; true if wake() ended it
      bool wait_until(chrono::nanoseconds deadline);
      void wake();

     private:
      int m_timer{-1};
      int m_event{-1};
    };
  }  // namespace timer_util

  template <class Impl>
  class timer_module : public module<Impl> {
   public:
    using module<Impl>::module;

    void start() override {
      this->module<Impl>::start();
      this->m_mainthread = thread(&timer_module::runner, this);
    }

    /**
     * Ends the current wait (and the next one, if none is running).
     */
    void wakeup() {
      m_timer.wake();
      this->module<Impl>::wakeup();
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
          // changed up to a minute late. The wait itself runs on the boot
          // clock, which wall-clock steps do not disturb and which goes on
          // during a suspend, so the module is not stale for the rest of its
          // interval after a resume. Without a boot timer, sleep in slices of
          // at most a second on the steady clock, checked on the boot clock.
          auto wait = timer_util::wait_for_next_tick(chrono::system_clock::now().time_since_epoch(),
              std::max<chrono::nanoseconds>(chrono::duration_cast<chrono::nanoseconds>(m_interval), 1ms), 20ms);
          if (!this->running()) {
            break;
          }
          if (m_timer.valid()) {
            m_timer.wait_until(timer_util::boottime() + wait);
          } else {
            timer_util::wait_until(timer_util::boottime() + wait, 1s, timer_util::boottime,
                [this](chrono::nanoseconds d) { return CAST_MOD(Impl)->sleep_until(chrono::steady_clock::now() + d); });
          }
        }
      } catch (const exception& err) {
        CAST_MOD(Impl)->halt(err.what());
      }
    }

   protected:
    interval_t m_interval{1.0};
    timer_util::boot_timer m_timer;
  };
}  // namespace modules

POLYBAR_NS_END
