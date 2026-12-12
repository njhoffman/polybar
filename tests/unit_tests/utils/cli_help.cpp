#include "utils/cli_help.hpp"

#include <cstdlib>

#include "common/test.hpp"

using namespace polybar;
using namespace cli_help;

namespace {
page sample() {
  page p;
  p.name = "prog";
  p.summary = "Do things to bars";
  p.usage = {"prog [switches] [BAR]", "prog help [TOPIC]"};
  p.description = "Does things.\nA second paragraph.";
  p.commands = {{"help", "Show the help"}};
  p.arguments = {{"BAR", "A bar"}, {"show", "A literal value"}};
  p.switches = {
      {"-h, --help", "Show this help"},
      {"    --only-long", "No short flag"},
      {},
      {"-c, --config=FILE", "The config (default: none)"},
      {"-M, --list-all-monitors-and-more", "A switch too long for the column"},
  };
  p.environment = {{"NO_COLOR", "No colors"}};
  p.files = "The config.";
  p.examples = {{"prog top", "Run top"}, {"prog -c x.ini top", "Run top from x.ini"}};
  p.see_also = "prog-msg, prog(1)";
  p.closing = "Run prog help TOPIC for a topic.";
  return p;
}

string strip(const string& s) {
  string out;
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] == '\033') {
      while (i < s.size() && s[i] != 'm') {
        i++;
      }
    } else {
      out += s[i];
    }
  }
  return out;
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

TEST(CliHelpRender, lineOneAndSectionsInOrder) {
  string out = render(sample(), false);
  EXPECT_EQ(string::npos, out.find('\033'));
  EXPECT_EQ(0, out.find("prog - Do things to bars\n\nUsage:\n  prog [switches] [BAR]\n  prog help [TOPIC]\n"));
  size_t last = 0;
  for (const char* h : {"\nUsage:\n", "\nDescription:\n", "\nCommands:\n", "\nArguments:\n", "\nSwitches:\n",
           "\nEnvironment:\n", "\nFiles:\n", "\nExamples:\n", "\nSee also:\n"}) {
    size_t pos = out.find(h);
    ASSERT_NE(string::npos, pos) << h;
    EXPECT_LT(last, pos) << h;
    last = pos;
  }
  EXPECT_NE(string::npos, out.find("\nDescription:\n  Does things.\n  A second paragraph.\n"));
  EXPECT_NE(string::npos, out.find("\nFiles:\n  The config.\n"));
  EXPECT_NE(string::npos, out.find("\nSee also:\n  prog-msg, prog(1)\n"));
  // the closing line comes last, after a blank line
  EXPECT_EQ(out.size() - string("\nRun prog help TOPIC for a topic.\n").size(),
      out.rfind("\nRun prog help TOPIC for a topic.\n"));
}

TEST(CliHelpRender, optionalSectionsAreLeftOut) {
  page p;
  p.name = "prog x";
  p.summary = "A topic";
  p.usage = {"prog -x"};
  string out = render(p, false);
  EXPECT_EQ("prog x - A topic\n\nUsage:\n  prog -x\n", out);
}

TEST(CliHelpRender, oneDescriptionColumn) {
  string out = render(sample(), false);
  // the longest name that fits sets the column for every table: "  -c, --config=FILE" + 2
  const string pad = string(21 - 2 - 10, ' ');
  EXPECT_EQ("  -h, --help" + pad + "Show this help", line_with(out, "--help"));
  EXPECT_EQ("  help" + string(21 - 6, ' ') + "Show the help", line_with(out, "Show the help"));
  EXPECT_EQ("  BAR" + string(21 - 5, ' ') + "A bar", line_with(out, "A bar"));
  EXPECT_EQ("  NO_COLOR" + string(21 - 10, ' ') + "No colors", line_with(out, "No colors"));
  // a name wider than the column (30 at most) puts its description on the next line
  EXPECT_NE(string::npos, out.find("  -M, --list-all-monitors-and-more\n" + string(21, ' ') + "A switch too long"));
  // a blank row between groups of switches
  EXPECT_NE(string::npos, out.find("No short flag\n\n  -c, --config=FILE"));
}

TEST(CliHelpRender, globalSwitches) {
  page p;
  p.name = "prog cmd";
  p.summary = "A command";
  p.usage = {"prog cmd"};
  p.global_switches = "prog --help";
  EXPECT_NE(string::npos, render(p, false).find("\nSwitches:\n  Global switches: prog --help\n"));
}

TEST(CliHelpRender, examplesAtIndentTwoAndSix) {
  string out = render(sample(), false);
  EXPECT_NE(string::npos,
      out.find("\nExamples:\n  prog top\n      Run top\n  prog -c x.ini top\n      Run top from x.ini\n"));
}

TEST(CliHelpRender, wrapsInTheDescriptionColumn) {
  page p = sample();
  p.switches[0].desc = "word word word word word word word word word word word word word word";
  string out = render(p, false, 60);
  // 60 columns leave 39 for the description, continued in column 21
  EXPECT_NE(string::npos,
      out.find("  -h, --help         word word word word word word word word\n" + string(21, ' ') + "word"));
}

TEST(CliHelpRender, colorsKeepTheLayout) {
  string colored = render(sample(), true);
  EXPECT_EQ(render(sample(), false), strip(colored));
  // headings bold, names in the accent color, placeholders underlined, the closing (...) dim
  EXPECT_NE(string::npos, colored.find("\033[1mUsage:\033[0m"));
  EXPECT_EQ(0, colored.find("\033[1;36mprog\033[0m - Do things"));
  EXPECT_NE(string::npos, colored.find("\033[1;36m-c\033[0m, \033[1;36m--config\033[0m=\033[4mFILE\033[0m"));
  EXPECT_NE(string::npos, colored.find("\033[1;36mhelp\033[0m"));
  EXPECT_NE(string::npos, colored.find("\033[4mBAR\033[0m"));
  EXPECT_NE(string::npos, colored.find("The config \033[2m(default: none)\033[0m"));
  // "switches" in a usage line is not a name
  EXPECT_NE(string::npos, colored.find(" [switches] "));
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

TEST(CliHelpColor, width) {
  {
    Env fzf("FZF_PREVIEW_COLUMNS", nullptr);
    Env cols("COLUMNS", nullptr);
    // fd -1 is no terminal
    EXPECT_EQ(80, width_of(-1));
  }
  {
    Env fzf("FZF_PREVIEW_COLUMNS", "70");
    Env cols("COLUMNS", "90");
    EXPECT_EQ(70, width_of(-1));
  }
  {
    Env fzf("FZF_PREVIEW_COLUMNS", nullptr);
    Env cols("COLUMNS", "90");
    EXPECT_EQ(90, width_of(-1));
  }
  {
    Env fzf("FZF_PREVIEW_COLUMNS", "300");
    EXPECT_EQ(100, width_of(-1));
  }
  {
    Env fzf("FZF_PREVIEW_COLUMNS", "10");
    EXPECT_EQ(40, width_of(-1));
  }
  {
    Env fzf("FZF_PREVIEW_COLUMNS", "wide");
    Env cols("COLUMNS", nullptr);
    EXPECT_EQ(80, width_of(-1));
  }
}
