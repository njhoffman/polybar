#include "components/module_actions.hpp"

#include <fstream>
#include <iterator>
#include <regex>
#include <set>

#include "common/test.hpp"
#include "utils/file.hpp"

using namespace polybar;

/*
 * The table must match what the modules register: each src/modules/X.cpp's
 * register_action(EVENT_...) calls, in order, with the names its header
 * include/modules/X.hpp gives those constants, under the type it declares.
 */
namespace {
  const string root = POLYBAR_SOURCE_DIR;

  string read(const string& path) {
    std::ifstream in(path);
    return string{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  }

  std::map<string, string> constants(const string& text, const std::regex& re) {
    std::map<string, string> found;
    for (std::sregex_iterator it(text.begin(), text.end(), re), end; it != end; ++it) {
      found[(*it)[1]] = (*it)[2];
    }
    return found;
  }

  vector<module_actions::action> registered(const string& source, const std::map<string, string>& events) {
    static const std::regex call(R"(register_action(_with_data)?\((EVENT_\w+))");
    vector<module_actions::action> actions;
    for (std::sregex_iterator it(source.begin(), source.end(), call), end; it != end; ++it) {
      auto name = events.find((*it)[2]);
      EXPECT_NE(events.end(), name) << (*it)[2];
      if (name != events.end()) {
        actions.push_back({name->second, (*it)[1].matched});
      }
    }
    return actions;
  }

  string describe(const vector<module_actions::action>& actions) {
    string out;
    for (const auto& a : actions) {
      out += a.name + (a.data ? "(data) " : " ");
    }
    return out;
  }
} // namespace

TEST(ModuleActions, tableMatchesTheModules) {
  static const std::regex type_value(R"#((\w+_TYPE)\[\] = "([^"]+)")#");
  static const std::regex event_value(R"#((EVENT_\w+) = "([^"]+)")#");
  static const std::regex type_of(R"(TYPE = (\w+_TYPE))");
  auto types = constants(read(root + "/include/modules/meta/types.hpp"), type_value);
  ASSERT_FALSE(types.empty());

  std::set<string> seen;
  for (const auto& file : file_util::list_files(root + "/src/modules")) {
    if (file.size() < 5 || file.compare(file.size() - 4, 4, ".cpp") != 0) {
      continue;
    }
    string stem = file.substr(0, file.size() - 4);
    string header = read(root + "/include/modules/" + stem + ".hpp");
    auto actions = registered(read(root + "/src/modules/" + file), constants(header, event_value));
    if (actions.empty()) {
      continue;
    }
    std::smatch m;
    ASSERT_TRUE(std::regex_search(header, m, type_of)) << stem;
    string type = types.at(m[1]);
    seen.insert(type);
    auto row = module_actions::table().find(type);
    ASSERT_NE(module_actions::table().end(), row) << type << " registers " << describe(actions);
    EXPECT_EQ(describe(actions), describe(row->second)) << type;
  }
  for (const auto& row : module_actions::table()) {
    EXPECT_EQ(1, seen.count(row.first)) << row.first << " is in the table but registers no action";
  }
}

TEST(ModuleActions, commonMatchesTheBase) {
  static const std::regex event_value(R"#((EVENT_MODULE_\w+) = "([^"]+)")#");
  auto events = constants(read(root + "/include/modules/meta/base.hpp"), event_value);
  auto actions = registered(read(root + "/include/modules/meta/base.inl"), events);
  EXPECT_EQ(describe(actions), describe(module_actions::common()));
}

TEST(ModuleActions, lines) {
  EXPECT_EQ((vector<string>{"ws.focus.", "ws.next", "ws.prev", "ws.module_toggle", "ws.module_show", "ws.module_hide"}),
      module_actions::lines("ws", "internal/i3"));
  // no actions of its own
  EXPECT_EQ((vector<string>{"s.module_toggle", "s.module_show", "s.module_hide"}),
      module_actions::lines("s", "custom/script"));
  // the deprecated name of alsa
  EXPECT_EQ("vol.dec", module_actions::lines("vol", "internal/volume").front());
}
