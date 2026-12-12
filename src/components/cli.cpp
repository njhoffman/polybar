#include "components/cli.hpp"

#include "components/module_actions.hpp"

#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <stdexcept>

POLYBAR_NS

namespace cli {
namespace {
  /*
   * How an option's value completes, by its token (FILE, PARAM, ...): a
   * choice list comes from the option itself, files are the same everywhere,
   * the rest is a per-program snippet for each shell.
   */
  struct dynamic {
    string zsh;  // an _arguments action: a function name
    string bash; // statements that fill COMPREPLY
    string fish; // the argument to complete -a
  };
  using dynamics = std::map<string, dynamic>;

  const string FILE_TOKEN = "FILE";

  /*
   * Options that end the command line on their own (no bar, no other option).
   */
  bool stands_alone(const command_line::option& o) {
    static const vector<string> alone{
        "--help", "--version", "--completion", "--list-monitors", "--list-all-monitors", "--list-pids"};
    return std::find(alone.begin(), alone.end(), o.flag_long) != alone.end();
  }

  string replace_all(string s, const string& from, const string& to) {
    for (size_t pos = 0; (pos = s.find(from, pos)) != string::npos; pos += to.size()) {
      s.replace(pos, from.size(), to);
    }
    return s;
  }

  string join(const vector<string>& parts, const string& sep) {
    string out;
    for (const auto& p : parts) {
      out += (out.empty() ? "" : sep) + p;
    }
    return out;
  }

  // inside zsh single quotes, as an _arguments description ([...])
  string zsh_desc(const string& s) {
    return replace_all(replace_all(replace_all(s, "'", "'\\''"), "[", "\\["), "]", "\\]");
  }

  // inside fish single quotes
  string fish_quote(const string& s) {
    return "'" + replace_all(replace_all(s, "\\", "\\\\"), "'", "\\'") + "'";
  }

  vector<string> flags_of(const command_line::option& o) {
    vector<string> flags;
    if (!o.flag.empty()) {
      flags.push_back(o.flag);
    }
    if (!o.flag_long.empty()) {
      flags.push_back(o.flag_long);
    }
    return flags;
  }

  /*
   * zsh's _arguments list of values with descriptions: ((v\:"desc" ...)),
   * inside the single quotes of a spec
   */
  string zsh_values(const vector<pair<string, string>>& values) {
    vector<string> items;
    for (const auto& v : values) {
      string desc = replace_all(replace_all(replace_all(v.second, "'", "'\\''"), "\"", ""), ":", "\\:");
      items.push_back(v.first + "\\:\"" + desc + "\"");
    }
    return "((" + join(items, " ") + "))";
  }

  // the summary of each of values, from summaries (the value itself when it has none)
  vector<pair<string, string>> described(const vector<string>& values, const std::map<string, string>& summaries) {
    vector<pair<string, string>> out;
    for (const auto& v : values) {
      out.emplace_back(v, summaries.count(v) ? summaries.at(v) : v);
    }
    return out;
  }

  // _describe's NAME:DESCRIPTION items, single-quoted for an array
  string zsh_describe_items(const vector<pair<string, string>>& items) {
    vector<string> out;
    for (const auto& i : items) {
      out.push_back("'" + replace_all(i.first + ":" + replace_all(i.second, ":", "\\:"), "'", "'\\''") + "'");
    }
    return join(out, " ");
  }

  string zsh_spec(const command_line::option& o, const dynamics& dyn, const std::map<string, string>& summaries) {
    string excl = stands_alone(o) ? "(- *)" : "(" + join(flags_of(o), " ") + ")";
    vector<string> names;
    if (!o.flag.empty()) {
      names.push_back(o.flag + (o.token.empty() ? "" : "+"));
    }
    if (!o.flag_long.empty()) {
      names.push_back(o.flag_long + (o.token.empty() ? "" : "="));
    }
    string spec = "'" + excl + "'";
    spec += names.size() == 1 ? names[0] : "{" + join(names, ",") + "}";
    spec += "'[" + zsh_desc(o.desc) + "]";
    if (!o.token.empty()) {
      string what = o.token;
      std::transform(what.begin(), what.end(), what.begin(), ::tolower);
      if (!o.values.empty()) {
        spec += ":" + what + ":" + zsh_values(described(o.values, summaries));
      } else if (o.token == FILE_TOKEN) {
        spec += ":" + what + ":_files";
      } else if (dyn.count(o.token)) {
        spec += ":" + what + ":" + dyn.at(o.token).zsh;
      } else {
        spec += ":" + what + ":";
      }
    }
    return spec + "'";
  }

  string zsh_specs(const command_line::options& opts, const dynamics& dyn, const std::map<string, string>& summaries) {
    string out;
    for (const auto& o : opts) {
      out += "    " + zsh_spec(o, dyn, summaries) + " \\\n";
    }
    return out;
  }

  // the case arms of _polybar's `case $prev`, for options that take a value
  string bash_cases(const command_line::options& opts, const dynamics& dyn) {
    string out;
    for (const auto& o : opts) {
      if (o.token.empty()) {
        continue;
      }
      string body;
      if (!o.values.empty()) {
        body = "COMPREPLY=($(compgen -W '" + join(o.values, " ") + "' -- \"$cur\"))";
      } else if (o.token == FILE_TOKEN) {
        body = "compopt -o filenames 2>/dev/null; COMPREPLY=($(compgen -f -- \"$cur\"))";
      } else if (dyn.count(o.token)) {
        body = dyn.at(o.token).bash;
      } else {
        body = "COMPREPLY=()";
      }
      out += "    " + join(flags_of(o), "|") + ")\n      " + body + "\n      return\n      ;;\n";
    }
    return out;
  }

  string bash_flags(const command_line::options& opts) {
    vector<string> all;
    for (const auto& o : opts) {
      for (const auto& f : flags_of(o)) {
        all.push_back(f);
      }
    }
    return join(all, " ");
  }

