#include "utils/cli_help.hpp"

#include <sys/ioctl.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>

POLYBAR_NS

namespace cli_help {
namespace {
  constexpr const char* HEADING = "\033[1;34m";
  constexpr const char* PROG = "\033[1;35m";
  constexpr const char* SHORT = "\033[1;32m";
  constexpr const char* LONG = "\033[1;36m";
  constexpr const char* ARG = "\033[1;33m";
  constexpr const char* COMMAND = "\033[1;32m";
  constexpr const char* RESET = "\033[0m";

  // the column option and example descriptions start at
  constexpr size_t DESC_COLUMN = 26;
  constexpr size_t EXAMPLE_COLUMN_MAX = 44;

  string paint(const char* code, const string& text, bool color) {
    return color && !text.empty() ? code + text + RESET : text;
  }

  bool env_set(const char* name) {
    const char* v = std::getenv(name);
    return v != nullptr && *v != '\0';
  }

  /*
   * The usage line after the program name: flags in green or cyan, upper
   * case words (FILE, BAR) in yellow, the rest as is.
   */
  string paint_usage(const string& usage, bool color) {
    if (!color) {
      return usage;
    }
    string out;
    size_t i = 0;
    while (i < usage.size()) {
      char c = usage[i];
      if (c == '-' && (i == 0 || !std::isalnum(static_cast<unsigned char>(usage[i - 1])))) {
        size_t end = i;
        while (end < usage.size() && (std::isalnum(static_cast<unsigned char>(usage[end])) || usage[end] == '-')) {
          end++;
        }
        string flag = usage.substr(i, end - i);
        out += paint(flag.compare(0, 2, "--") == 0 ? LONG : SHORT, flag, true);
        i = end;
      } else if (std::isupper(static_cast<unsigned char>(c))) {
        size_t end = i;
        while (end < usage.size() && (std::isupper(static_cast<unsigned char>(usage[end])) || usage[end] == '_')) {
          end++;
        }
        string word = usage.substr(i, end - i);
        out += word.size() > 1 ? paint(ARG, word, true) : word;
        i = end;
      } else {
        out += c;
        i++;
      }
    }
    return out;
  }

  /*
   * Appends the left column (already padded or not) and the description,
   * wrapped and indented to column.
   */
  void columns(string& out, const string& left, size_t left_len, const string& desc, size_t column, size_t width) {
    vector<string> lines = wrap(desc, width > column + 20 ? width - column : 20);
    out += left;
    if (lines.empty()) {
      out += "\n";
      return;
    }
    if (left_len + 2 <= column) {
      out += string(column - left_len, ' ');
    } else {
      out += "\n" + string(column, ' ');
    }
    out += lines[0] + "\n";
    for (size_t i = 1; i < lines.size(); i++) {
      out += string(column, ' ') + lines[i] + "\n";
    }
  }

  vector<string> split_lines(const string& text) {
    vector<string> parts;
    size_t start = 0;
    while (true) {
      size_t nl = text.find('\n', start);
      parts.emplace_back(text.substr(start, nl == string::npos ? string::npos : nl - start));
      if (nl == string::npos) {
        break;
      }
      start = nl + 1;
    }
    return parts;
  }

  void paragraph(string& out, const string& text, size_t indent, size_t width) {
    for (const auto& part : split_lines(text)) {
      for (const auto& line : wrap(part, width > indent + 20 ? width - indent : 20)) {
        out += string(indent, ' ') + line + "\n";
      }
    }
  }
} // namespace

vector<string> wrap(const string& text, size_t width) {
  vector<string> lines;
  string line;
  size_t i = 0;
  while (i < text.size()) {
    while (i < text.size() && text[i] == ' ') {
      i++;
    }
    size_t end = text.find(' ', i);
    if (end == string::npos) {
      end = text.size();
    }
    if (end == i) {
      break;
    }
    string word = text.substr(i, end - i);
    if (line.empty()) {
      line = word;
    } else if (line.size() + 1 + word.size() <= width) {
      line += " " + word;
    } else {
      lines.push_back(line);
      line = word;
    }
    i = end;
  }
  if (!line.empty()) {
    lines.push_back(line);
  }
  return lines;
}

string render(const page& p, bool color, size_t width) {
  string out;
  out += paint(HEADING, "usage:", color) + " " + paint(PROG, p.prog, color);
  if (!p.usage.empty()) {
    out += " " + paint_usage(p.usage, color);
  }
  out += "\n";

  if (!p.description.empty()) {
    out += "\n";
    paragraph(out, p.description, 0, width);
  }

  for (const auto& s : p.sections) {
    out += "\n" + paint(HEADING, s.title + ":", color) + "\n";
    for (const auto& r : s.rows) {
      string left = "  ";
      size_t len = 2;
      if (r.command) {
        left += paint(COMMAND, r.flag_long, color);
        len += r.flag_long.size();
      } else {
        if (r.flag.empty()) {
          left += "    ";
        } else {
          left += paint(SHORT, r.flag, color) + (r.flag_long.empty() ? "" : ", ");
          len -= r.flag_long.empty() ? 2 : 0;
        }
        len += 4;
        left += paint(LONG, r.flag_long, color);
        len += r.flag_long.size();
      }
      if (!r.arg.empty()) {
        left += " " + paint(ARG, r.arg, color);
        len += 1 + r.arg.size();
      }
      columns(out, left, len, r.desc, DESC_COLUMN, width);
    }
  }

  if (!p.examples.empty()) {
    size_t column = 0;
    for (const auto& e : p.examples) {
      column = std::max(column, e.command.size() + 4);
    }
    column = std::min(column, EXAMPLE_COLUMN_MAX);
    out += "\n" + paint(HEADING, "examples:", color) + "\n";
    for (const auto& e : p.examples) {
      string cmd = e.command;
      if (color && cmd.compare(0, p.prog.size(), p.prog) == 0 &&
          (cmd.size() == p.prog.size() || cmd[p.prog.size()] == ' ')) {
        cmd = paint(PROG, p.prog, true) + cmd.substr(p.prog.size());
      }
      columns(out, "  " + cmd, 2 + e.command.size(), e.desc, column, width);
    }
  }

  for (const auto& n : p.notes) {
    out += "\n";
    if (n.title.empty()) {
      paragraph(out, n.text, 0, width);
    } else {
      out += paint(HEADING, n.title + ":", color) + "\n";
      paragraph(out, n.text, 2, width);
    }
  }
  return out;
}

bool color_wanted(int fd) {
  if (env_set("NO_COLOR")) {
    return false;
  }
  for (const char* force : {"FORCE_COLOR", "CLICOLOR_FORCE"}) {
    if (env_set(force) && string{std::getenv(force)} != "0") {
      return true;
    }
  }
  const char* term = std::getenv("TERM");
  if (term != nullptr && string{term} == "dumb") {
    return false;
  }
  return isatty(fd) == 1;
}

size_t width_of(int fd) {
  struct winsize ws{};
  if (isatty(fd) != 1 || ioctl(fd, TIOCGWINSZ, &ws) != 0 || ws.ws_col == 0) {
    return 80;
  }
  return std::max<size_t>(60, std::min<size_t>(100, ws.ws_col));
}
} // namespace cli_help

POLYBAR_NS_END
