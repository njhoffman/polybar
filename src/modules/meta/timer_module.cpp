#include "modules/meta/timer_module.hpp"

#include <poll.h>
#include <sys/eventfd.h>
#include <sys/timerfd.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>

POLYBAR_NS

namespace modules {
  namespace timer_util {
    boot_timer::boot_timer() {
      m_timer = timerfd_create(CLOCK_BOOTTIME, TFD_CLOEXEC | TFD_NONBLOCK);
      m_event = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
      if (m_timer == -1 || m_event == -1) {
        if (m_timer != -1) {
          close(m_timer);
        }
        if (m_event != -1) {
          close(m_event);
        }
        m_timer = m_event = -1;
      }
    }

    boot_timer::~boot_timer() {
      if (valid()) {
        close(m_timer);
        close(m_event);
      }
    }

    bool boot_timer::valid() const {
      return m_timer != -1;
    }

    bool boot_timer::wait_until(chrono::nanoseconds deadline) {
      if (!valid()) {
        return false;
      }
      struct itimerspec spec {};
      auto secs = chrono::duration_cast<chrono::seconds>(deadline);
      spec.it_value.tv_sec = secs.count();
      spec.it_value.tv_nsec = (deadline - secs).count();
      if (spec.it_value.tv_sec <= 0 && spec.it_value.tv_nsec <= 0) {
        // 0 would disarm the timer: a deadline at or before boot has passed
        return false;
      }
      if (timerfd_settime(m_timer, TFD_TIMER_ABSTIME, &spec, nullptr) == -1) {
        return false;
      }

      struct pollfd fds[2] = {{m_timer, POLLIN, 0}, {m_event, POLLIN, 0}};
      while (poll(fds, 2, -1) == -1) {
        if (errno != EINTR) {
          return false;
        }
      }

      uint64_t count{0};
      bool woken = (fds[1].revents & POLLIN) != 0;
      if (woken) {
        // reset the event (a later wake() counts again)
        (void)!read(m_event, &count, sizeof(count));
      }
      if ((fds[0].revents & POLLIN) != 0) {
        (void)!read(m_timer, &count, sizeof(count));
      }
      return woken;
    }

    void boot_timer::wake() {
      if (valid()) {
        uint64_t one{1};
        (void)!write(m_event, &one, sizeof(one));
      }
    }
  }  // namespace timer_util
}  // namespace modules

POLYBAR_NS_END
