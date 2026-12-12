#include "components/cli.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>

#include "common/test.hpp"
#include "components/logger.hpp"

using namespace polybar;

namespace {
  const vector<string> programs{"polybar", "polybar-msg"};

  bool has(const string& haystack, const string& needle) {
    return haystack.find(needle) != string::npos;
  }

  command_line::options options_of(const string& program) {
    return program == "polybar" ? cli::polybar_options() : cli::msg_options();
  }

  // every page of program: its own, each command's and each topic's
  vector<cli_help::page> every_page(const string& program) {
    vector<cli_help::page> pages{cli::help_page(program, "")};
    for (const auto& c : cli::commands(program)) {
      pages.push_back(cli::help_page(program, c.first));
    }
    for (const auto& t : cli::topics(program)) {
      pages.push_back(cli::help_page(program, t.first));
    }
    return pages;
  }

  string read_file(const string& path) {
    std::ifstream in(path);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
  }
}  // namespace

TEST(Cli, everySwitchHasOneHelpRow) {
  for (const auto& program : programs) {
    auto page = cli::help_page(program, "");
    for (const auto& o : options_of(program)) {
      int found = 0;
      for (const auto& r : page.switches) {
        bool short_ok = o.flag.empty() || r.name.compare(0, o.flag.size(), o.flag) == 0;
        bool long_ok = o.flag_long.empty() || has(r.name, o.flag_long);
        if (!r.name.empty() && short_ok && long_ok) {
          found++;
          EXPECT_EQ(o.desc, r.desc) << o.flag_long;
          if (!o.token.empty()) {
            EXPECT_TRUE(has(r.name, o.token)) << r.name;
          }
        }
      }
      EXPECT_EQ(1, found) << program << " " << o.flag << " " << o.flag_long;
    }
  }
}

TEST(Cli, switchNames) {
  auto page = cli::polybar_help();
  auto name_of = [&](const string& desc_start) {
    for (const auto& r : page.switches) {
      if (r.desc.compare(0, desc_start.size(), desc_start) == 0) {
        return r.name;
      }
    }
    return string{};
  };
  EXPECT_EQ("-c, --config=FILE", name_of("The config file"));
  EXPECT_EQ("    --list-bars", name_of("Print the names of the config's bars"));
  EXPECT_EQ("    --completion=SHELL", name_of("Print a completion script"));
  EXPECT_EQ("-r, --reload", name_of("Restart the bar"));
  bool p_seen = false;
  for (const auto& r : cli::msg_help().switches) {
    p_seen = p_seen || r.name == "-p PID";
  }
  EXPECT_TRUE(p_seen);
}

TEST(Cli, everyPageFollowsTheFormat) {
  for (const auto& program : programs) {
    for (const auto& page : every_page(program)) {
      EXPECT_EQ(0, page.name.compare(0, program.size(), program)) << page.name;
      EXPECT_FALSE(page.summary.empty()) << page.name;
      EXPECT_LE(page.summary.size(), 70) << page.name;
      EXPECT_NE('.', page.summary.back()) << page.name;
      EXPECT_FALSE(page.usage.empty()) << page.name;
      for (const auto& u : page.usage) {
        EXPECT_EQ(0, u.compare(0, program.size() + 1, program + " ")) << u;
      }
      EXPECT_FALSE(page.description.empty()) << page.name;
      EXPECT_GE(page.examples.size(), 1) << page.name;
      EXPECT_LE(page.examples.size(), 5) << page.name;
      for (const auto& e : page.examples) {
        // whole commands, starting with the tool's name
        EXPECT_EQ(0, e.command.compare(0, 8, "polybar ") == 0 || e.command.compare(0, 12, "polybar-msg ") == 0 ? 0 : 1)
            << e.command;
        EXPECT_FALSE(e.desc.empty()) << e.command;
      }
    }
  }
}

TEST(Cli, commandAndTopicSummariesAreTheirPagesLineOne) {
  for (const auto& program : programs) {
    for (const auto& list : {cli::commands(program), cli::topics(program)}) {
      for (const auto& item : list) {
        auto page = cli::help_page(program, item.first);
        EXPECT_EQ(program + " " + item.first, page.name);
        EXPECT_EQ(item.second, page.summary);
      }
    }
    // and the Commands list of the program's page says the same
    auto main = cli::help_page(program, "");
    ASSERT_EQ(cli::commands(program).size(), main.commands.size());
    for (size_t i = 0; i < main.commands.size(); i++) {
      EXPECT_EQ(cli::commands(program)[i].first, main.commands[i].name);
      EXPECT_EQ(cli::commands(program)[i].second, main.commands[i].desc);
    }
  }
}