  // the options that take a value, as a case pattern
  string value_pattern(const command_line::options& opts) {
    vector<string> all;
    for (const auto& o : opts) {
      if (!o.token.empty()) {
        for (const auto& f : flags_of(o)) {
          all.push_back(f);
        }
      }
    }
    return join(all, "|");
  }

  string fish_lines(const string& prog, const command_line::options& opts, const dynamics& dyn) {
    string out;
    for (const auto& o : opts) {
      string line = "complete -c " + prog;
      if (!o.flag.empty()) {
        line += " -s " + o.flag.substr(1);
      }
      if (!o.flag_long.empty()) {
        line += " -l " + o.flag_long.substr(2);
      }
      if (!o.token.empty()) {
        if (!o.values.empty()) {
          line += " -x -a " + fish_quote(join(o.values, " "));
        } else if (o.token == FILE_TOKEN) {
          line += " -r -F";
        } else if (dyn.count(o.token)) {
          line += " -x -a " + fish_quote(dyn.at(o.token).fish);
        } else {
          line += " -x";
        }
      }
      out += line + " -d " + fish_quote(o.desc) + "\n";
    }
    return out;
  }

  // fish words for `switch`: the options that take a value
  string fish_value_flags(const command_line::options& opts) {
    return replace_all(value_pattern(opts), "|", " ");
  }

  /*
   * A help topic: a literal value a switch or command takes (a log level, a
   * shell, a cmd payload), with its one-line summary and a page of its own
   * (polybar help TOPIC, polybar-msg help TOPIC).
   */
  struct topic {
    string name;
    string summary;
    vector<string> usage;
    string description;
    vector<cli_help::example> examples;
  };

  const string GLOBAL_POLYBAR = "polybar --help";
  const string GLOBAL_MSG = "polybar-msg --help";

  // polybar's log levels, the quietest first
  const vector<topic> log_topics{
      {"error", "Log errors only", {"polybar -l error [BAR]"},
          "The quietest level: only what keeps a module or the bar from working. -q is the same.",
          {{"polybar -l error top-powerline", "Run [bar/top-powerline], logging errors only"}}},
      {"warning", "Log errors and warnings", {"polybar -l warning [BAR]"},
          "Warnings as well: settings polybar ignores or replaces, fonts it cannot find, deprecated keys.",
          {{"polybar -l warning top-powerline", "Run [bar/top-powerline], logging warnings and errors"}}},
      {"notice", "Log errors, warnings and notices (the default)", {"polybar -l notice [BAR]"},
          "The default level: also notices, such as the config file polybar reads.",
          {{"polybar top-powerline", "Run [bar/top-powerline] at the default level"}}},
      {"info", "Log what the bar does as well", {"polybar -l info [BAR]"},
          "Informational messages too: what the bar and its modules do as they run.",
          {{"polybar -l info top-powerline", "Run [bar/top-powerline], logging what it does"}}},
      {"trace", "Log every step, for tracking down a bug", {"polybar -l trace [BAR]"},
          "Every step, drawing included: a lot of output, meant for bug reports. Send it to a file.",
          {{"polybar -l trace top-powerline 2>/tmp/polybar-trace.log",
              "Run [bar/top-powerline] with every step logged to a file"}}},
  };

  // where `just completions` writes each program's script, for the examples
  struct shell_place {
    string shell;
    string what;
    string dir;
    string file_pattern;  // NAME is the program
  };
  const vector<shell_place> shell_places{
      {"zsh", "A zsh completion script", "~/.local/share/zsh/site-functions", "_NAME"},
      {"bash", "A bash completion script", "~/.local/share/bash-completion/completions", "NAME"},
      {"fish", "A fish completion script", "~/.config/fish/completions", "NAME.fish"},
  };

  vector<topic> shell_topics(const string& program) {
    vector<topic> out;
    for (const auto& s : shell_places) {
      // zsh names the function file after the function: _polybar_msg
      string file = replace_all(s.file_pattern, "NAME", s.shell == "zsh" ? replace_all(program, "-", "_") : program);
      out.push_back(topic{s.shell, s.what, {program + " --completion " + s.shell},
          "Prints " + program + "'s completion script for " + s.shell + ": switches and their values, " +
              (program == "polybar" ? "bar names, the keys -d prints" : "commands, actions, modules and PIDs") +
              " and help topics, with descriptions. Names come from the running bars and the config as you "
              "complete.",
          {{program + " --completion " + s.shell + " >" + s.dir + "/" + file,
              "Install it where " + s.shell + " looks for completions"}}});
    }
    return out;
  }

  // polybar-msg cmd's payloads
  const vector<topic> cmd_topics{
      {"show", "Show the bars' windows", {"polybar-msg [-p PID] cmd show"},
          "Maps the window of a bar that cmd hide or cmd toggle hid.", {{"polybar-msg cmd show", "Show every bar"}}},
      {"hide", "Hide the bars' windows", {"polybar-msg [-p PID] cmd hide"},
          "Unmaps the bars' windows; they keep running, and cmd show brings them back.",
          {{"polybar-msg cmd hide", "Hide every bar"}}},
      {"toggle", "Hide the bars if shown, else show them", {"polybar-msg [-p PID] cmd toggle"},
          "Hides a shown bar and shows a hidden one, each bar on its own.",
          {{"polybar-msg cmd toggle", "Show or hide every bar"}}},
      {"restart", "Restart the bars, rereading their config", {"polybar-msg [-p PID] cmd restart"},
          "Restarts each bar in place, with the same command line: the config and the files it includes are "
          "read again.",
          {{"polybar-msg -p \"$(pgrep -nx polybar)\" cmd restart", "Restart the newest bar only"}}},
      {"quit", "Stop the bars", {"polybar-msg [-p PID] cmd quit"}, "Ends the bar processes.",
          {{"polybar-msg cmd quit", "Stop every bar that takes messages"}}},
  };

