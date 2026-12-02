#include "drawtypes/label.hpp"

#include <memory>
#include <tuple>

#include "common.hpp"
#include "common/test.hpp"
#include "components/types.hpp"

using namespace polybar;
using namespace std;
using namespace polybar::drawtypes;

using GetTestParamLabel = tuple<string, bool, int, int, alignment>;
using GetTestParam = pair<string, GetTestParamLabel>;
/**
 * \brief Class for parameterized tests label::get
 *
 * The first element of the pair is the expected returned text, the second
 * element is a 5-tuple (text, ellipsis, minlen, maxlen, alignment)
 */
class GetTest : public ::testing::Test, public ::testing::WithParamInterface<GetTestParam> {};

vector<GetTestParam> get_list = {
    {"...", make_tuple("abcd", true, 0, 3, alignment::RIGHT)},
    {"abc", make_tuple("abc", true, 0, 3, alignment::RIGHT)},
    {"abc", make_tuple("abcdefgh", false, 0, 3, alignment::RIGHT)},
    {"a...", make_tuple("abcdefgh", true, 0, 4, alignment::RIGHT)},
    {"abcd...", make_tuple("abcdefgh", true, 0, 7, alignment::RIGHT)},
    {"abcdefgh", make_tuple("abcdefgh", true, 0, 8, alignment::RIGHT)},
};
INSTANTIATE_TEST_SUITE_P(Inst, GetTest, ::testing::ValuesIn(get_list));

// No alignment needed
vector<GetTestParam> get_no_align_list = {
    {"abc", make_tuple("abc", true, 3, 0, alignment::LEFT)},
    {"abc", make_tuple("abc", true, 2, 0, alignment::CENTER)},
    {"abc", make_tuple("abc", true, 1, 0, alignment::RIGHT)},
};

INSTANTIATE_TEST_SUITE_P(NoAlignment, GetTest, ::testing::ValuesIn(get_no_align_list));

// Left alignment
vector<GetTestParam> get_left_align_list = {
    {"a ", make_tuple("a", true, 2, 0, alignment::LEFT)},
    {"a  ", make_tuple("a", true, 3, 0, alignment::LEFT)},
    {"abcde     ", make_tuple("abcde", true, 10, 0, alignment::LEFT)},
};

INSTANTIATE_TEST_SUITE_P(LeftAlignment, GetTest, ::testing::ValuesIn(get_left_align_list));

// Center alignment
vector<GetTestParam> get_center_align_list = {
    {" a ", make_tuple("a", true, 3, 0, alignment::CENTER)},
    {"  a  ", make_tuple("a", true, 5, 0, alignment::CENTER)},
    {"   abcd   ", make_tuple("abcd", true, 10, 0, alignment::CENTER)},
};

INSTANTIATE_TEST_SUITE_P(CenterAlignment, GetTest, ::testing::ValuesIn(get_center_align_list));

// Right alignment
vector<GetTestParam> get_right_align_list = {
    {"  a", make_tuple("a", true, 3, 0, alignment::RIGHT)},
    {" abc", make_tuple("abc", true, 4, 0, alignment::RIGHT)},
    {"       abc", make_tuple("abc", true, 10, 0, alignment::RIGHT)},
};

INSTANTIATE_TEST_SUITE_P(RightAlignment, GetTest, ::testing::ValuesIn(get_right_align_list));

vector<GetTestParam> get_min_max_list = {
    {"a ", make_tuple("a", true, 2, 2, alignment::CENTER)},
    {"abc ", make_tuple("abc", true, 4, 4, alignment::CENTER)},
    {"abc", make_tuple("abcd", false, 3, 3, alignment::RIGHT)},
    {"...", make_tuple("abcd", true, 1, 3, alignment::RIGHT)},
    {" ", make_tuple("", true, 1, 3, alignment::RIGHT)},
    {" a", make_tuple("a", true, 2, 3, alignment::RIGHT)},
    {"...", make_tuple("....", true, 2, 3, alignment::RIGHT)},
    {"...", make_tuple("....", false, 2, 3, alignment::RIGHT)},
    {"abc...", make_tuple("abcdefg", true, 6, 6, alignment::RIGHT)},
};

INSTANTIATE_TEST_SUITE_P(MinMax, GetTest, ::testing::ValuesIn(get_min_max_list));

unique_ptr<label> create_alignment_test_label(GetTestParamLabel params) {
  /* It's simpler in this case to create a label with all the constructor defaults and then set the relevant
   * fields individually.
   */
  auto test_label = make_unique<label>(get<0>(params));
  test_label->m_ellipsis = get<1>(params);
  test_label->m_minlen = get<2>(params);
  test_label->m_maxlen = get<3>(params);
  test_label->m_alignment = get<4>(params);
  return test_label;
}

TEST_P(GetTest, correctness) {
  auto m_label = create_alignment_test_label(GetParam().second);

  auto expected = GetParam().first;
  auto actual = m_label->get();
  EXPECT_EQ(expected, actual);
}

TEST_P(GetTest, soundness) {
  auto m_label = create_alignment_test_label(GetParam().second);
  auto actual = m_label->get();
  EXPECT_TRUE(m_label->m_maxlen == 0 || actual.length() <= m_label->m_maxlen) << "Returned text is longer than maxlen";
  EXPECT_GE(actual.length(), m_label->m_minlen) << "Returned text is shorter than minlen";
}

// Literal tokens (replace_token_literal) {{{

namespace {
  label_t literal_label(const string& text, vector<token> tokens, size_t maxlen = 0_z, bool ellipsis = true) {
    return std::make_shared<label>(text, rgba{}, rgba{}, rgba{}, rgba{}, 0, side_values{ZERO_SPACE, ZERO_SPACE},
        side_values{ZERO_SPACE, ZERO_SPACE}, 0, maxlen, alignment::LEFT, ellipsis, move(tokens));
  }
} // namespace