TEST(Cli, everyValueASwitchTakesIsATopic) {
  for (const auto& program : programs) {
    auto topics = cli::topics(program);
    for (const auto& o : options_of(program)) {
      for (const auto& v : o.values) {
        bool found = false;
        for (const auto& t : topics) {
          found = found || t.first == v;
        }
        EXPECT_TRUE(found) << program << " " << o.flag_long << " " << v;
      }
    }
  }
  // polybar-msg cmd's values too
  for (const char* v : {"show", "hide", "toggle", "restart", "quit"}) {
    EXPECT_NO_THROW(cli::msg_help(v)) << v;
  }
}

TEST(Cli, unknownTopics) {
  EXPECT_THROW(cli::polybar_help("nope"), std::invalid_argument);
  EXPECT_THROW(cli::msg_help("nope"), std::invalid_argument);
  // a value of the other program is no topic here
  EXPECT_THROW(cli::polybar_help("toggle"), std::invalid_argument);
  EXPECT_THROW(cli::msg_help("trace"), std::invalid_argument);
}

TEST(Cli, subcommandPagesEndSwitchesWithTheGlobalOnes) {
  for (const char* c : {"action", "cmd", "hook"}) {
    auto page = cli::msg_help(c);
    EXPECT_EQ("polybar-msg --help", page.global_switches) << c;
    EXPECT_TRUE(page.switches.empty()) << c;
    EXPECT_FALSE(page.arguments.empty()) << c;
  }
}

TEST(Cli, helpTopic) {
  using opt = std::optional<string>;
  EXPECT_EQ(opt{}, cli::help_topic("polybar", {"top"}));
  EXPECT_EQ(opt{""}, cli::help_topic("polybar", {"--help"}));
  EXPECT_EQ(opt{""}, cli::help_topic("polybar", {"-h"}));
  EXPECT_EQ(opt{""}, cli::help_topic("polybar", {"top", "-r", "--help"}));
  EXPECT_EQ(opt{""}, cli::help_topic("polybar", {"help"}));
  EXPECT_EQ(opt{"trace"}, cli::help_topic("polybar", {"help", "trace"}));
  EXPECT_EQ(opt{"help"}, cli::help_topic("polybar", {"help", "--help"}));
  // the value of a switch is no operand
  EXPECT_EQ(opt{}, cli::help_topic("polybar", {"-c", "help", "top"}));
  EXPECT_EQ(opt{"zsh"}, cli::help_topic("polybar", {"-c", "x.ini", "help", "zsh"}));
  // after --, help is a bar's name
  EXPECT_EQ(opt{}, cli::help_topic("polybar", {"--", "help"}));

  EXPECT_EQ(opt{}, cli::help_topic("polybar-msg", {"cmd", "toggle"}));
  EXPECT_EQ(opt{""}, cli::help_topic("polybar-msg", {"--help"}));
  EXPECT_EQ(opt{"cmd"}, cli::help_topic("polybar-msg", {"cmd", "--help"}));
  EXPECT_EQ(opt{"cmd"}, cli::help_topic("polybar-msg", {"-p", "123", "cmd", "-h"}));
  EXPECT_EQ(opt{"action"}, cli::help_topic("polybar-msg", {"action", "#date.toggle", "--help"}));
  EXPECT_EQ(opt{"cmd"}, cli::help_topic("polybar-msg", {"help", "cmd"}));
  EXPECT_EQ(opt{"toggle"}, cli::help_topic("polybar-msg", {"help", "toggle"}));
  EXPECT_EQ(opt{""}, cli::help_topic("polybar-msg", {"help"}));
  // an unknown command's --help is the program's page
  EXPECT_EQ(opt{""}, cli::help_topic("polybar-msg", {"bogus", "--help"}));
}

TEST(Cli, manPagesNameEverySwitchAndCommand) {
  const std::map<string, string> pages{
      {"polybar", "/doc/man/polybar.1.rst"}, {"polybar-msg", "/doc/man/polybar-msg.1.rst"}};
  for (const auto& program : programs) {
    string man = read_file(string{POLYBAR_SOURCE_DIR} + pages.at(program));
    ASSERT_FALSE(man.empty()) << pages.at(program);
    for (const auto& o : options_of(program)) {
      for (const auto& f : {o.flag, o.flag_long}) {
        if (!f.empty()) {
          EXPECT_TRUE(has(man, f)) << pages.at(program) << " lacks " << f;
        }
      }
    }
    for (const auto& c : cli::commands(program)) {
      EXPECT_TRUE(has(man, "\n**" + c.first + "**")) << pages.at(program) << " lacks command " << c.first;
    }
  }
}

TEST(Cli, completionShellsAreTheOptionChoices) {
  for (const auto& opts : {cli::polybar_options(), cli::msg_options()}) {
    bool seen = false;
    for (const auto& o : opts) {
      if (o.flag_long == "--completion") {
        seen = true;
        EXPECT_EQ(cli::completion_shells(), o.values);
      }
    }
    EXPECT_TRUE(seen);
  }
}