  /*
   * polybar-msg's commands, with their pages (topics too: polybar-msg help
   * COMMAND and COMMAND --help)
   */
  struct command_page {
    topic t;
    vector<cli_help::row> arguments;
    string see_also;
  };

  const vector<command_page> msg_command_pages{
      {{"action", "Run a module action in the bars",
           {"polybar-msg [-p PID] action #MODULE.ACTION[.DATA]", "polybar-msg [-p PID] action MODULE ACTION [DATA]"},
           "Runs ACTION of the module named MODULE, with DATA for the actions that take it. polybar-msg "
           "--list-actions prints the running bars' actions. Quote the first form: an unquoted # starts a comment "
           "in most shells.",
           {{"polybar-msg action '#date-time.toggle'", "Switch the date-time module between its two formats"},
               {"polybar-msg action date-time toggle", "The same, as three words"},
               {"polybar-msg --list-actions", "The actions the running bars' modules take"}}},
          {{"#MODULE.ACTION[.DATA]", "An action as --list-actions prints it, after a #"},
              {"MODULE ACTION [DATA]", "The same, as separate words"}},
          "polybar-msg --list-actions, polybar-msg(1)"},
      {{"cmd", "Show, hide, toggle, restart or quit the bars",
           {"polybar-msg [-p PID] cmd show | hide | toggle | restart | quit"},
           "Sends a command to every bar that takes messages (enable-ipc = true), or to the one -p names.",
           {{"polybar-msg cmd toggle", "Show or hide every bar"},
               {"polybar-msg -p \"$(pgrep -nx polybar)\" cmd restart", "Restart the newest bar only"}}},
          {}, "polybar-msg help TOPIC for each command"},
      {{"hook", "Run a hook of an ipc module (deprecated: use action)", {"polybar-msg [-p PID] hook MODULE N"},
           "Runs hook N, counted from 1, of the ipc module named MODULE. Deprecated: polybar-msg action "
           "'#MODULE.hook.N-1' does the same, counting from 0.",
           {{"polybar-msg action '#ipc.hook.0'", "What polybar-msg hook ipc 1 does, as an action"}}},
          {{"MODULE", "An ipc module's name (polybar-msg --list-modules)"}, {"N", "The hook's number, from 1"}},
          "polybar-msg action"},
      {{"help", "Show the help of polybar-msg, a command or a topic", {"polybar-msg help [COMMAND | TOPIC]"},
           "The same pages as --help and COMMAND --help, and one for each value a command or switch takes.",
           {{"polybar-msg help cmd", "The cmd command's help"}, {"polybar-msg help toggle", "What cmd toggle does"}}},
          {}, "polybar-msg --help"},
  };

  const vector<topic> polybar_help_topic{
      {"help", "Show the help of polybar or a topic", {"polybar help [TOPIC]"},
          "The same page as --help, and one for each value a switch takes: the log levels (error, warning, "
          "notice, info, trace) and the shells (zsh, bash, fish).",
          {{"polybar help trace", "What -l trace logs"}, {"polybar help zsh", "Where the zsh completion goes"}}},
  };

  string names_of(const vector<topic>& topics) {
    vector<string> names;
    for (const auto& t : topics) {
      names.push_back(t.name);
    }
    return join(names, ", ");
  }

  // the summaries of the values switches and commands take, for the completions
  std::map<string, string> value_summaries(const string& program) {
    std::map<string, string> out;
    for (const auto* list : {&log_topics, &cmd_topics}) {
      for (const auto& t : *list) {
        out[t.name] = t.summary;
      }
    }
    for (const auto& t : shell_topics(program)) {
      out[t.name] = t.summary;
    }
    return out;
  }

  // the names of program's help topics, for a word list
  string topic_names(const string& program) {
    vector<string> names;
    for (const auto& t : topics(program)) {
      names.push_back(t.first);
    }
    return join(names, " ");
  }

  // fish: offer items, each with its description, where condition holds
  string fish_topic_lines(const string& program, const string& condition, const vector<pair<string, string>>& items) {
    string out;
    for (const auto& i : items) {
      out += "complete -c " + program + " -n " + fish_quote(condition) + " -a " + i.first + " -d " +
             fish_quote(i.second) + "\n";
    }
    return out;
  }

  /*
   * A switch's name column: "-c, --config=FILE", "    --list-bars", "-p PID"
   */
  string switch_name(const command_line::option& o) {
    string name;
    if (!o.flag.empty()) {
      name = o.flag + (o.flag_long.empty() ? (o.token.empty() ? "" : " " + o.token) : ", ");
    } else {
      name = "    ";
    }
    if (!o.flag_long.empty()) {
      name += o.flag_long + (o.token.empty() ? "" : "=" + o.token);
    }
    return name;
  }

  /*
   * The Switches rows, in the order and grouping given by long flag (or
   * short, for one without), a blank row between groups; an option no group
   * names comes last.
   */
  vector<cli_help::row> switch_rows(const command_line::options& opts, const vector<vector<string>>& groups) {
    vector<cli_help::row> rows;
    vector<bool> used(opts.size(), false);
    for (const auto& g : groups) {
      if (!rows.empty()) {
        rows.push_back({});
      }
      for (const auto& name : g) {
        for (size_t i = 0; i < opts.size(); i++) {
          if (opts[i].flag_long == name || (opts[i].flag_long.empty() && opts[i].flag == name)) {
            rows.push_back({switch_name(opts[i]), opts[i].desc});
            used[i] = true;
          }
        }
      }
    }
    bool gap = !rows.empty();
    for (size_t i = 0; i < opts.size(); i++) {
      if (!used[i]) {
        if (gap) {
          rows.push_back({});
          gap = false;
        }
        rows.push_back({switch_name(opts[i]), opts[i].desc});
      }
    }
    return rows;
  }

