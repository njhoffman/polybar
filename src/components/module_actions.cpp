#include "components/module_actions.hpp"

POLYBAR_NS

namespace module_actions {
  const vector<action>& common() {
    static const vector<action> actions{{"module_toggle", false}, {"module_show", false}, {"module_hide", false}};
    return actions;
  }

  const std::map<string, vector<action>>& table() {
    // clang-format off
    static const std::map<string, vector<action>> actions{
        {"internal/alsa", {{"dec", false}, {"inc", false}, {"toggle", false}}},
        {"internal/backlight", {{"dec", false}, {"inc", false}}},
        {"internal/bspwm", {{"focus", true}, {"next", false}, {"prev", false}}},
        {"internal/date", {{"toggle", false}}},
        {"internal/i3", {{"focus", true}, {"next", false}, {"prev", false}}},
        {"internal/mpd", {{"play", false}, {"pause", false}, {"stop", false}, {"prev", false}, {"next", false},
                             {"repeat", false}, {"single", false}, {"random", false}, {"consume", false}, {"seek", true}}},
        {"internal/pulseaudio", {{"dec", false}, {"inc", false}, {"toggle", false}}},
        {"internal/xbacklight", {{"inc", false}, {"dec", false}}},
        {"internal/xkeyboard", {{"switch", false}}},
        {"internal/xworkspaces", {{"focus", true}, {"next", false}, {"prev", false}}},
        {"custom/ipc", {{"send", true}, {"hook", true}, {"next", false}, {"prev", false}, {"reset", false}}},
        {"custom/menu", {{"open", true}, {"close", false}, {"exec", true}}},
    };
    // clang-format on
    return actions;
  }

  vector<string> lines(const string& name, const string& type) {
    vector<string> out;
    // internal/volume is the deprecated name of internal/alsa
    auto it = table().find(type == "internal/volume" ? "internal/alsa" : type);
    if (it != table().end()) {
      for (const auto& a : it->second) {
        out.push_back(name + "." + a.name + (a.data ? "." : ""));
      }
    }
    for (const auto& a : common()) {
      out.push_back(name + "." + a.name);
    }
    return out;
  }
} // namespace module_actions

POLYBAR_NS_END
