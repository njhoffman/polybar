#include "adapters/pulseaudio.hpp"

#include <algorithm>

#include "components/logger.hpp"

POLYBAR_NS

namespace {
  /*
   * Holds the threaded mainloop's lock for a scope, so that a throw cannot leave
   * it locked.
   */
  class loop_lock {
   public:
    explicit loop_lock(pa_threaded_mainloop* loop) : m_loop(loop) {
      pa_threaded_mainloop_lock(m_loop);
    }
    ~loop_lock() {
      pa_threaded_mainloop_unlock(m_loop);
    }
    loop_lock(const loop_lock&) = delete;
    loop_lock& operator=(const loop_lock&) = delete;

   private:
    pa_threaded_mainloop* m_loop;
  };
} // namespace

/**
 * Construct pulseaudio object
 *
 * Throws pulseaudio_error when the first connection fails. A connection lost
 * later is retried (see wait()).
 */
pulseaudio::pulseaudio(const logger& logger, string&& sink_name, bool max_volume, std::function<void()> on_event)
    : m_log(logger), m_on_event(move(on_event)), spec_s_name(sink_name) {
  m_max_volume = max_volume ? PA_VOLUME_UI_MAX : PA_VOLUME_NORM;
  connect();
}

/**
 * Deconstruct pulseaudio
 */
pulseaudio::~pulseaudio() {
  disconnect();
}

/**
 * Connect to the server: create the mainloop and context, find the sink,
 * subscribe to sink and server events and read the volume.
 *
 * On failure everything is freed again and pulseaudio_error is thrown.
 */
void pulseaudio::connect() {
  m_mainloop = pa_threaded_mainloop_new();
  if (!m_mainloop) {
    throw pulseaudio_error("Could not create pulseaudio threaded mainloop.");
  }
  pa_threaded_mainloop_lock(m_mainloop);

  const auto fail = [this](const string& msg) {
    pa_threaded_mainloop_unlock(m_mainloop);
    disconnect();
    throw pulseaudio_error(msg);
  };

  m_context = pa_context_new(pa_threaded_mainloop_get_api(m_mainloop), "polybar");
  if (!m_context) {
    fail("Could not create pulseaudio context.");
  }

  pa_context_set_state_callback(m_context, context_state_callback, this);

  m_state_callback_signal = false;

  if (pa_context_connect(m_context, nullptr, PA_CONTEXT_NOFLAGS, nullptr) < 0) {
    fail("Could not connect pulseaudio context.");
  }

  if (pa_threaded_mainloop_start(m_mainloop) < 0) {
    fail("Could not start pulseaudio mainloop.");
  }

  m_log.trace("pulseaudio: started mainloop");

  /*
   * Only wait for signal from the context state callback, if it has not
   * already signalled the mainloop since pa_context_connect was called,
   * otherwise, we would wait forever.
   *
   * The while loop ensures spurious wakeups are handled.
   */
  while (!m_state_callback_signal) {
    pa_threaded_mainloop_wait(m_mainloop);
  }

  if (pa_context_get_state(m_context) != PA_CONTEXT_READY) {
    fail("Could not connect to pulseaudio server.");
  }

  s_name.clear();
  m_index = 0;
  if (!spec_s_name.empty()) {
    if (!wait_loop(pa_context_get_sink_info_by_name(m_context, spec_s_name.c_str(), sink_info_callback, this))) {
      fail("Could not look up sink " + spec_s_name + ".");
    }
  }
  if (s_name.empty()) {
    // get the sink index
    if (!wait_loop(pa_context_get_sink_info_by_name(m_context, DEFAULT_SINK, sink_info_callback, this))) {
      fail("Could not look up the default sink.");
    }
    m_log.notice("pulseaudio: using default sink %s", s_name);
  } else {
    m_log.trace("pulseaudio: using sink %s", s_name);
  }

  auto event_types = static_cast<pa_subscription_mask_t>(PA_SUBSCRIPTION_MASK_SINK | PA_SUBSCRIPTION_MASK_SERVER);
  if (!wait_loop(pa_context_subscribe(m_context, event_types, simple_callback, this)) || !success) {
    fail("Failed to subscribe to sink.");
  }
  pa_context_set_subscribe_callback(m_context, subscribe_callback, this);

  if (!update_volume()) {
    fail("Could not read the sink volume.");
  }

  m_events = queue{};
  m_connected = true;
  pa_threaded_mainloop_unlock(m_mainloop);
}

