#include "utils/cli_help.hpp"

#include <cstdlib>

#include "common/test.hpp"

using namespace polybar;
using namespace cli_help;

namespace {
page sample() {
  page p;
  p.prog = "prog";
  p.usage = "[-c FILE] [BAR]";
  p.description = "Does things.";
  p.sections = {
      {"options",
          {
              {"-h", "--help", "", "show this help"},
              {"", "--only-long", "", "no short flag"},
              {"-c", "--config", "FILE", "the config"},
              {"-M", "--list-all-monitors-and-more", "", "a flag too long for the column"},
          }},
      {"commands", {{"", "cmd", "COMMAND", "a command", true}}},
  };
  p.examples = {{"prog top", "run top"}, {"other", "not the program"}};
  p.notes = {{"files", "the config"}, {"", "See prog(1)."}};
  return p;
}

// the line of out that contains text
string line_with(const string& out, const string& text) {
  auto pos = out.find(text);
  if (pos == string::npos) {
    return "";
  }
  auto start = out.rfind('\n', pos);
  start = start == string::npos ? 0 : start + 1;
  return out.substr(start, out.find('\n', pos) - start);
}

class Env {
 public:
  Env(const char* name, const char* value) : m_name(name) {
    const char* old = std::getenv(name);
    m_had = old != nullptr;
    m_old = m_had ? old : "";
    if (value) {
      setenv(name, value, 1);
    } else {
      unsetenv(name);
    }
  }
  ~Env() {
    if (m_had) {
      setenv(m_name, m_old.c_str(), 1);
    } else {
      unsetenv(m_name);
    }
  }

 private:
  const char* m_name;
  bool m_had;
  string m_old;
};
} // namespace

TEST(CliHelpWrap, wrapsAtSpaces) {
  EXPECT_EQ((vector<string>{"one two", "three"}), wrap("one two three", 8));
  EXPECT_EQ((vector<string>{"one", "two"}), wrap("  one   two  ", 3));
  EXPECT_EQ((vector<string>{"short", "averyveryverylongword", "end"}), wrap("short averyveryverylongword end", 10));
  EXPECT_TRUE(wrap("", 10).empty());
}

TEST(CliHelpRender, plainHasNoEscapes) {
  string out = render(sample(), false);
  EXPECT_EQ(string::npos, out.find('\033'));
  EXPECT_EQ(0, out.find("usage: prog [-c FILE] [BAR]\n"));
}

TEST(CliHelpRender, columns) {
  string out = render(sample(), false);
  // descriptions start in column 26
  EXPECT_EQ("  -h, --help              show this help", line_with(out, "--help"));
  EXPECT_EQ("      --only-long         no short flag", line_with(out, "--only-long"));
  EXPECT_EQ("  -c, --config FILE       the config", line_with(out, "--config"));
  EXPECT_EQ("  cmd COMMAND             a command", line_with(out, "cmd COMMAND"));
  // a flag wider than the column puts its description on the next line
  EXPECT_NE(string::npos, out.find("  -M, --list-all-monitors-and-more\n" + string(26, ' ') + "a flag too long"));
}

TEST(CliHelpRender, sectionsExamplesNotes) {
  string out = render(sample(), false);
  EXPECT_NE(string::npos, out.find("\noptions:\n"));
  EXPECT_NE(string::npos, out.find("\ncommands:\n"));
  EXPECT_NE(string::npos, out.find("\nexamples:\n  prog top  run top\n  other     not the program\n"));
  EXPECT_NE(string::npos, out.find("\nfiles:\n  the config\n"));
  EXPECT_NE(string::npos, out.find("\nSee prog(1).\n"));
}

TEST(CliHelpRender, wrapsLongDescriptions) {
  page p = sample();
  p.sections[0].rows[0].desc = "word word word word word word word word word word word word word word";
  string out = render(p, false, 60);
  // 60 columns leave 34 for the description, continued in column 26
  EXPECT_NE(string::npos,
      out.find("  -h, --help              word word word word word word word\n" + string(26, ' ') + "word"));
}

TEST(CliHelpRender, colors) {
  string out = render(sample(), true);
  EXPECT_NE(string::npos, out.find("\033[1;34musage:\033[0m \033[1;35mprog\033[0m"));
  EXPECT_NE(string::npos, out.find("\033[1;32m-c\033[0m, \033[1;36m--config\033[0m \033[1;33mFILE\033[0m"));
  EXPECT_NE(string::npos, out.find("\033[1;34moptions:\033[0m"));
  // usage: flags and upper case words
  EXPECT_NE(string::npos, out.find("[\033[1;32m-c\033[0m \033[1;33mFILE\033[0m]"));
  // the program in examples, not other commands
  EXPECT_NE(string::npos, out.find("  \033[1;35mprog\033[0m top"));
  EXPECT_NE(string::npos, out.find("  other "));
  // columns are counted without the escapes
  EXPECT_NE(string::npos, out.find("\033[1;36m--help\033[0m              show this help"));
}

TEST(CliHelpColor, environment) {
  Env term("TERM", "xterm");
  {
    Env no("NO_COLOR", "1");
    Env force("FORCE_COLOR", "1");
    EXPECT_FALSE(color_wanted(-1));
  }
  {
    Env no("NO_COLOR", "");
    Env force("FORCE_COLOR", "1");
    EXPECT_TRUE(color_wanted(-1));
  }
  {
    Env no("NO_COLOR", nullptr);
    Env force("FORCE_COLOR", "0");
    Env clicolor("CLICOLOR_FORCE", nullptr);
    // fd -1 is no terminal
    EXPECT_FALSE(color_wanted(-1));
  }
  {
    Env no("NO_COLOR", nullptr);
    Env force("FORCE_COLOR", nullptr);
    Env clicolor("CLICOLOR_FORCE", "1");
    EXPECT_TRUE(color_wanted(-1));
  }
}

TEST(CliHelpColor, widthOfNoTerminal) {
  EXPECT_EQ(80, width_of(-1));
}
