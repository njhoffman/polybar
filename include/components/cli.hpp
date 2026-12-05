#pragma once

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
cli_help::page polybar_help(const string& prog);

/// polybar-msg's options; it parses its arguments itself, these feed help and completion
command_line::options msg_options();
cli_help::page msg_help(const string& prog);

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
