#pragma once

#include <optional>

#include "common.hpp"
#include "components/command_line.hpp"
#include "components/config.hpp"
#include "utils/cli_help.hpp"

POLYBAR_NS

/**
 * The command lines of polybar and polybar-msg: their options, --help pages
 * and --completion scripts, kept together so the three cannot drift apart.
 */
namespace cli {
/// The shells --completion writes for
const vector<string>& completion_shells();

command_line::options polybar_options();

/// polybar-msg's options; it parses its arguments itself, these feed help and completion
command_line::options msg_options();

/**
 * The help pages (help-format v1): topic empty for the program's own page,
 * else a command (polybar-msg's action, cmd, hook; help in both) or a topic,
 * a value a switch or command takes (a log level, a shell, a cmd command).
 *
 * @throws std::invalid_argument for an unknown topic
 */
cli_help::page polybar_help(const string& topic = "");
cli_help::page msg_help(const string& topic = "");
/// polybar_help or msg_help, by program ("polybar" or "polybar-msg")
cli_help::page help_page(const string& program, const string& topic);

/// program's commands (polybar: help; polybar-msg: action, cmd, hook, help) and their summaries
vector<pair<string, string>> commands(const string& program);

/// program's help topics other than its commands, with their one-line summaries
vector<pair<string, string>> topics(const string& program);

/**
 * The help page a command line (its arguments, without the program) asks
 * for: "" for the program's own page, a command or a topic; none when it asks
 * for no help. -h and --help anywhere ask for it (polybar-msg COMMAND --help:
 * the command's page), and so does help as the first operand: help TOPIC,
 * help --help (the help command's page). After --, help is an operand like
 * any other.
 */
std::optional<string> help_topic(const string& program, const vector<string>& args);

/**
 * Writes the help page of program for topic (see help_page) to stdout,
 * colored and wrapped for it; an unknown topic is an error on stderr.
 *
 * @return the exit status: EXIT_SUCCESS, or EXIT_FAILURE for an unknown topic
 */
int print_help(const string& program, const string& topic);

/**
 * The config file and bar a polybar command line runs
 */
struct invocation {
  string config; // -c FILE; empty for the default config
  string bar;    // empty when the config has one bar
};

/**
 * What a polybar command line (its arguments, without the program) runs, as
 * polybar reads it.
 *
 * @throws command_line::argument_error, command_line::value_error for arguments polybar rejects
 */
invocation parse_invocation(const vector<string>& args);

/**
 * "NAME.ACTION" for the actions of each module in names, by the type its
 * section in conf gives (see module_actions::lines), without repeats
 */
vector<string> action_lines(const config& conf, const vector<string>& names);

/**
 * The completion script for polybar ("polybar") or polybar-msg ("polybar-msg")
 * in shell (zsh, bash or fish). Bar names, keys, modules and PIDs are read
 * when completing, from `polybar --list-bars`, `--list-keys`, `--list-modules`
 * and `polybar-msg --list-pids`.
 *
 * @throws std::invalid_argument for another program or shell
 */
string completion(const string& program, const string& shell);
} // namespace cli

POLYBAR_NS_END
