#pragma once

#include "common.hpp"

POLYBAR_NS

/**
 * Help pages for polybar and polybar-msg in help-format v1: line 1
 * `NAME [SUB] - summary`, then Usage, Description, Commands, Arguments,
 * Switches, Environment, Files, Examples and See also, each optional but
 * Usage, and an optional closing line. Headings bold, command and switch
 * names in one accent color, placeholders underlined, the allowed values and
 * default at the end of a description dim; the plain text has the same
 * layout.
 */
namespace cli_help {
  /**
   * A row of a two-column table: a command (`action`), an argument (`BAR`,
   * `show`), a switch (`-c, --config=FILE`) or a variable (`NO_COLOR`). A row
   * with an empty name is a blank line, between groups of switches.
   */
  struct row {
    string name;
    string desc;
  };

struct example {
  string command;  // a whole command, as typed
  string desc;
};

struct page {
  string name;           // "polybar", "polybar-msg cmd", "polybar trace"
  string summary;        // at most 70 characters, no final period
  vector<string> usage;  // whole lines: "polybar [switches] [BAR]"
  string description;    // paragraphs, separated by "\n"
  vector<row> commands;
  vector<row> arguments;
  vector<row> switches;
  string global_switches;  // "polybar-msg --help": ends Switches with "Global switches: ..."
  vector<row> environment;
  string files;
  vector<example> examples;
  string see_also;
  string closing;  // a last line after the sections: "Run polybar-msg COMMAND --help for details."
};

/**
 * The page as text, wrapped to width columns; ANSI colors when color is set.
 */
string render(const page& p, bool color, size_t width = 80);

/**
 * Whether help written to fd should be colored: NO_COLOR (set, not empty)
 * turns colors off, CLICOLOR_FORCE or FORCE_COLOR (not empty or 0) on;
 * otherwise when fd is a terminal and TERM is not dumb.
 */
bool color_wanted(int fd);

/**
 * The width to wrap help to: FZF_PREVIEW_COLUMNS, else COLUMNS, else the
 * terminal width of fd, at most 100 (and at least 40); 80 when none is known.
 */
size_t width_of(int fd);

/**
 * Splits text into lines of at most width columns at spaces (a longer word
 * gets its own line).
 */
vector<string> wrap(const string& text, size_t width);
} // namespace cli_help

POLYBAR_NS_END