  const vector<cli_help::row> help_environment{
      {"NO_COLOR", "Set: no colors in this help"},
      {"CLICOLOR_FORCE", "Set (not 0): colors even when the output is not a terminal (FORCE_COLOR too)"},
      {"FZF_PREVIEW_COLUMNS", "The width to wrap this help to, else COLUMNS, else the terminal's (at most 100)"},
  };

  cli_help::page topic_page(const string& program, const topic& t) {
    cli_help::page p;
    p.name = program + " " + t.name;
    p.summary = t.summary;
    p.usage = t.usage;
    p.description = t.description;
    p.examples = t.examples;
    return p;
  }

  // {{{ polybar's completion scripts

  const dynamics polybar_dynamics{
      {"PARAM", {"_polybar_keys",
                    "COMPREPLY=($(compgen -W \"$(\"$cmd\" --list-keys \"${cfg[@]}\" ${bar:+\"$bar\"} 2>/dev/null)\" -- "
                    "\"$cur\"))",
                    "(__polybar_keys)"}},
  };

  string polybar_zsh(const command_line::options& opts) {
    return R"SH(#compdef polybar
# Generated by `polybar --completion zsh`. Bar names and the keys -d prints
# come from `polybar --list-bars` and `--list-keys` when completing, so files
# the config includes and -c FILE count.

# reply: -c FILE when the line has one
_polybar_cfg() {
  local c=${opt_args[-c]:-${opt_args[--config]}}
  reply=()
  [[ -n $c ]] && reply=(-c "${${(Q)c}/#\~/$HOME}")
}

_polybar_bars() {
  local -a reply bars
  _polybar_cfg
  bars=(${(f)"$($_polybar_cmd --list-bars "${reply[@]}" 2>/dev/null)"})
  bars=(${bars/(#m)*/${MATCH//:/\\:}:[bar/$MATCH]})
  _describe -t bars 'bar' bars
}

_polybar_keys() {
  local -a reply keys
  _polybar_cfg
  keys=(${(f)"$($_polybar_cmd --list-keys "${reply[@]}" ${line[1]:+"$line[1]"} 2>/dev/null)"})
  keys=(${keys//:/\\:})
  _describe -t keys 'key of the bar section' keys
}

# the first operand: the help command or a bar
_polybar_first() {
  local -a commands
  commands=()SH" +
           zsh_describe_items(commands("polybar")) +
           R"SH()
  _describe -t commands 'command' commands
  _polybar_bars
}

# after help: the topics
_polybar_topics() {
  [[ $line[1] == help ]] || return 1
  local -a topics
  topics=()SH" +
           zsh_describe_items(topics("polybar")) +
           R"SH()
  _describe -t topics 'help topic' topics
}

_polybar() {
  local _polybar_cmd=${(Q)words[1]/#\~/$HOME}
  _arguments -s -S : \
)SH" + zsh_specs(opts, polybar_dynamics, value_summaries("polybar")) +
           R"SH(    '1::bar or command:_polybar_first' \
    '2::help topic:_polybar_topics'
}

_polybar "$@"
)SH";
  }

  string polybar_bash(const command_line::options& opts) {
    return R"SH(# Generated by `polybar --completion bash`. Bar names and the keys -d prints
# come from `polybar --list-bars` and `--list-keys` when completing, so files
# the config includes and -c FILE count.

_polybar() {
  local cur=${COMP_WORDS[COMP_CWORD]} prev=${COMP_WORDS[COMP_CWORD - 1]}
  local cmd=${COMP_WORDS[0]/#\~/$HOME} bar= skip= w i ops=0
  local -a cfg=()
  # --option=value arrives split at the = (COMP_WORDBREAKS)
  if [[ $cur == = ]]; then
    cur=
  elif [[ $prev == = ]]; then
    prev=${COMP_WORDS[COMP_CWORD - 2]}
  fi
  # the bar and -c FILE, from the rest of the line
  for ((i = 1; i < ${#COMP_WORDS[@]}; i++)); do
    ((i == COMP_CWORD)) && continue
    w=${COMP_WORDS[i]}
    if [[ -n $skip ]]; then
      [[ $w == = ]] && continue
      [[ $skip == cfg ]] && cfg=(-c "${w/#\~/$HOME}")
      skip=
      continue
    fi
    case $w in
      -c | --config) skip=cfg ;;
      )SH" +
           value_pattern(opts) +
           R"SH() skip=1 ;;
      -*) ;;
      *)
        [[ -z $bar ]] && bar=$w
        ops=$((ops + 1))
        ;;
    esac
  done
  case $prev in
)SH" + bash_cases(opts, polybar_dynamics) +
           R"SH(  esac
  if [[ $cur == -* ]]; then
    COMPREPLY=($(compgen -W ')SH" +
           bash_flags(opts) + R"SH(' -- "$cur"))
  elif [[ -z $bar ]]; then
    COMPREPLY=($(compgen -W "help $("$cmd" --list-bars "${cfg[@]}" 2>/dev/null)" -- "$cur"))
  elif [[ $bar == help ]] && ((ops == 1)); then
    COMPREPLY=($(compgen -W ')SH" +
           topic_names("polybar") + R"SH(' -- "$cur"))
  fi
}

complete -F _polybar polybar
)SH";
  }

  string polybar_fish(const command_line::options& opts) {
    return R"SH(# Generated by `polybar --completion fish`. Bar names and the keys -d prints
# come from `polybar --list-bars` and `--list-keys` when completing, so files
# the config includes and -c FILE count.

function __polybar_cmd
    string replace -r -- '^~' $HOME (commandline -opc)[1]
end

# -c FILE when the line has one
function __polybar_cfg
    set -l toks (commandline -opc)
    for i in (seq 2 (count $toks))
        switch $toks[$i]
            case -c --config
                set -l n (math $i + 1)
                if test $n -le (count $toks)
                    echo -c
                    string replace -r -- '^~' $HOME $toks[$n]
                end
            case '--config=*'
                echo -c
                string replace -r -- '^--config=' '' $toks[$i] | string replace -r -- '^~' $HOME
        end
    end
end

# the bar named on the line, if any
function __polybar_bar
    set -l toks (commandline -opc)
    set -e toks[1]
    set -l skip 0
    for t in $toks
        if test $skip -eq 1
            set skip 0
            continue
        end
        switch $t
            case )SH" +
           fish_value_flags(opts) +
           R"SH(
                set skip 1
            case '-*'
            case '*'
                echo $t
                return 0
        end
    end
    return 1
end

function __polybar_bars
    set -l cmd (__polybar_cmd)
    $cmd --list-bars (__polybar_cfg) 2>/dev/null
end

function __polybar_keys
    set -l cmd (__polybar_cmd)
    $cmd --list-keys (__polybar_cfg) (__polybar_bar) 2>/dev/null
end

complete -c polybar -f
)SH" + fish_lines("polybar", opts, polybar_dynamics) +
           R"SH(complete -c polybar -n 'not __polybar_bar >/dev/null' -a '(__polybar_bars)' -d bar
complete -c polybar -n 'not __polybar_bar >/dev/null' -a help -d )SH" +
           fish_quote(commands("polybar")[0].second) + R"SH(
)SH" + fish_topic_lines("polybar", "test (__polybar_bar) = help", topics("polybar")) +
           "";
  }

  // }}}
  // {{{ polybar-msg's completion scripts

  const dynamics msg_dynamics{
      {"PID", {"_polybar_msg_pids",
                  "COMPREPLY=($(compgen -W \"$(\"$cmd\" --list-pids 2>/dev/null | cut -f1)\" -- \"$cur\"))",
                  "(__polybar_msg_pids)"}},
  };

  const vector<pair<string, string>> msg_commands = [] {
    vector<pair<string, string>> out;
    for (const auto& c : msg_command_pages) {
      out.emplace_back(c.t.name, c.t.summary);
    }
    return out;
  }();

  const vector<pair<string, string>> msg_cmd_payloads = [] {
    vector<pair<string, string>> out;
    for (const auto& t : cmd_topics) {
      out.emplace_back(t.name, t.summary);
    }
    return out;
  }();

  string first_words(const vector<pair<string, string>>& items) {
    vector<string> out;
    for (const auto& i : items) {
      out.push_back(i.first);
    }
    return join(out, " ");
  }

  string polybar_msg_zsh(const command_line::options& opts) {
    return R"SH(#compdef polybar-msg
# Generated by `polybar-msg --completion zsh`. PIDs come from
# `polybar-msg --list-pids`, modules and actions from `polybar-msg --list-modules`
# and `--list-actions` (what the running bars show; the config's when none runs).

_polybar_msg_pids() {
  local -a pids
  pids=(${(f)"$($_polybar_msg_cmd --list-pids 2>/dev/null)"})
  pids=(${pids/$'\t'/:})
  _describe -t pids 'bar process' pids
}

# reply: the modules of the running bars (of -p PID's bar), else the config's
_polybar_msg_module_names() {
  local pid=$_polybar_msg_pid
  reply=(${(f)"$({ $_polybar_msg_cmd --list-modules ${pid:+"$pid"} || ${_polybar_msg_cmd%-msg} --list-modules; } 2>/dev/null)"})
}

_polybar_msg_modules() {
  local -a reply
  _polybar_msg_module_names
  reply=(${reply/(#m)*/${MATCH//:/\\:}:[module/$MATCH]})
  _describe -t modules 'module' reply
}

# the running bars' actions (-p PID's bar's), else the config's; NAME.ACTION. takes data
_polybar_msg_actions() {
  local pid=$_polybar_msg_pid
  local -a acts
  acts=(${(f)"$({ $_polybar_msg_cmd --list-actions ${pid:+"$pid"} || ${_polybar_msg_cmd%-msg} --list-actions; } 2>/dev/null)"})
  compadd -S '' -X 'action: #MODULE.ACTION[.DATA]' -- ${acts/#/\#}
}

_polybar_msg() {
  local _polybar_msg_cmd=${(Q)words[1]/#\~/$HOME}
  local curcontext=$curcontext state line ret=1
  typeset -A opt_args
  _arguments -C -s : \
)SH" + zsh_specs(opts, msg_dynamics, value_summaries("polybar-msg")) +
           "    '1:command:" + zsh_values(msg_commands) + "' \\\n" + R"SH(    '*:: :->args' && ret=0
  # opt_args is reset by the _arguments calls below
  local _polybar_msg_pid=${opt_args[-p]}
  if [[ $state == args ]]; then
    case $words[1] in
      action) _arguments '1:action:_polybar_msg_actions' && ret=0 ;;
      cmd) _arguments '1:command:)SH" +
           zsh_values(msg_cmd_payloads) + R"SH(' && ret=0 ;;
      help) _alternative 'commands:command:)SH" +
           zsh_values(msg_commands) + "' 'topics:help topic:" + zsh_values(topics("polybar-msg")) +
           R"SH(' && ret=0 ;;
      hook) _arguments '1:module:_polybar_msg_modules' '2:hook number (from 1):' && ret=0 ;;
    esac
  fi
  return ret
}

_polybar_msg "$@"
)SH";
  }

  string polybar_msg_bash(const command_line::options& opts) {
    vector<string> cmds;
    for (const auto& c : msg_commands) {
      cmds.push_back(c.first);
    }
    return R"SH(# Generated by `polybar-msg --completion bash`. PIDs come from
# `polybar-msg --list-pids`, modules and actions from `polybar-msg --list-modules`
# and `--list-actions` (what the running bars show; the config's when none runs).

_polybar_msg() {
  local cur=${COMP_WORDS[COMP_CWORD]} prev=${COMP_WORDS[COMP_CWORD - 1]}
  local cmd=${COMP_WORDS[0]/#\~/$HOME} type= pid= n=0 w i mods
  case $prev in
)SH" + bash_cases(opts, msg_dynamics) +
           R"SH(  esac
  # the command word, and how many arguments follow it
  for ((i = 1; i < COMP_CWORD; i++)); do
    w=${COMP_WORDS[i]}
    if [[ -n $type ]]; then
      n=$((n + 1))
      continue
    fi
    case $w in
      -p)
        pid=${COMP_WORDS[i + 1]}
        i=$((i + 1))
        ;;
      )SH" +
           value_pattern(opts) +
           R"SH() i=$((i + 1)) ;;
      -*) ;;
      *) type=$w ;;
    esac
  done
  case $type in
    '')
      if [[ $cur == -* ]]; then
        COMPREPLY=($(compgen -W ')SH" +
           bash_flags(opts) + R"SH(' -- "$cur"))
      else
        COMPREPLY=($(compgen -W ')SH" +
           join(cmds, " ") + R"SH(' -- "$cur"))
      fi
      ;;
    cmd)
      ((n == 0)) && COMPREPLY=($(compgen -W ')SH" +
           first_words(msg_cmd_payloads) + R"SH(' -- "$cur"))
      ;;
    help)
      ((n == 0)) && COMPREPLY=($(compgen -W ')SH" +
           first_words(msg_commands) + " " + topic_names("polybar-msg") + R"SH(' -- "$cur"))
      ;;
    action | hook)
      ((n == 0)) || return
      # the running bars' actions or modules (-p PID's bar's), else the config's
      if [[ $type == action ]]; then
        mods=$({ "$cmd" --list-actions ${pid:+"$pid"} || "${cmd%-msg}" --list-actions; } 2>/dev/null)
        compopt -o nospace 2>/dev/null
        COMPREPLY=($(compgen -P '#' -W "$mods" -- "${cur#\#}"))
      else
        mods=$({ "$cmd" --list-modules ${pid:+"$pid"} || "${cmd%-msg}" --list-modules; } 2>/dev/null)
        COMPREPLY=($(compgen -W "$mods" -- "$cur"))
      fi
      ;;
  esac
}

complete -F _polybar_msg polybar-msg
)SH";
  }

  string polybar_msg_fish(const command_line::options& opts) {
    string cmd_lines;
    for (const auto& c : msg_commands) {
      cmd_lines +=
          "complete -c polybar-msg -n '__polybar_msg_at none 0' -a " + c.first + " -d " + fish_quote(c.second) + "\n";
    }
    return R"SH(# Generated by `polybar-msg --completion fish`. PIDs come from
# `polybar-msg --list-pids`, modules and actions from `polybar-msg --list-modules`
# and `--list-actions` (what the running bars show; the config's when none runs).

function __polybar_msg_cmd
    string replace -r -- '^~' $HOME (commandline -opc)[1]
end

# true when the command word is $argv[1] (none: not typed yet) and $argv[2]
# arguments follow it
function __polybar_msg_at
    set -l toks (commandline -opc)
    set -e toks[1]
    set -l type none
    set -l n 0
    set -l skip 0
    for t in $toks
        if test "$type" != none
            set n (math $n + 1)
            continue
        end
        if test $skip -eq 1
            set skip 0
            continue
        end
        switch $t
            case )SH" +
           fish_value_flags(opts) +
           R"SH(
                set skip 1
            case '-*'
            case '*'
                set type $t
        end
    end
    test "$type" = "$argv[1]"; and test $n -eq $argv[2]
end

function __polybar_msg_pids
    set -l cmd (__polybar_msg_cmd)
    $cmd --list-pids 2>/dev/null
end

# the running bars' modules ($argv[1]: --list-modules or --list-actions) of
# -p PID's bar, else the config's
function __polybar_msg_list
    set -l cmd (__polybar_msg_cmd)
    set -l toks (commandline -opc)
    set -l pid
    set -l i (contains -i -- -p $toks)
    and set pid $toks[(math $i + 1)]
    $cmd $argv[1] $pid 2>/dev/null
    or begin
        set -l polybar (string replace -r -- '-msg$' '' $cmd)
        $polybar $argv[1] 2>/dev/null
    end
end

function __polybar_msg_modules
    __polybar_msg_list --list-modules
end

function __polybar_msg_actions
    __polybar_msg_list --list-actions
end

complete -c polybar-msg -f
)SH" + fish_lines("polybar-msg", opts, msg_dynamics) +
           cmd_lines + R"SH(complete -c polybar-msg -n '__polybar_msg_at cmd 0' -a ')SH" +
           first_words(msg_cmd_payloads) +
           R"SH('
)SH" + fish_topic_lines("polybar-msg", "__polybar_msg_at help 0", msg_commands) +
           fish_topic_lines("polybar-msg", "__polybar_msg_at help 0", topics("polybar-msg")) +
           R"SH(complete -c polybar-msg -n '__polybar_msg_at action 0' -a '(__polybar_msg_actions | string replace -r -- "^" "#")'