/**
 * Stop the mainloop and free the context and mainloop, whatever state they are
 * in. Must not be called with the mainloop lock held.
 */
void pulseaudio::disconnect() {
  m_connected = false;
  if (m_mainloop) {
    pa_threaded_mainloop_stop(m_mainloop);
  }
  if (m_context) {
    // our own disconnect must not count as a lost connection
    pa_context_set_state_callback(m_context, nullptr, nullptr);
    pa_context_set_subscribe_callback(m_context, nullptr, nullptr);
    pa_context_disconnect(m_context);
    pa_context_unref(m_context);
    m_context = nullptr;
  }
  if (m_mainloop) {
    pa_threaded_mainloop_free(m_mainloop);
    m_mainloop = nullptr;
  }
}

/**
 * One reconnect attempt; on failure the next one is scheduled with doubling
 * backoff (RECONNECT_MIN to RECONNECT_MAX).
 */
void pulseaudio::reconnect() {
  disconnect();
  try {
    connect();
    m_log.notice("pulseaudio: reconnected to the sound server");
    m_backoff = RECONNECT_MIN;
    m_reported_ignored = false;
  } catch (const pulseaudio_error& err) {
    if (m_backoff == RECONNECT_MIN) {
      m_log.warn("pulseaudio: cannot reconnect yet (%s); retrying up to every %d s", err.what(),
          static_cast<int>(RECONNECT_MAX.count() / 1000));
    }
    m_next_attempt = std::chrono::steady_clock::now() + m_backoff;
    m_backoff = std::min(m_backoff * 2, RECONNECT_MAX);
  }
}

/**
 * Called when an operation could not be started or did not complete. If the
 * context is gone, the connection is marked lost; otherwise it was this
 * operation that failed, and pulseaudio_error is thrown.
 */
void pulseaudio::lost_connection(const char* what) {
  if (pa_context_get_state(m_context) == PA_CONTEXT_READY) {
    throw pulseaudio_error(string{"Failed to "} + what + ": " + pa_strerror(pa_context_errno(m_context)));
  }
  if (m_connected.exchange(false)) {
    m_log.warn("pulseaudio: connection to the sound server lost (%s)", what);
  }
}

bool pulseaudio::is_connected() const {
  return m_connected;
}

/**
 * Get sink name
 */
const string& pulseaudio::get_name() {
  return s_name;
}

/**
 * Wait for events
 */
bool pulseaudio::wait() {
  std::lock_guard<std::recursive_mutex> guard(m_mutex);
  if (!m_connected) {
    return std::chrono::steady_clock::now() >= m_next_attempt;
  }
  loop_lock lock(m_mainloop);
  return !m_events.empty();
}

/**
 * Process queued pulseaudio events, or try to reconnect when the connection
 * was lost.
 */
int pulseaudio::process_events() {
  std::lock_guard<std::recursive_mutex> guard(m_mutex);
  if (!m_connected) {
    reconnect();
    return 1;
  }

  loop_lock lock(m_mainloop);
  int ret = m_events.size();
  // clear the queue
  while (!m_events.empty()) {
    bool ok = true;
    switch (m_events.front()) {
      // try to get specified sink
      case evtype::NEW:
        // redundant if already using specified sink
        if (!spec_s_name.empty()) {
          ok = wait_loop(pa_context_get_sink_info_by_name(m_context, spec_s_name.c_str(), sink_info_callback, this));
          break;
        }
        // FALLTHRU
      case evtype::SERVER:
        // don't fallthrough only if always using default sink
        if (!spec_s_name.empty()) {
          break;
        }
        // FALLTHRU
      // get default sink
      case evtype::REMOVE:
        ok = wait_loop(pa_context_get_sink_info_by_name(m_context, DEFAULT_SINK, sink_info_callback, this));
        if (ok && spec_s_name != s_name) {
          m_log.notice("pulseaudio: using default sink %s", s_name);
        }
        break;
      default:
        break;
    }
    if (!ok || !update_volume()) {
      // the connection went away mid-way; wait() schedules the reconnect
      if (m_connected.exchange(false)) {
        m_log.warn("pulseaudio: connection to the sound server lost");
      }
      m_events = queue{};
      break;
    }
    m_events.pop();
  }
  return ret;
}

