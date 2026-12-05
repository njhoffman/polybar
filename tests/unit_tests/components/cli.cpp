#include "components/cli.hpp"

#include <stdexcept>

#include "common/test.hpp"
#include "components/logger.hpp"

using namespace polybar;

namespace {
// every option of opts is in exactly one help row, and no row is left in "other options"
void expect_all_options_once(const command_line::options& opts, const cli_help::page& page) {
  for (const auto& s : page.sections) {
    EXPECT_NE("other options", s.title);
  }
  for (const auto& o : opts) {
    int found = 0;
    for (const auto& s : page.sections) {
      for (const auto& r : s.rows) {
        if (!r.command && r.flag == o.flag && r.flag_long == o.flag_long) {
          found++;
          EXPECT_EQ(o.token, r.arg) << o.flag_long;
          EXPECT_EQ(o.desc, r.desc) << o.flag_long;
        }
      }
    }
    EXPECT_EQ(1, found) << o.flag << " " << o.flag_long;
  }
}

bool has(const string& haystack, const string& needle) {
  return haystack.find(needle) != string::npos;
}
} // namespace

TEST(Cli, polybarHelpHasEveryOption) {
  expect_all_options_once(cli::polybar_options(), cli::polybar_help("polybar"));
}

TEST(Cli, msgHelpHasEveryOption) {
  expect_all_options_once(cli::msg_options(), cli::msg_help("polybar-msg"));
}

TEST(Cli, helpUsesTheProgramName) {
  auto page = cli::polybar_help("pb");
  EXPECT_EQ("pb", page.prog);
  for (const auto& e : page.examples) {
    EXPECT_EQ(0, e.command.compare(0, 3, "pb ")) << e.command;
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
  EXPECT_TRUE(has(zsh, "'(- *)'{-h,--help}'[show this help and exit]'"));
  EXPECT_TRUE(has(zsh,
      "'(-l --log)'{-l+,--log=}'[log verbosity: error, warning, notice (default), info or trace]"
      ":level:(error warning notice info trace)'"));
  EXPECT_TRUE(has(zsh,
      "'(-c --config)'{-c+,--config=}'[the config file (default: the first of the paths under files)]"
      ":file:_files'"));
  EXPECT_TRUE(has(zsh, ":param:_polybar_keys'"));
  EXPECT_TRUE(has(zsh, "'(--list-bars)'--list-bars'["));
  // brackets in a description are escaped
  EXPECT_TRUE(has(zsh, "every \\[module/NAME\\] when"));
  EXPECT_TRUE(has(zsh, "'::bar:_polybar_bars'"));

  string msg = cli::completion("polybar-msg", "zsh");
  EXPECT_TRUE(has(msg, "'(-p)'-p+'["));
  EXPECT_TRUE(has(msg, ":pid:_polybar_msg_pids'"));
  // the colon in a command description is escaped inside ((...))
  EXPECT_TRUE(has(msg, "action\\:\"run a module action\\: #MODULE.ACTION[.DATA]\""));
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
  EXPECT_TRUE(has(fish, "'print the value of PARAM in the bar\\'s section and exit'"));
  string msg = cli::completion("polybar-msg", "fish");
  EXPECT_TRUE(has(msg, "complete -c polybar-msg -s p -x -a '(__polybar_msg_pids)' -d "));
  EXPECT_TRUE(has(msg, "complete -c polybar-msg -n '__polybar_msg_at none 0' -a cmd -d "));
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
