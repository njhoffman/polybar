#include "modules/xwindow.hpp"

#include "drawtypes/label.hpp"
#include "modules/meta/base.inl"
#include "x11/atoms.hpp"
#include "x11/connection.hpp"

POLYBAR_NS

namespace modules {
  template class module<xwindow_module>;

  /**
   * Wrapper used to update the event mask of the
   * currently active to enable title tracking
   */
  active_window::active_window(connection& conn, xcb_window_t win) : m_connection(conn), m_window(win) {
    if (m_window != XCB_NONE) {
      m_connection.ensure_event_mask(m_window, XCB_EVENT_MASK_PROPERTY_CHANGE);
    }
  }

  /**
   * Deconstruct window object
   *
   * We deliberately don't reset the window's event mask here: other modules
   * (e.g. xworkspaces, which tracks WM_HINTS for urgency hints) may also be
   * subscribed to PropertyNotify events on this window and a blind reset to
   * XCB_EVENT_MASK_NO_EVENT would silently kill their subscription too
   * (see #3122).
   */
  active_window::~active_window() {}

  /**
   * Check if current window matches passed value
   */
  bool active_window::match(const xcb_window_t win) const {
    return m_window == win;
  }

  /**
   * Get the title by returning the first non-empty value of:
   *  _NET_WM_NAME
   *  _NET_WM_VISIBLE_NAME
   *  WM_NAME
   */
  string active_window::title() const {
    string title;

    if (!(title = ewmh_util::get_wm_name(m_window)).empty()) {
      return title;
    } else if (!(title = ewmh_util::get_visible_name(m_window)).empty()) {
      return title;
    } else if (!(title = icccm_util::get_wm_name(m_connection, m_window)).empty()) {
      return title;
    } else {
      return "";
    }
  }

  string active_window::instance_name() const {
    return icccm_util::get_wm_class(m_connection, m_window).first;
  }

  string active_window::class_name() const {
    return icccm_util::get_wm_class(m_connection, m_window).second;
  }

  /**
   * Construct module
   */
  xwindow_module::xwindow_module(const bar_settings& bar, string name_, const config& config)
      : static_module<xwindow_module>(bar, move(name_), config), m_connection(connection::make()) {
    // Initialize ewmh atoms
    ewmh_util::initialize();

    // Check if the WM supports _NET_ACTIVE_WINDOW
    if (!ewmh_util::supports(_NET_ACTIVE_WINDOW)) {
      throw module_error("The WM does not list _NET_ACTIVE_WINDOW as a supported hint");
    }

    m_pin_output = m_conf.get(name(), "pin-output", m_pin_output);
    m_pin_show_last = m_conf.get(name(), "pin-show-last", m_pin_show_last);
    if (m_pin_output) {
      // the window last active here may close while another monitor is active
      m_connection.ensure_event_mask(m_connection.root(), XCB_EVENT_MASK_PROPERTY_CHANGE);
    }

    // Add formats and elements
    m_formatter->add(DEFAULT_FORMAT, TAG_LABEL, {TAG_LABEL});

    if (m_formatter->has(TAG_LABEL)) {
      m_statelabels.emplace(state::ACTIVE, load_optional_label(m_conf, name(), "label", "%title%"));
      m_statelabels.emplace(state::EMPTY, load_optional_label(m_conf, name(), "label-empty", ""));
    }
  }

  /**
   * Handler for XCB_PROPERTY_NOTIFY events
   */
  void xwindow_module::handle(const evt::property_notify& evt) {
    if (evt->atom == _NET_ACTIVE_WINDOW) {
      reset_active_window();
      update();
    } else if (evt->atom == _NET_CURRENT_DESKTOP) {
      reset_active_window();
      update();
    } else if (m_pin_output && evt->window == m_connection.root() &&
               evt->atom == ewmh_util::initialize()->_NET_CLIENT_LIST) {
      // a window opened or closed: the one shown here may be gone
      if (!m_active || m_active->match(ewmh_util::get_active_window())) {
        return;
      }
      reset_active_window();
      update();
    } else if (evt->atom == _NET_WM_NAME || evt->atom == _NET_WM_VISIBLE_NAME || evt->atom == WM_NAME ||
               evt->atom == WM_CLASS) {
      // Only react to title-related changes on the window we currently
      // consider active; other windows may still have PROPERTY_CHANGE in
      // their event mask (e.g. set up by other modules) and we don't want to
      // redraw because of changes on windows that are no longer active.
      if (!m_active || !m_active->match(evt->window)) {
        return;
      }
      update();
    } else {
      return;
    }

    broadcast();
  }

  void xwindow_module::reset_active_window() {
    m_active.reset();
  }

  /**
   * Update the currently active window and query its title
   */
  /**
   * The window whose title to show: the active one, or with pin-output the
   * active one if it is on this bar's monitor, else (pin-show-last) the one
   * last active here while it is still shown here
   */
  xcb_window_t xwindow_module::window_to_show() {
    xcb_window_t active = ewmh_util::get_active_window();
    if (!m_pin_output) {
      return active;
    }
    if (active != XCB_NONE && shown_on_this_monitor(active)) {
      m_last_here = active;
      return active;
    }
    if (m_pin_show_last && m_last_here != XCB_NONE && shown_on_this_monitor(m_last_here)) {
      return m_last_here;
    }
    m_last_here = XCB_NONE;
    return XCB_NONE;
  }

  /**
   * Whether the window is mapped and its center lies on this bar's monitor
   */
  bool xwindow_module::shown_on_this_monitor(xcb_window_t win) const {
    try {
      auto attrs = m_connection.get_window_attributes(win);
      if (attrs->map_state != XCB_MAP_STATE_VIEWABLE) {
        return false;
      }
      auto geom = m_connection.get_geometry(win);
      auto center = m_connection.translate_coordinates(
          win, m_connection.root(), static_cast<int16_t>(geom->width / 2), static_cast<int16_t>(geom->height / 2));
      return m_bar.monitor && m_bar.monitor->contains(position{center->dst_x, center->dst_y});
    } catch (const std::exception&) {
      // the window is gone
      return false;
    }
  }

  void xwindow_module::update() {
    if (!m_active) {
      xcb_window_t win = window_to_show();
      if (win != XCB_NONE) {
        m_active = make_unique<active_window>(m_connection, win);
      }
    }

    if (!m_statelabels.empty()) {
      if (m_active) {
        m_label = m_statelabels.at(state::ACTIVE)->clone();
        m_label->reset_tokens();
        m_label->replace_token_literal("%title%", m_active->title());
        m_label->replace_token_literal("%instance%", m_active->instance_name());
        m_label->replace_token_literal("%class%", m_active->class_name());
      } else {
        m_label = m_statelabels.at(state::EMPTY)->clone();
      }
    }
  }

  /**
   * Output content as defined in the config
   */
  bool xwindow_module::build(builder* builder, const string& tag) const {
    if (tag == TAG_LABEL && m_label) {
      builder->node(m_label);
      return true;
    }
    return false;
  }
} // namespace modules

POLYBAR_NS_END
