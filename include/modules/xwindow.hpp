#pragma once

#include "modules/meta/event_handler.hpp"
#include "modules/meta/static_module.hpp"
#include "modules/meta/types.hpp"
#include "x11/ewmh.hpp"
#include "x11/icccm.hpp"
#include "x11/window.hpp"

POLYBAR_NS

class connection;

namespace modules {
  class active_window : public non_copyable_mixin, public non_movable_mixin {
   public:
    explicit active_window(connection& conn, xcb_window_t win);
    ~active_window();

    bool match(xcb_window_t win) const;
    string title() const;
    string instance_name() const;
    string class_name() const;

   private:
    connection& m_connection;
    xcb_window_t m_window{XCB_NONE};
  };

  /**
   * Module used to display information about the
   * currently active X window.
   */
  class xwindow_module : public static_module<xwindow_module>, public event_handler<evt::property_notify> {
   public:
    enum class state { NONE, ACTIVE, EMPTY };
    explicit xwindow_module(const bar_settings&, string, const config&);

    void update();
    bool build(builder* builder, const string& tag) const;

    static constexpr auto TYPE = XWINDOW_TYPE;

   protected:
    void handle(const evt::property_notify& evt) override;

    void reset_active_window();
    xcb_window_t window_to_show();
    bool shown_on_this_monitor(xcb_window_t win) const;

   private:
    static constexpr const char* TAG_LABEL{"<label>"};

    connection& m_connection;
    unique_ptr<active_window> m_active;
    map<state, label_t> m_statelabels;
    label_t m_label;

    /*
     * pin-output: show the active window only if it is on this bar's monitor;
     * pin-show-last: otherwise the window last active on it, while it is
     * still shown there (else label-empty)
     */
    bool m_pin_output{false};
    bool m_pin_show_last{false};
    xcb_window_t m_last_here{XCB_NONE};
  };
} // namespace modules

POLYBAR_NS_END
