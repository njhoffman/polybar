#pragma once

#include <map>

#include "common.hpp"

POLYBAR_NS

/**
 * The actions each module type takes (`polybar-msg action '#NAME.ACTION'`),
 * for --list-actions and the completions. Modules register their actions when
 * they are constructed, which for some needs X; this table is kept in step
 * with those registrations by tests/unit_tests/components/module_actions.cpp,
 * which reads src/modules/ and include/modules/.
 */
namespace module_actions {
  struct action {
    string name;
    bool data; // takes data after a dot: #NAME.ACTION.DATA
  };

  /// The actions of every module (module_toggle, module_show, module_hide)
  const vector<action>& common();

  /// Module type ("internal/date") to its own actions; types without any are not in it
  const std::map<string, vector<action>>& table();

  /**
   * "NAME.ACTION" for each action of module NAME of type type: its own, then
   * the common ones; an action taking data ends with a dot ("i3.focus.").
   */
  vector<string> lines(const string& name, const string& type);
} // namespace module_actions

POLYBAR_NS_END
