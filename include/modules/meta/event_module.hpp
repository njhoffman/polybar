#pragma once

#include "modules/meta/base.hpp"

POLYBAR_NS

namespace modules {
  template <class Impl>
  class event_module : public module<Impl> {
   public:
    using module<Impl>::module;

    void start() override {
      this->module<Impl>::start();
      this->m_mainthread = thread(&event_module::runner, this);
    }

   protected:
    void runner() {
      this->m_log.trace("%s: Thread id = %i", this->name(), concurrency_util::thread_id(this_thread::get_id()));
      try {
        // warm up module output before entering the loop
        std::unique_lock<std::mutex> guard(this->m_updatelock);
        {
          std::lock_guard<std::mutex> build_guard(this->m_buildlock);
          CAST_MOD(Impl)->update();
        }
        CAST_MOD(Impl)->broadcast();
        guard.unlock();

        /*
         * has_event() may block (i3 waits on its socket), so it runs without the
         * build lock; update() rewrites the labels that get_output() reads on
         * the render thread, so it holds the build lock too (#1732). has_event()
         * must therefore not change what build() reads.
         */
        const auto check = [&]() -> bool {
          std::lock_guard<std::mutex> guard(this->m_updatelock);
          if (!CAST_MOD(Impl)->has_event()) {
            return false;
          }
          std::lock_guard<std::mutex> build_guard(this->m_buildlock);
          return CAST_MOD(Impl)->update();
        };

        while (this->running()) {
          if (check()) {
            CAST_MOD(Impl)->broadcast();
          }
          CAST_MOD(Impl)->idle();
        }
      } catch (const exception& err) {
        CAST_MOD(Impl)->halt(err.what());
      }
    }
  };
}  // namespace modules

POLYBAR_NS_END
