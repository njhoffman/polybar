#pragma once

#include "common.hpp"
#include "components/command_line.hpp"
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