TEST(Cli, completionScriptsNameEveryOption) {
  const std::map<string, command_line::options> programs{
      {"polybar", cli::polybar_options()}, {"polybar-msg", cli::msg_options()}};
  for (const auto& prog : programs) {
    for (const auto& shell : cli::completion_shells()) {
      string script = cli::completion(prog.first, shell);
      for (const auto& o : prog.second) {
        if (!o.flag_long.empty()) {
          // zsh and bash spell the flag, fish names it after -l
          EXPECT_TRUE(has(script, o.flag_long) || has(script, "-l " + o.flag_long.substr(2)))
              << prog.first << " " << shell << " " << o.flag_long;
        }
        if (!o.flag.empty()) {
          EXPECT_TRUE(has(script, o.flag) || has(script, "-s " + o.flag.substr(1)))
              << prog.first << " " << shell << " " << o.flag;
        }
      }
    }
  }
}

TEST(Cli, completionScriptHeaders) {
  EXPECT_EQ(0, cli::completion("polybar", "zsh").find("#compdef polybar\n"));
  EXPECT_EQ(0, cli::completion("polybar-msg", "zsh").find("#compdef polybar-msg\n"));
  EXPECT_TRUE(has(cli::completion("polybar", "bash"), "\ncomplete -F _polybar polybar\n"));
  EXPECT_TRUE(has(cli::completion("polybar-msg", "bash"), "\ncomplete -F _polybar_msg polybar-msg\n"));
  EXPECT_TRUE(has(cli::completion("polybar", "fish"), "\ncomplete -c polybar -f\n"));
  EXPECT_TRUE(has(cli::completion("polybar-msg", "fish"), "\ncomplete -c polybar-msg -f\n"));
}

TEST(Cli, zshSpecs) {
  string zsh = cli::completion("polybar", "zsh");
  EXPECT_TRUE(has(zsh, "'(- *)'{-h,--help}'[Show this help and exit]'"));
  // values with their topics' summaries
  EXPECT_TRUE(has(zsh,
      "'(-l --log)'{-l+,--log=}'[Log verbosity (error, warning, notice, info, trace; default: notice)]"
      ":level:((error\\:\"Log errors only\" warning\\:\"Log errors and warnings\""));
  EXPECT_TRUE(has(zsh, ":file:_files'"));
  EXPECT_TRUE(has(zsh, ":param:_polybar_keys'"));
  EXPECT_TRUE(has(zsh, "'(--list-bars)'--list-bars'["));
  // brackets and apostrophes in a description are escaped
  EXPECT_TRUE(has(zsh, "every \\[module/NAME\\] when"));
  EXPECT_TRUE(has(zsh, "the config'\\''s bars"));
  // the help command and bars, in their own groups, then topics after help
  EXPECT_TRUE(has(zsh, "'1::bar or command:_polybar_first'"));
  EXPECT_TRUE(has(zsh, "'help:Show the help of polybar or a topic'"));
  EXPECT_TRUE(has(zsh, "_describe -t commands 'command' commands"));
  EXPECT_TRUE(has(zsh, "_describe -t bars 'bar' bars"));
  EXPECT_TRUE(has(zsh, "'2::help topic:_polybar_topics'"));
  for (const auto& t : cli::topics("polybar")) {
    EXPECT_TRUE(has(zsh, "'" + t.first + ":" + t.second + "'")) << t.first;
  }

  string msg = cli::completion("polybar-msg", "zsh");
  EXPECT_TRUE(has(msg, "'(-p)'-p+'["));
  EXPECT_TRUE(has(msg, ":pid:_polybar_msg_pids'"));
  // the colon in a description is escaped inside ((...))
  EXPECT_TRUE(has(msg, "hook\\:\"Run a hook of an ipc module (deprecated\\: use action)\""));
  EXPECT_TRUE(has(msg, "show\\:\"Show the bars'\\'' windows\""));
  EXPECT_TRUE(has(msg, "      help) _alternative 'commands:command:(("));
  EXPECT_TRUE(has(msg, "'topics:help topic:((show\\:"));
}

TEST(Cli, bashCases) {
  string bash = cli::completion("polybar", "bash");
  EXPECT_TRUE(
      has(bash, "    -l|--log)\n      COMPREPLY=($(compgen -W 'error warning notice info trace' -- \"$cur\"))\n"));
  EXPECT_TRUE(has(bash, "    -c|--config)\n      compopt -o filenames"));
  EXPECT_TRUE(has(bash, "    -d|--dump)\n      COMPREPLY=($(compgen -W \"$(\"$cmd\" --list-keys"));
  EXPECT_TRUE(has(bash, "-l|--log|-c|--config|-d|--dump|-p|--png|--completion) skip=1 ;;"));
}