complete -c polybar-msg -n '__polybar_msg_at hook 0' -a '(__polybar_msg_modules)'
)SH";
  }

  // }}}
} // namespace

const vector<string>& completion_shells() {
  static const vector<string> shells{"zsh", "bash", "fish"};
  return shells;
}

command_line::options polybar_options() {
  // clang-format off
    return command_line::options{
        command_line::option{"-h", "--help", "Show this help and exit"},
        command_line::option{"-v", "--version", "Show the version and build details (features, flags) and exit"},
        command_line::option{"-l", "--log", "Log verbosity (error, warning, notice, info, trace; default: notice)", "LEVEL", {"error", "warning", "notice", "info", "trace"}},
        command_line::option{"-q", "--quiet", "Log errors only (overrides -l)"},
        command_line::option{"-c", "--config", "The config file (default: the first of the paths under Files)", "FILE"},
        command_line::option{"-r", "--reload", "Restart the bar when the config, or a file it includes, changes"},
        command_line::option{"-d", "--dump", "Print the value of PARAM in the bar's section and exit", "PARAM"},
        command_line::option{"", "--list-bars", "Print the names of the config's bars, one per line, and exit"},
        command_line::option{"", "--list-keys", "Print the keys of BAR's section (inherited ones too) and exit"},
        command_line::option{"", "--list-modules", "Print BAR's modules, or every [module/NAME] when no bar is named, and exit"},
        command_line::option{"", "--list-actions", "Print the actions of BAR's modules (of every module when no bar is named) as NAME.ACTION and exit"},
        command_line::option{"-m", "--list-monitors", "Print the monitors (cloned ones left out) and exit"},
        command_line::option{"-M", "--list-all-monitors", "Print every monitor, cloned ones too, and exit"},
        command_line::option{"-w", "--print-wmname", "Print the WM_NAME of the bar's window and exit"},
        command_line::option{"-s", "--stdout", "Print the bar's contents to stdout instead of drawing a window"},
        command_line::option{"-p", "--png", "Save a PNG of the bar to FILE 3 seconds after it starts", "FILE"},
        command_line::option{"", "--completion", "Print a completion script and exit (zsh, bash, fish)", "SHELL", {"zsh", "bash", "fish"}},
    };
  // clang-format on
}

