#include "utils/cli_help.hpp"

#include <sys/ioctl.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>

POLYBAR_NS

namespace cli_help {
namespace {
  constexpr const char* HEADING = "\033[1m";
  constexpr const char* NAME = "\033[1;36m";
  constexpr const char* PLACEHOLDER = "\033[4m";
  constexpr const char* DIM = "\033[2m";
  constexpr const char* RESET = "\033[0m";

  // the description column of two-column tables: after the longest name, within these
  constexpr size_t COLUMN_MIN = 12;
  constexpr size_t COLUMN_MAX = 30;
  constexpr size_t INDENT = 2;
  constexpr size_t EXAMPLE_INDENT = 6;
  constexpr size_t TEXT_MIN = 20;

  string paint(const char* code, const string& text, bool color) {
    return color && !text.empty() ? code + text + RESET : text;
  }

  bool env_set(const char* name) {
    const char* v = std::getenv(name);
    return v != nullptr && *v != '\0';
  }

  bool word_char(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-' || c == '#' || c == '~' || c == '/' ||
           c == '\'' || c == ':' || c == '.';
  }

  bool is_placeholder(const string& w) {
    bool letter = false;
    for (char c : w) {
      if (std::islower(static_cast<unsigned char>(c))) {
        return false;
      }
      letter = letter || std::isupper(static_cast<unsigned char>(c));
    }
    return letter && w.size() > 1;
  }

  /*
   * Names and usage lines: switches and (with literals) lowercase words in
   * the accent color, upper case placeholders underlined, the rest as is.
   * "switches", the placeholder for any of them, stays plain.
   */
  string paint_words(const string& text, bool literals, bool color) {
    if (!color) {
      return text;
    }
    string out;
    size_t i = 0;
    while (i < text.size()) {
      if (!word_char(text[i]) || text[i] == '.' || text[i] == ':') {
        out += text[i++];
        continue;
      }
      size_t end = i;
      while (end < text.size() && word_char(text[end]) &&
             !((text[end] == '.' || text[end] == ':') && (end + 1 == text.size() || text[end + 1] == ' '))) {
        end++;
      }
      // a switch keeps its =VALUE apart: --config=FILE
      string word = text.substr(i, end - i);
      if (word[0] == '-') {
        size_t eq = text.find('=', i);
        if (eq != string::npos && eq < end) {
          end = eq;
          word = text.substr(i, end - i);
        }
        out += paint(NAME, word, true);
      } else if (is_placeholder(word)) {
        out += paint(PLACEHOLDER, word, true);
      } else if (literals && word != "switches") {
        out += paint(NAME, word, true);
      } else {
        out += word;
      }
      i = end;
    }
    return out;
  }

  /*
   * Where a description's closing "(...)" (its allowed values and default)
   * starts, or npos
   */
  size_t trailing_note(const string& desc) {
    if (desc.empty() || desc.back() != ')') {
      return string::npos;
    }
    int depth = 0;
    for (size_t i = desc.size(); i-- > 0;) {
      if (desc[i] == ')') {
        depth++;
      } else if (desc[i] == '(' && --depth == 0) {
        return i;
      }
    }
    return string::npos;
  }

  /*
   * text wrapped to width - indent, each line indented; the part from dim_from
   * on (an offset in text) dim
   */
  void lines_at(string& out, const string& text, size_t indent, size_t width, bool color, size_t dim_from,
      bool first_inline = false) {
    auto lines = wrap(text, width > indent + TEXT_MIN ? width - indent : TEXT_MIN);
    size_t offset = 0;
    for (size_t n = 0; n < lines.size(); n++) {
      const auto& line = lines[n];
      if (!(first_inline && n == 0)) {
        out += string(indent, ' ');
      }
      size_t start = text.find(line, offset);
      if (start == string::npos) {
        start = offset;
      }
      if (color && dim_from != string::npos && dim_from < start + line.size()) {
        size_t cut = dim_from > start ? dim_from - start : 0;
        out += line.substr(0, cut) + paint(DIM, line.substr(cut), true);
      } else {
        out += line;
      }
      out += "\n";
      offset = start + line.size();
    }
  }

  void heading(string& out, const string& title, bool color) {
    out += "\n" + paint(HEADING, title + ":", color) + "\n";
  }

  void paragraphs(string& out, const string& text, size_t width) {
    size_t start = 0;
    while (start <= text.size()) {
      size_t nl = text.find('\n', start);
      string part = text.substr(start, nl == string::npos ? string::npos : nl - start);
      lines_at(out, part, INDENT, width, false, string::npos);
      if (nl == string::npos) {
        break;
      }
      start = nl + 1;
    }
  }

