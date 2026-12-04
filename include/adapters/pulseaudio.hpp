#pragma once

#include <pulse/pulseaudio.h>

#include <atomic>
#include <chrono>
#include <functional>
#include <mutex>
#include <queue>

#include "common.hpp"
#include "errors.hpp"
#include "settings.hpp"
#include "utils/math.hpp"
// fwd
struct pa_context;
struct pa_threaded_mainloop;
struct pa_cvolume;
typedef struct pa_context pa_context;
typedef struct pa_threaded_mainloop pa_threaded_mainloop;

POLYBAR_NS
class logger;

DEFINE_ERROR(pulseaudio_error);

class pulseaudio {
  // events to add to our queue
  enum class evtype { NEW = 0, CHANGE, REMOVE, SERVER };
  using queue = std::queue<evtype>;

 public:
  /*
   * on_event runs on the mainloop thread whenever wait() may have become true:
   * a subscribed event was queued, or the connection was lost. It must not
   * call back into this object (the mainloop lock is held).
   */
  explicit pulseaudio(
      const logger& logger, string&& sink_name, bool m_max_volume, std::function<void()> on_event = {});
  ~pulseaudio();

  pulseaudio(const pulseaudio& o) = delete;
  pulseaudio& operator=(const pulseaudio& o) = delete;

  const string& get_name();

  /*
   * True when there are events to process, or when the connection to the sound
   * server was lost and the next reconnect attempt is due.
   */
  bool wait();
  int process_events();
  bool is_connected() const;

  int get_volume();
  double get_decibels();
  void set_volume(float percentage);
  void inc_volume(int delta_perc);
  void set_mute(bool mode);
  void toggle_mute();
  bool is_muted();

 private:
  bool update_volume();
  static void check_mute_callback(pa_context* context, const pa_sink_info* info, int eol, void* userdata);
  static void get_sink_volume_callback(pa_context* context, const pa_sink_info* info, int is_last, void* userdata);
  static void subscribe_callback(pa_context* context, pa_subscription_event_type_t t, uint32_t idx, void* userdata);
  static void simple_callback(pa_context* context, int success, void* userdata);
  static void sink_info_callback(pa_context* context, const pa_sink_info* info, int eol, void* userdata);
  static void context_state_callback(pa_context* context, void* userdata);

  void connect();
  void disconnect();
  void reconnect();
  void lost_connection(const char* what);
  bool wait_loop(pa_operation* op);
  void set_sink_volume(const char* what);

  const logger& m_log;
  const std::function<void()> m_on_event;

  /**
   * Has context_state_callback signalled the mainloop during connection.
   */
  std::atomic_bool m_state_callback_signal{false};

  // used for temporary callback results
  int success{0};
  pa_cvolume cv{};
  bool muted{false};
  // default sink name
  static constexpr auto DEFAULT_SINK = "@DEFAULT_SINK@";

  pa_context* m_context{nullptr};
  pa_threaded_mainloop* m_mainloop{nullptr};

  queue m_events;

  /*
   * Serializes the public operations (actions run on the controller thread,
   * updates on the module thread) against replacing the context on reconnect.
   */
  mutable std::recursive_mutex m_mutex;

  /*
   * Cleared by context_state_callback when the server goes away; while false,
   * wait() schedules reconnect attempts and the volume and mute calls do nothing.
   */
  std::atomic_bool m_connected{false};
  std::chrono::steady_clock::time_point m_next_attempt{};
  std::chrono::milliseconds m_backoff{RECONNECT_MIN};
  bool m_reported_ignored{false};
  static constexpr std::chrono::milliseconds RECONNECT_MIN{500};
  static constexpr std::chrono::milliseconds RECONNECT_MAX{10000};

  // specified sink name
  string spec_s_name;
  string s_name;
  uint32_t m_index{0};

  pa_volume_t m_max_volume{PA_VOLUME_UI_MAX};
};

POLYBAR_NS_END