command_line::options msg_options() {
  // clang-format off
    return command_line::options{
        command_line::option{"-h", "--help", "Show this help and exit"},
        command_line::option{"-p", "", "Send to the bar with this PID only (default: every bar with IPC)", "PID"},
        command_line::option{"", "--list-pids", "Print the PIDs of the bars that take messages, with their command lines, and exit"},
        command_line::option{"", "--list-modules", "Print the modules the running bars show (one bar's with a PID after it), read with each bar's own config and environment, and exit"},
        command_line::option{"", "--list-actions", "Print the actions of those modules as NAME.ACTION (a PID after it: one bar's) and exit"},
        command_line::option{"", "--completion", "Print a completion script and exit (zsh, bash, fish)", "SHELL", {"zsh", "bash", "fish"}},
    };
  // clang-format on
}

vector<pair<string, string>> commands(const string& program) {
  vector<pair<string, string>> out;
  if (program == "polybar") {
    out.emplace_back(polybar_help_topic[0].name, polybar_help_topic[0].summary);
  } else {
    for (const auto& c : msg_command_pages) {
      out.emplace_back(c.t.name, c.t.summary);
    }
  }
  return out;
}

vector<pair<string, string>> topics(const string& program) {
  vector<pair<string, string>> out;
  auto add = [&](const vector<topic>& list) {
    for (const auto& t : list) {
      out.emplace_back(t.name, t.summary);
    }
  };
  if (program == "polybar") {
    add(log_topics);
  } else {
    add(cmd_topics);
  }
  add(shell_topics(program));
  return out;
}

