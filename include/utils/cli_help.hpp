#pragma once

#include "common.hpp"

POLYBAR_NS

/**
 * --help pages for polybar and polybar-msg: grouped options, examples and
 * notes, colored like notifyd's (headings bold blue, the program bold magenta,
 * short flags green, long flags cyan, arguments yellow).
 */
namespace cli_help {
struct row {
  string flag;      // "-c", or empty
  string flag_long; // "--config", or a command name when command is set
  string arg;       // "FILE", or empty
  string desc;
  bool command{false}; // a polybar-msg command (action, cmd, hook) rather than an option
};

struct section {
  string title;
  vector<row> rows;
};

struct example {
  string command;
  string desc;
};

struct note {
  string title; // "files"; empty for a plain paragraph
  string text;
};

struct page {
  string prog;
  string usage; // after the program name: "[OPTION]... [BAR]"
  string description;
  vector<section> sections;
  vector<example> examples;
  vector<note> notes;
};

/**
 * The page as text, wrapped to width columns; ANSI colors when color is set.
 */
string render(const page& p, bool color, size_t width = 80);

/**
 * Whether help written to fd should be colored: NO_COLOR (set, not empty)
 * turns colors off, FORCE_COLOR or CLICOLOR_FORCE (not empty or 0) on;
 * otherwise when fd is a terminal and TERM is not dumb.
 */
bool color_wanted(int fd);

/**
 * The terminal width of fd, between 60 and 100; 80 when it is not a terminal.
 */
size_t width_of(int fd);

/**
 * Splits text into lines of at most width columns at spaces (a longer word
 * gets its own line).
 */
vector<string> wrap(const string& text, size_t width);
} // namespace cli_help

POLYBAR_NS_END