/**
 * Get volume in percentage
 */
int pulseaudio::get_volume() {
  std::lock_guard<std::recursive_mutex> guard(m_mutex);
  // alternatively, user pa_cvolume_avg_mask() to average selected channels
  return static_cast<int>(pa_cvolume_max(&cv) * 100.0f / PA_VOLUME_NORM + 0.5f);
}

/**
 * Get volume in decibels
 */
double pulseaudio::get_decibels() {
  std::lock_guard<std::recursive_mutex> guard(m_mutex);
  return pa_sw_volume_to_dB(pa_cvolume_max(&cv));
}

/**
 * Set volume to given percentage
 */
void pulseaudio::set_volume(float percentage) {
  std::lock_guard<std::recursive_mutex> guard(m_mutex);
  if (!m_connected) {
    if (!m_reported_ignored) {
      m_log.notice("pulseaudio: not connected to the sound server; ignoring volume and mute changes");
      m_reported_ignored = true;
    }
    return;
  }
  loop_lock lock(m_mainloop);
  pa_volume_t vol = math_util::percentage_to_value<pa_volume_t>(percentage, PA_VOLUME_MUTED, PA_VOLUME_NORM);
  pa_cvolume_scale(&cv, vol);
  set_sink_volume("set sink volume");
}

/**
 * Increment or decrement volume by given percentage (prevents accumulation of rounding errors from get_volume)
 */
void pulseaudio::inc_volume(int delta_perc) {
  std::lock_guard<std::recursive_mutex> guard(m_mutex);
  if (!m_connected) {
    if (!m_reported_ignored) {
      m_log.notice("pulseaudio: not connected to the sound server; ignoring volume and mute changes");
      m_reported_ignored = true;
    }
    return;
  }
  loop_lock lock(m_mainloop);
  pa_volume_t vol = math_util::percentage_to_value<pa_volume_t>(abs(delta_perc), PA_VOLUME_NORM);

  if (delta_perc > 0) {
    for (int i = 0; i < cv.channels; i++) {
      if (cv.values[i] + vol <= m_max_volume) {
        cv.values[i] += vol;
      } else if (cv.values[i] < m_max_volume) {
        cv.values[i] = m_max_volume;
      } else {
        m_log.notice("pulseaudio: maximum volume reached on channel %d", i);
      }
    }
  } else {
    for (int i = 0; i < cv.channels; i++) {
      if (cv.values[i] > vol) {
        cv.values[i] -= vol;
      } else if (cv.values[i] > 0) {
        cv.values[i] = 0;
      } else {
        m_log.notice("pulseaudio: minimum volume reached on channel %d", i);
      }
    }
  }

  set_sink_volume("set sink volume");
}

/**
 * Send cv to the sink. Called with m_mutex and the mainloop lock held.
 */
void pulseaudio::set_sink_volume(const char* what) {
  if (!wait_loop(pa_context_set_sink_volume_by_index(m_context, m_index, &cv, simple_callback, this))) {
    lost_connection(what);
    return;
  }
  if (!success) {
    throw pulseaudio_error("Failed to set sink volume.");
  }
}

/**
 * Set mute state
 */
void pulseaudio::set_mute(bool mode) {
  std::lock_guard<std::recursive_mutex> guard(m_mutex);
  if (!m_connected) {
    if (!m_reported_ignored) {
      m_log.notice("pulseaudio: not connected to the sound server; ignoring volume and mute changes");
      m_reported_ignored = true;
    }
    return;
  }
  loop_lock lock(m_mainloop);
  if (!wait_loop(pa_context_set_sink_mute_by_index(m_context, m_index, mode, simple_callback, this))) {
    lost_connection("mute sink");
    return;
  }
  if (!success) {
    throw pulseaudio_error("Failed to mute sink.");
  }
}

/**
 * Toggle mute state
 */
void pulseaudio::toggle_mute() {
  std::lock_guard<std::recursive_mutex> guard(m_mutex);
  set_mute(!is_muted());
}

/**
 * Get current mute state
 */
bool pulseaudio::is_muted() {
  std::lock_guard<std::recursive_mutex> guard(m_mutex);
  return muted;
}

/**
 * Update local volume cache. Called with the mainloop lock held.
 */
bool pulseaudio::update_volume() {
  return wait_loop(pa_context_get_sink_info_by_index(m_context, m_index, get_sink_volume_callback, this));
}