cli_help::page polybar_help(const string& topic_name) {
  if (topic_name == "help") {
    return topic_page("polybar", polybar_help_topic[0]);
  }
  if (!topic_name.empty()) {
    for (const auto* list : {&log_topics}) {
      for (const auto& t : *list) {
        if (t.name == topic_name) {
          return topic_page("polybar", t);
        }
      }
    }
    for (const auto& t : shell_topics("polybar")) {
      if (t.name == topic_name) {
        return topic_page("polybar", t);
      }
    }
    throw std::invalid_argument("no help topic \"" + topic_name + "\" (polybar help lists them: " +
                                names_of(log_topics) + ", " + names_of(shell_topics("polybar")) + ")");
  }

  cli_help::page p;
  p.name = "polybar";
  p.summary = "A status bar for X11";
  p.usage = {"polybar [switches] [BAR]", "polybar help [TOPIC]"};
  p.description =
      "Runs BAR, the config's [bar/BAR] section; with one bar in the config its name can be left out. "
      "polybar-msg sends running bars commands and module actions.";
  p.commands = {{polybar_help_topic[0].name, polybar_help_topic[0].summary}};
  p.arguments = {{"BAR", "A [bar/BAR] section of the config (polybar --list-bars)"},
      {"TOPIC", "A log level (" + names_of(log_topics) + ") or a shell (" + names_of(shell_topics("polybar")) + ")"}};
  p.switches = switch_rows(polybar_options(),
      {
          {"--help", "--version"},
          {"--config", "--reload", "--dump", "--list-bars", "--list-keys", "--list-modules", "--list-actions"},
          {"--log", "--quiet"},
          {"--list-monitors", "--list-all-monitors", "--print-wmname"},
          {"--stdout", "--png"},
          {"--completion"},
      });
  p.environment = help_environment;
  p.files =
      "The config is the first of $XDG_CONFIG_HOME/polybar/config.ini, ~/.config/polybar/config.ini, "
      "$XDG_CONFIG_DIRS/polybar/config.ini (default /etc/xdg) and /etc/polybar/config.ini that exists (the name "
      "config, without .ini, is still read, deprecated).";
  p.examples = {
      {"polybar top-powerline", "Run [bar/top-powerline] from the default config"},
      {"polybar -r top-powerline", "The same, restarting the bar when the config changes"},
      {"polybar --list-bars", "The bars the default config defines"},
      {"polybar -m", "The monitor names, for the monitor key"},
      {"polybar -s top-powerline", "Print the bar's text to stdout instead of drawing a window"},
  };
  p.see_also = "polybar-msg, polybar(1), polybar(5)";
  p.closing = "Run polybar help TOPIC for a log level or a shell.";
  return p;
}