TEST(Cli, fishLines) {
  string fish = cli::completion("polybar", "fish");
  EXPECT_TRUE(has(fish, "complete -c polybar -s l -l log -x -a 'error warning notice info trace' -d "));
  EXPECT_TRUE(has(fish, "complete -c polybar -s c -l config -r -F -d "));
  EXPECT_TRUE(has(fish, "complete -c polybar -s d -l dump -x -a '(__polybar_keys)' -d "));
  // an apostrophe in a description is escaped
  EXPECT_TRUE(has(fish, "'Print the value of PARAM in the bar\\'s section and exit'"));
  // help and its topics, after help only
  EXPECT_TRUE(has(fish, "complete -c polybar -n 'not __polybar_bar >/dev/null' -a help -d "));
  EXPECT_TRUE(has(fish, "complete -c polybar -n 'test (__polybar_bar) = help' -a trace -d 'Log every step"));
  string msg = cli::completion("polybar-msg", "fish");
  EXPECT_TRUE(has(msg, "complete -c polybar-msg -s p -x -a '(__polybar_msg_pids)' -d "));
  EXPECT_TRUE(has(msg, "complete -c polybar-msg -n '__polybar_msg_at none 0' -a cmd -d "));
  EXPECT_TRUE(has(msg, "complete -c polybar-msg -n '__polybar_msg_at help 0' -a toggle -d "));
}

TEST(Cli, completionRejectsUnknown) {
  EXPECT_THROW(cli::completion("polybar", "tcsh"), std::invalid_argument);
  EXPECT_THROW(cli::completion("other", "zsh"), std::invalid_argument);
}

TEST(Cli, parseInvocation) {
  auto inv = cli::parse_invocation({"-l", "warning", "-r", "-c", "/home/u/bars.ini", "top"});
  EXPECT_EQ("/home/u/bars.ini", inv.config);
  EXPECT_EQ("top", inv.bar);

  inv = cli::parse_invocation({"--config=rel.ini", "--reload", "bottom"});
  EXPECT_EQ("rel.ini", inv.config);
  EXPECT_EQ("bottom", inv.bar);

  inv = cli::parse_invocation({"--config", "x.ini"});
  EXPECT_EQ("x.ini", inv.config);
  EXPECT_EQ("", inv.bar);

  inv = cli::parse_invocation({});
  EXPECT_EQ("", inv.config);
  EXPECT_EQ("", inv.bar);

  EXPECT_THROW(cli::parse_invocation({"--bogus"}), command_line::argument_error);
}

TEST(Cli, msgModulesFallBackToTheConfig) {
  // the running bars' modules first, polybar --list-modules when none answers
  EXPECT_TRUE(has(cli::completion("polybar-msg", "zsh"),
      "$_polybar_msg_cmd --list-modules ${pid:+\"$pid\"} || ${_polybar_msg_cmd%-msg} --list-modules"));
  EXPECT_TRUE(has(cli::completion("polybar-msg", "bash"),
      "\"$cmd\" --list-modules ${pid:+\"$pid\"} || \"${cmd%-msg}\" --list-modules"));
  EXPECT_TRUE(has(cli::completion("polybar-msg", "fish"), "$cmd $argv[1] $pid 2>/dev/null\n    or begin"));
  // actions the same way
  EXPECT_TRUE(has(cli::completion("polybar-msg", "zsh"),
      "$_polybar_msg_cmd --list-actions ${pid:+\"$pid\"} || ${_polybar_msg_cmd%-msg} --list-actions"));
  EXPECT_TRUE(has(cli::completion("polybar-msg", "bash"),
      "\"$cmd\" --list-actions ${pid:+\"$pid\"} || \"${cmd%-msg}\" --list-actions"));
  EXPECT_TRUE(has(cli::completion("polybar-msg", "fish"), "__polybar_msg_list --list-actions"));
}

TEST(Cli, actionLines) {
  const logger l = logger(loglevel::NONE);
  config conf{l, "/dev/zero", "top"};
  conf.set_sections({
      {"bar/top", {{"modules-left", "ws date"}}},
      {"module/ws", {{"type", "internal/i3"}}},
      {"module/date", {{"type", "internal/date"}}},
      {"module/notype", {{"label", "x"}}},
  });
  EXPECT_EQ((vector<string>{"ws.focus.", "ws.next", "ws.prev", "ws.module_toggle", "ws.module_show", "ws.module_hide",
                "date.toggle", "date.module_toggle", "date.module_show", "date.module_hide", "notype.module_toggle",
                "notype.module_show", "notype.module_hide"}),
      cli::action_lines(conf, {"ws", "date", "notype", "ws"}));
}
