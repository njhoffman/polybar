#include "components/cli.hpp"

#include "components/module_actions.hpp"

#include <algorithm>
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

  string zsh_spec(const command_line::option& o, const dynamics& dyn) {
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
        spec += ":" + what + ":(" + join(o.values, " ") + ")";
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

  string zsh_specs(const command_line::options& opts, const dynamics& dyn) {
    string out;
    for (const auto& o : opts) {
      out += "    " + zsh_spec(o, dyn) + " \\\n";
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

  cli_help::row row_of(const command_line::option& o) {
    return cli_help::row{o.flag, o.flag_long, o.token, o.desc};
  }

  /*
   * Help sections from the options, in the order and grouping given by
   * long flag (or short, for one without); an option no group names ends
   * up in "other options".
   */
  vector<cli_help::section> group(
      const command_line::options& opts, const vector<pair<string, vector<string>>>& groups) {
    vector<cli_help::section> sections;
    vector<bool> used(opts.size(), false);
    for (const auto& g : groups) {
      cli_help::section s{g.first, {}};
      for (const auto& name : g.second) {
        for (size_t i = 0; i < opts.size(); i++) {
          if (opts[i].flag_long == name || (opts[i].flag_long.empty() && opts[i].flag == name)) {
            s.rows.push_back(row_of(opts[i]));
            used[i] = true;
          }
        }
      }
      sections.push_back(s);
    }
    cli_help::section rest{"other options", {}};
    for (size_t i = 0; i < opts.size(); i++) {
      if (!used[i]) {
        rest.rows.push_back(row_of(opts[i]));
      }
    }
    if (!rest.rows.empty()) {
      sections.push_back(rest);
    }
    return sections;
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
  _describe -t bars 'bar' bars
}

_polybar_keys() {
  local -a reply keys
  _polybar_cfg
  keys=(${(f)"$($_polybar_cmd --list-keys "${reply[@]}" ${line[1]:+"$line[1]"} 2>/dev/null)"})
  keys=(${keys//:/\\:})
  _describe -t keys 'key of the bar section' keys
}

_polybar() {
  local _polybar_cmd=${(Q)words[1]/#\~/$HOME}
  _arguments -s -S : \
)SH" + zsh_specs(opts, polybar_dynamics) +
           R"SH(    '::bar:_polybar_bars'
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
  local cmd=${COMP_WORDS[0]/#\~/$HOME} bar= skip= w i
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
      *) bar=$w ;;
    esac
  done
  case $prev in
)SH" + bash_cases(opts, polybar_dynamics) +
           R"SH(  esac
  if [[ $cur == -* ]]; then
    COMPREPLY=($(compgen -W ')SH" +
           bash_flags(opts) + R"SH(' -- "$cur"))
  elif [[ -z $bar ]]; then
    COMPREPLY=($(compgen -W "$("$cmd" --list-bars "${cfg[@]}" 2>/dev/null)" -- "$cur"))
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
)SH";
  }

  // }}}
  // {{{ polybar-msg's completion scripts

  const dynamics msg_dynamics{
      {"PID", {"_polybar_msg_pids",
                  "COMPREPLY=($(compgen -W \"$(\"$cmd\" --list-pids 2>/dev/null | cut -f1)\" -- \"$cur\"))",
                  "(__polybar_msg_pids)"}},
  };

  const vector<pair<string, string>> msg_commands{
      {"action", "run a module action: #MODULE.ACTION[.DATA]"},
      {"cmd", "show, hide, toggle, restart or quit the bar"},
      {"hook", "run hook N of an ipc module (deprecated: action #MODULE.hook.N-1)"},
  };

  const vector<string> msg_cmd_payloads{"show", "hide", "toggle", "restart", "quit"};

  string polybar_msg_zsh(const command_line::options& opts) {
    vector<string> cmds;
    for (const auto& c : msg_commands) {
      string desc = replace_all(replace_all(replace_all(c.second, "'", "'\\''"), "\"", ""), ":", "\\:");
      cmds.push_back(c.first + "\\:\"" + desc + "\"");
    }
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
)SH" + zsh_specs(opts, msg_dynamics) +
           "    '1:command:((" + join(cmds, " ") + "))' \\\n" + R"SH(    '*:: :->args' && ret=0
  # opt_args is reset by the _arguments calls below
  local _polybar_msg_pid=${opt_args[-p]}
  if [[ $state == args ]]; then
    case $words[1] in
      action) _arguments '1:action:_polybar_msg_actions' && ret=0 ;;
      cmd) _arguments '1:command:()SH" +
           join(msg_cmd_payloads, " ") + R"SH()' && ret=0 ;;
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
           join(msg_cmd_payloads, " ") + R"SH(' -- "$cur"))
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
           cmd_lines + R"SH(complete -c polybar-msg -n '__polybar_msg_at cmd 0' -a ')SH" + join(msg_cmd_payloads, " ") +
           R"SH('
complete -c polybar-msg -n '__polybar_msg_at action 0' -a '(__polybar_msg_actions | string replace -r -- "^" "#")'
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
        command_line::option{"-h", "--help", "show this help and exit"},
        command_line::option{"-v", "--version", "show the version and build details (features, flags) and exit"},
        command_line::option{"-l", "--log", "log verbosity: error, warning, notice (default), info or trace", "LEVEL", {"error", "warning", "notice", "info", "trace"}},
        command_line::option{"-q", "--quiet", "log errors only (overrides -l)"},
        command_line::option{"-c", "--config", "the config file (default: the first of the paths under files)", "FILE"},
        command_line::option{"-r", "--reload", "restart the bar when the config, or a file it includes, changes"},
        command_line::option{"-d", "--dump", "print the value of PARAM in the bar's section and exit", "PARAM"},
        command_line::option{"", "--list-bars", "print the names of the config's bars, one per line, and exit"},
        command_line::option{"", "--list-keys", "print the keys of BAR's section (inherited ones too) and exit"},
        command_line::option{"", "--list-modules", "print BAR's modules, or every [module/NAME] when no bar is named, and exit"},
        command_line::option{"", "--list-actions", "print the actions of BAR's modules (of every module when no bar is named) as NAME.ACTION and exit"},
        command_line::option{"-m", "--list-monitors", "print the monitors (cloned ones left out) and exit"},
        command_line::option{"-M", "--list-all-monitors", "print every monitor, cloned ones too, and exit"},
        command_line::option{"-w", "--print-wmname", "print the WM_NAME of the bar's window and exit"},
        command_line::option{"-s", "--stdout", "print the bar's contents to stdout instead of drawing a window"},
        command_line::option{"-p", "--png", "save a PNG of the bar to FILE 3 seconds after it starts", "FILE"},
        command_line::option{"", "--completion", "print a completion script for zsh, bash or fish and exit", "SHELL", {"zsh", "bash", "fish"}},
    };
  // clang-format on
}

cli_help::page polybar_help(const string& prog) {
  cli_help::page p;
  p.prog = prog;
  p.usage = "[OPTION]... [BAR]";
  p.description =
      "A status bar for X11. Runs BAR, the config's [bar/BAR] section; with one bar in the config "
      "its name can be left out. polybar-msg sends running bars commands and module actions.";
  p.sections = group(polybar_options(),
      {
          {"options", {"--help", "--version"}},
          {"config", {"--config", "--reload", "--dump", "--list-bars", "--list-keys", "--list-modules", "--list-actions"}},
          {"logging", {"--log", "--quiet"}},
          {"monitors and windows", {"--list-monitors", "--list-all-monitors", "--print-wmname"}},
          {"output", {"--stdout", "--png"}},
          {"shell", {"--completion"}},
      });
  p.examples = {
      {prog + " top", "run [bar/top] from the default config"},
      {prog + " -r top", "the same, restarting when the config changes"},
      {prog + " -c ~/bars.ini --list-bars", "the bars another config defines"},
      {prog + " -d height top", "the height key of [bar/top]"},
      {prog + " -m", "monitor names, for the monitor key"},
      {prog + " -s top", "the bar's text on stdout, no window"},
      {prog + " --completion zsh", "a zsh completion script (also bash, fish)"},
  };
  p.notes = {
      {"files",
          "The config is the first of $XDG_CONFIG_HOME/polybar/config.ini, ~/.config/polybar/config.ini, "
          "$XDG_CONFIG_DIRS/polybar/config.ini (default /etc/xdg) and /etc/polybar/config.ini that exists "
          "(the name config, without .ini, is still read, deprecated)."},
      {"environment",
          "NO_COLOR turns the colors of this help off; FORCE_COLOR turns them on when the output is not a "
          "terminal."},
      {"", "See polybar(1) and polybar(5) for the config, polybar-msg(1) for messages."},
  };
  return p;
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

command_line::options msg_options() {
  // clang-format off
    return command_line::options{
        command_line::option{"-h", "--help", "show this help and exit"},
        command_line::option{"-p", "", "send to the bar with this PID only (default: every bar with IPC)", "PID"},
        command_line::option{"", "--list-pids", "print the PIDs of the bars that take messages, with their command lines, and exit"},
        command_line::option{"", "--list-modules", "print the modules the running bars show (one bar's with a PID after it), read with each bar's own config and environment, and exit"},
        command_line::option{"", "--list-actions", "print the actions of those modules as NAME.ACTION (a PID after it: one bar's) and exit"},
        command_line::option{"", "--completion", "print a completion script for zsh, bash or fish and exit", "SHELL", {"zsh", "bash", "fish"}},
    };
  // clang-format on
}

cli_help::page msg_help(const string& prog) {
  cli_help::page p;
  p.prog = prog;
  p.usage = "[-p PID] COMMAND ARGUMENT...";
  p.description =
      "Sends a command or a module action to running bars: every bar with enable-ipc = true, or the one "
      "-p names.";
  cli_help::section commands{"commands", {}};
  const vector<string> args{"ACTION", "COMMAND", "MODULE N"};
  for (size_t i = 0; i < msg_commands.size(); i++) {
    commands.rows.push_back(cli_help::row{"", msg_commands[i].first, args[i], msg_commands[i].second, true});
  }
  p.sections.push_back(commands);
  for (auto&& s : group(msg_options(), {{"options", {"--help", "-p", "--list-pids", "--list-modules", "--list-actions", "--completion"}}})) {
    p.sections.push_back(s);
  }
  p.examples = {
      {prog + " cmd toggle", "show or hide every bar"},
      {prog + " -p 4242 cmd restart", "restart one bar"},
      {prog + " action '#date.toggle'", "switch the date module's format"},
      {prog + " action '#ipc.send.hello'", "set the text of the ipc module named ipc"},
      {prog + " --list-pids", "the bars that take messages"},
  };
  p.notes = {
      {"", "Quote actions: an unquoted # starts a comment in most shells. See polybar-msg(1) for each "
           "module's actions."},
  };
  return p;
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