cli_help::page msg_help(const string& topic_name) {
  if (!topic_name.empty()) {
    for (const auto& c : msg_command_pages) {
      if (c.t.name == topic_name) {
        auto p = topic_page("polybar-msg", c.t);
        p.arguments = c.arguments;
        if (c.t.name == "cmd") {
          for (const auto& t : cmd_topics) {
            p.arguments.push_back({t.name, t.summary});
          }
        } else if (c.t.name == "help") {
          vector<string> names;
          for (const auto& m : msg_command_pages) {
            names.push_back(m.t.name);
          }
          p.arguments = {
              {"COMMAND", join(names, ", ")}, {"TOPIC", "A cmd command (" + names_of(cmd_topics) + ") or a shell (" +
                                                            names_of(shell_topics("polybar-msg")) + ")"}};
        }
        if (c.t.name != "help") {
          p.global_switches = GLOBAL_MSG;
        }
        p.see_also = c.see_also;
        return p;
      }
    }
    for (const auto& t : cmd_topics) {
      if (t.name == topic_name) {
        auto p = topic_page("polybar-msg", t);
        return p;
      }
    }
    for (const auto& t : shell_topics("polybar-msg")) {
      if (t.name == topic_name) {
        return topic_page("polybar-msg", t);
      }
    }
    vector<string> names;
    for (const auto& c : msg_command_pages) {
      names.push_back(c.t.name);
    }
    throw std::invalid_argument("no help topic \"" + topic_name +
                                "\" (polybar-msg help lists them: " + join(names, ", ") + ", " + names_of(cmd_topics) +
                                ", " + names_of(shell_topics("polybar-msg")) + ")");
  }

  cli_help::page p;
  p.name = "polybar-msg";
  p.summary = "Send commands and module actions to running bars";
  p.usage = {"polybar-msg [-p PID] COMMAND ARGUMENT...", "polybar-msg help [COMMAND | TOPIC]",
      "polybar-msg --list-pids | --list-modules [PID] | --list-actions [PID]"};
  p.description =
      "Sends to every bar with enable-ipc = true, or to the one -p names. polybar-msg help TOPIC explains a cmd "
      "command (" +
      names_of(cmd_topics) + ") or a shell.";
  for (const auto& c : msg_command_pages) {
    p.commands.push_back({c.t.name, c.t.summary});
  }
  p.switches = switch_rows(
      msg_options(), {{"--help", "-p"}, {"--list-pids", "--list-modules", "--list-actions"}, {"--completion"}});
  p.environment = help_environment;
  p.examples = {
      {"polybar-msg cmd toggle", "Show or hide every bar"},
      {"polybar-msg -p \"$(pgrep -nx polybar)\" cmd restart", "Restart the newest bar only"},
      {"polybar-msg action '#date-time.toggle'", "Switch the date-time module between its formats"},
      {"polybar-msg --list-actions", "The actions the running bars' modules take"},
      {"polybar-msg --list-pids", "The bars that take messages"},
  };
  p.see_also = "polybar, polybar-msg(1)";
  p.closing = "Run polybar-msg COMMAND --help for details.";
  return p;
}

std::optional<string> help_topic(const string& program, const vector<string>& args) {
  const auto opts = program == "polybar" ? polybar_options() : msg_options();
  auto takes_value = [&](const string& a) {
    for (const auto& o : opts) {
      if (!o.token.empty() && (a == o.flag || a == o.flag_long)) {
        return true;
      }
    }
    return false;
  };
  bool help_switch = false;
  vector<string> operands;
  for (size_t i = 0; i < args.size(); i++) {
    const auto& a = args[i];
    if (a == "--") {
      operands.insert(operands.end(), args.begin() + i + 1, args.end());
      break;
    }
    if (a == "-h" || a == "--help") {
      help_switch = true;
    } else if (takes_value(a)) {
      i++;
    } else if (a.empty() || a[0] != '-') {
      operands.push_back(a);
    }
  }
  bool dashdash = std::find(args.begin(), args.end(), "--") != args.end();
  if (!operands.empty() && operands[0] == "help" && !dashdash) {
    if (operands.size() > 1) {
      return operands[1];
    }
    return help_switch ? "help" : "";
  }
  if (!help_switch) {
    return std::nullopt;
  }
  if (program == "polybar-msg" && !operands.empty()) {
    for (const auto& c : msg_command_pages) {
      if (c.t.name == operands[0]) {
        return operands[0];
      }
    }
  }
  return string{};
}

cli_help::page help_page(const string& program, const string& topic_name) {
  return program == "polybar" ? polybar_help(topic_name) : msg_help(topic_name);
}

int print_help(const string& program, const string& topic_name) {
  try {
    auto text = cli_help::render(
        help_page(program, topic_name), cli_help::color_wanted(STDOUT_FILENO), cli_help::width_of(STDOUT_FILENO));
    fputs(text.c_str(), stdout);
    return EXIT_SUCCESS;
  } catch (const std::invalid_argument& err) {
    fprintf(stderr, "%s: %s\n", program.c_str(), err.what());
    return EXIT_FAILURE;
  }
}

vector<string> action_lines(const config& conf, const vector<string>& names) {
  vector<string> out;
  for (const auto& name : names) {
    string section = "module/" + name;
    string type = conf.has(section, "type") ? conf.get<string>(section, "type", "") : "";
    for (auto&& line : module_actions::lines(name, type)) {
      if (std::find(out.begin(), out.end(), line) == out.end()) {
        out.push_back(line);
      }
    }
  }
  return out;
}

invocation parse_invocation(const vector<string>& args) {
  auto cli = command_line::parser::make("polybar", polybar_options());
  cli->process_input(args);
  return invocation{cli->get("config"), cli->get(0)};
}

string completion(const string& program, const string& shell) {
  if (program == "polybar") {
    auto opts = polybar_options();
    if (shell == "zsh") {
      return polybar_zsh(opts);
    } else if (shell == "bash") {
      return polybar_bash(opts);
    } else if (shell == "fish") {
      return polybar_fish(opts);
    }
  } else if (program == "polybar-msg") {
    auto opts = msg_options();
    if (shell == "zsh") {
      return polybar_msg_zsh(opts);
    } else if (shell == "bash") {
      return polybar_msg_bash(opts);
    } else if (shell == "fish") {
      return polybar_msg_fish(opts);
    }
  }
  throw std::invalid_argument("no completion for " + program + " in " + shell);
}
} // namespace cli

POLYBAR_NS_END