/**
 * Callback when getting volume
 */
void pulseaudio::get_sink_volume_callback(pa_context*, const pa_sink_info* info, int, void* userdata) {
  pulseaudio* This = static_cast<pulseaudio*>(userdata);
  if (info) {
    This->cv = info->volume;
    This->muted = info->mute;
  }
  pa_threaded_mainloop_signal(This->m_mainloop, 0);
}

/**
 * Callback when subscribing to changes
 */
void pulseaudio::subscribe_callback(pa_context*, pa_subscription_event_type_t t, uint32_t idx, void* userdata) {
  pulseaudio* This = static_cast<pulseaudio*>(userdata);
  switch (t & PA_SUBSCRIPTION_EVENT_FACILITY_MASK) {
    case PA_SUBSCRIPTION_EVENT_SERVER:
      switch (t & PA_SUBSCRIPTION_EVENT_TYPE_MASK) {
        case PA_SUBSCRIPTION_EVENT_CHANGE:
          This->m_events.emplace(evtype::SERVER);
          break;
      }
      break;
    case PA_SUBSCRIPTION_EVENT_SINK:
      switch (t & PA_SUBSCRIPTION_EVENT_TYPE_MASK) {
        case PA_SUBSCRIPTION_EVENT_NEW:
          This->m_events.emplace(evtype::NEW);
          break;
        case PA_SUBSCRIPTION_EVENT_CHANGE:
          if (idx == This->m_index)
            This->m_events.emplace(evtype::CHANGE);
          break;
        case PA_SUBSCRIPTION_EVENT_REMOVE:
          if (idx == This->m_index)
            This->m_events.emplace(evtype::REMOVE);
          break;
      }
      break;
  }
  pa_threaded_mainloop_signal(This->m_mainloop, 0);
  if (This->m_on_event && !This->m_events.empty()) {
    This->m_on_event();
  }
}

/**
 * Simple callback to check for success
 */
void pulseaudio::simple_callback(pa_context*, int success, void* userdata) {
  pulseaudio* This = static_cast<pulseaudio*>(userdata);
  This->success = success;
  pa_threaded_mainloop_signal(This->m_mainloop, 0);
}

/**
 * Callback when getting sink info & existence
 */
void pulseaudio::sink_info_callback(pa_context*, const pa_sink_info* info, int eol, void* userdata) {
  pulseaudio* This = static_cast<pulseaudio*>(userdata);
  if (!eol && info) {
    This->m_index = info->index;
    This->s_name = info->name;
  }
  pa_threaded_mainloop_signal(This->m_mainloop, 0);
}

/**
 * Callback when context state changes
 */
void pulseaudio::context_state_callback(pa_context* context, void* userdata) {
  pulseaudio* This = static_cast<pulseaudio*>(userdata);
  switch (pa_context_get_state(context)) {
    case PA_CONTEXT_TERMINATED:
    case PA_CONTEXT_FAILED:
      // the server went away (restart, crash); wait() schedules the reconnect
      if (This->m_connected.exchange(false)) {
        This->m_log.warn(
            "pulseaudio: connection to the sound server lost (%s)", pa_strerror(pa_context_errno(context)));
        if (This->m_on_event) {
          This->m_on_event();
        }
      }
      // FALLTHRU
    case PA_CONTEXT_READY:
      This->m_state_callback_signal = true;
      pa_threaded_mainloop_signal(This->m_mainloop, 0);
      break;

    case PA_CONTEXT_UNCONNECTED:
    case PA_CONTEXT_CONNECTING:
    case PA_CONTEXT_AUTHORIZING:
    case PA_CONTEXT_SETTING_NAME:
      break;
  }
}

/**
 * Wait for an operation with the mainloop lock held. Returns false when there
 * is no operation (pa_context_* returned NULL: no connection or invalid
 * arguments) or it was cancelled (the connection went away while waiting).
 */
bool pulseaudio::wait_loop(pa_operation* op) {
  if (!op) {
    return false;
  }
  while (pa_operation_get_state(op) == PA_OPERATION_RUNNING) {
    pa_threaded_mainloop_wait(m_mainloop);
  }
  bool done = pa_operation_get_state(op) == PA_OPERATION_DONE;
  pa_operation_unref(op);
  return done;
}

POLYBAR_NS_END