  // how a table paints its names
  enum class names { LITERALS, SWITCHES, WHOLE };

  void table(string& out, const vector<row>& rows, size_t column, size_t width, bool color, names how) {
    for (const auto& r : rows) {
      if (r.name.empty()) {
        out += "\n";
        continue;
      }
      out += string(INDENT, ' ') +
             (how == names::WHOLE ? paint(NAME, r.name, color) : paint_words(r.name, how == names::LITERALS, color));
      size_t len = INDENT + r.name.size();
      if (r.desc.empty()) {
        out += "\n";
        continue;
      }
      if (len + 2 <= column) {
        out += string(column - len, ' ');
        lines_at(out, r.desc, column, width, color, trailing_note(r.desc), true);
      } else {
        out += "\n";
        lines_at(out, r.desc, column, width, color, trailing_note(r.desc));
      }
    }
  }

  /*
   * The description column of every table of p: after the longest name that
   * fits within COLUMN_MAX (a longer one puts its description on the next line)
   */
  size_t column_of(const page& p) {
    size_t longest = 0;
    for (const auto* rows : {&p.commands, &p.arguments, &p.switches, &p.environment}) {
      for (const auto& r : *rows) {
        if (INDENT + r.name.size() + 2 <= COLUMN_MAX) {
          longest = std::max(longest, r.name.size());
        }
      }
    }
    return std::max(COLUMN_MIN, std::min(COLUMN_MAX, INDENT + longest + 2));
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
  string out = paint(NAME, p.name, color) + " - " + p.summary + "\n";
  size_t column = column_of(p);

  heading(out, "Usage", color);
  for (const auto& u : p.usage) {
    out += string(INDENT, ' ') + paint_words(u, true, color) + "\n";
  }
  if (!p.description.empty()) {
    heading(out, "Description", color);
    paragraphs(out, p.description, width);
  }
  if (!p.commands.empty()) {
    heading(out, "Commands", color);
    table(out, p.commands, column, width, color, names::LITERALS);
  }
  if (!p.arguments.empty()) {
    heading(out, "Arguments", color);
    table(out, p.arguments, column, width, color, names::LITERALS);
  }
  if (!p.switches.empty() || !p.global_switches.empty()) {
    heading(out, "Switches", color);
    table(out, p.switches, column, width, color, names::SWITCHES);
    if (!p.global_switches.empty()) {
      out += string(INDENT, ' ') + "Global switches: " + paint_words(p.global_switches, true, color) + "\n";
    }
  }
  if (!p.environment.empty()) {
    heading(out, "Environment", color);
    table(out, p.environment, column, width, color, names::WHOLE);
  }
  if (!p.files.empty()) {
    heading(out, "Files", color);
    paragraphs(out, p.files, width);
  }
  if (!p.examples.empty()) {
    heading(out, "Examples", color);
    for (const auto& e : p.examples) {
      string cmd = e.command;
      size_t sp = cmd.find(' ');
      string prog = cmd.substr(0, sp);
      out += string(INDENT, ' ') + paint(NAME, prog, color) + (sp == string::npos ? "" : cmd.substr(sp)) + "\n";
      lines_at(out, e.desc, EXAMPLE_INDENT, width, false, string::npos);
    }
  }
  if (!p.see_also.empty()) {
    heading(out, "See also", color);
    out += string(INDENT, ' ') + p.see_also + "\n";
  }
  if (!p.closing.empty()) {
    out += "\n" + p.closing + "\n";
  }
  return out;
}

bool color_wanted(int fd) {
  if (env_set("NO_COLOR")) {
    return false;
  }
  for (const char* force : {"CLICOLOR_FORCE", "FORCE_COLOR"}) {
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
  constexpr size_t MIN = 40;
  constexpr size_t MAX = 100;
  constexpr size_t DEFAULT = 80;
  size_t cols = 0;
  for (const char* var : {"FZF_PREVIEW_COLUMNS", "COLUMNS"}) {
    if (env_set(var)) {
      char* end = nullptr;
      long n = std::strtol(std::getenv(var), &end, 10);
      if (end != nullptr && *end == '\0' && n > 0) {
        cols = static_cast<size_t>(n);
        break;
      }
    }
  }
  struct winsize ws{};
  if (cols == 0 && isatty(fd) == 1 && ioctl(fd, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) {
    cols = ws.ws_col;
  }
  if (cols == 0) {
    return DEFAULT;
  }
  return std::max(MIN, std::min(MAX, cols));
}
} // namespace cli_help

POLYBAR_NS_END