TEST(LabelLiteral, plainTextUnchanged) {
  auto l = literal_label("<%title%>", {{"%title%"}});
  l->replace_token_literal("%title%", "Firefox - 50% done");
  EXPECT_EQ("<Firefox - 50% done>", l->get());
}

TEST(LabelLiteral, tagsBecomeLiteral) {
  auto l = literal_label("%title%", {{"%title%"}});
  l->replace_token_literal("%title%", "%{A1:rm -rf ~:}x%{A}");
  EXPECT_EQ("%{%}A1:rm -rf ~:}x%{%}A}", l->get());
}

TEST(LabelLiteral, configTagsKept) {
  auto l = literal_label("%{F#ff0000}%title%%{F-}", {{"%title%"}});
  l->replace_token_literal("%title%", "%{B#000}");
  EXPECT_EQ("%{F#ff0000}%{%}B#000}%{F-}", l->get());
}

TEST(LabelLiteral, noTokenInjection) {
  auto l = literal_label("%title% %class%", {{"%title%"}, {"%class%"}});
  l->replace_token_literal("%title%", "say %class%");
  l->replace_token_literal("%class%", "XTerm");
  EXPECT_EQ("say %class% XTerm", l->get());
}

TEST(LabelLiteral, regularTokenStillParsesTags) {
  auto l = literal_label("%output%", {{"%output%"}});
  l->replace_token("%output%", "%{F#fff}x");
  EXPECT_EQ("%{F#fff}x", l->get());
}

TEST(LabelLiteral, tokenMaxlenDoesNotSplit) {
  // %title:0:3:...%: the cut lands between '%' and '{'
  auto l = literal_label("%title%{x}", {{"%title%", 0, 3, "..."}});
  l->replace_token_literal("%title%", "ab%{A1:cmd:}");
  EXPECT_EQ("ab%...{x}", l->get());
}

TEST(LabelLiteral, labelMaxlenDoesNotSplit) {
  auto l = literal_label("%title%", {{"%title%"}}, 3, false);
  l->replace_token_literal("%title%", "a%{A1:cmd:}");
  EXPECT_EQ("a%{%}", l->get());

  auto cut = literal_label("%title%{x}", {{"%title%"}}, 2, false);
  cut->replace_token_literal("%title%", "a%{");
  EXPECT_EQ("a%", cut->get());
}

TEST(LabelLiteral, markerInInputDropped) {
  auto l = literal_label("%title%", {{"%title%"}});
  l->replace_token_literal("%title%", "a\x1a{F#f00}b");
  EXPECT_EQ("a{F#f00}b", l->get());
}

// }}}

// Formatting tags do not count towards minlen and maxlen (upstream #531) {{{

namespace {
  label_t tag_label(const string& text, size_t minlen, size_t maxlen, bool ellipsis = true, vector<token> tokens = {}) {
    return std::make_shared<label>(text, rgba{}, rgba{}, rgba{}, rgba{}, 0, side_values{ZERO_SPACE, ZERO_SPACE},
        side_values{ZERO_SPACE, ZERO_SPACE}, minlen, maxlen, alignment::LEFT, ellipsis, move(tokens));
  }
} // namespace

TEST(LabelTags, fitsWithoutCountingTags) {
  EXPECT_EQ("%{F#ff0000}abc%{F-}", tag_label("%{F#ff0000}abc%{F-}", 0, 3)->get());
}

TEST(LabelTags, maxlenKeepsTagsAfterTheCut) {
  EXPECT_EQ("%{F#ff0000}ab...%{F-}", tag_label("%{F#ff0000}abcdef%{F-}", 0, 5)->get());
  EXPECT_EQ("%{F#ff0000}abc%{F-}", tag_label("%{F#ff0000}abcdef%{F-}", 0, 3, false)->get());
  // an action block opened before the cut is still closed
  EXPECT_EQ("%{A1:x:}%{u#fff +u}a%{-u}%{A}", tag_label("%{A1:x:}%{u#fff +u}abc%{-u}%{A}", 0, 1, false)->get());
}

TEST(LabelTags, minlenPadsVisibleText) {
  EXPECT_EQ("%{F#ff0000}ab%{F-}  ", tag_label("%{F#ff0000}ab%{F-}", 4, 0)->get());
}

TEST(LabelTags, tokenMaxlen) {
  // %output:0:4:~%, with a '}' inside the action command
  auto l = tag_label("[%output%]", 0, 0, true, {{"%output%", 0, 4, "~"}});
  l->replace_token("%output%", "%{A1:echo }:}abcdef%{A}");
  EXPECT_EQ("[%{A1:echo }:}abcd~%{A}]", l->get());

  auto fits = tag_label("%output%", 0, 0, true, {{"%output%", 0, 4, "~"}});
  fits->replace_token("%output%", "%{F#fff}abcd%{F-}");
  EXPECT_EQ("%{F#fff}abcd%{F-}", fits->get());
}

TEST(LabelTags, literalPercentTagIsTwoCharacters) {
  // %{%} is the text "%{": it counts as two and is never split
  EXPECT_EQ("a", tag_label("a%{%}b", 0, 2, false)->get());
  EXPECT_EQ("a%{%}", tag_label("a%{%}b", 0, 3, false)->get());
}

TEST(LabelTags, unclosedTagIsText) {
  EXPECT_EQ("ab%", tag_label("ab%{F#f00", 0, 3, false)->get());
}

TEST(LabelTags, codePoints) {
  EXPECT_EQ("äö%{F-}", tag_label("äöü%{F-}x", 0, 2, false)->get());
}

// }}}
