#include "tags/dispatch.hpp"

#include <cmath>

#include "common/test.hpp"
#include "components/logger.hpp"
#include "events/signal_emitter.hpp"
#include "gmock/gmock.h"

using namespace polybar;
using namespace std;
using namespace tags;

using ::testing::_;
using ::testing::AllOf;
using ::testing::InSequence;
using ::testing::Property;
using ::testing::Return;
using ::testing::Truly;

namespace polybar {
  inline bool operator==(const extent_val& a, const extent_val& b) {
    return a.type == b.type && a.value == b.value;
  }
} // namespace polybar

/**
 * Fake renderer that just tracks the current x-position per alignment.
 *
 * Each text character and point is treated as a single pixel.
 */
class FakeRenderer : public renderer_interface {
 public:
  FakeRenderer(action_context& action_ctxt) : renderer_interface(action_ctxt){};

  void render_offset(const tags::context& ctxt, const extent_val offset) override {
    EXPECT_NE(alignment::NONE, ctxt.get_alignment());
    block_x[ctxt.get_alignment()] += offset.value;
  };

  void render_text(const tags::context& ctxt, const string&& str) override {
    EXPECT_NE(alignment::NONE, ctxt.get_alignment());
    block_x[ctxt.get_alignment()] += str.size();
  };

  void change_alignment(const tags::context& ctxt) override {
    EXPECT_NE(alignment::NONE, ctxt.get_alignment());
  };

  double get_x(const tags::context& ctxt) const override {
    EXPECT_NE(alignment::NONE, ctxt.get_alignment());
    return block_x.at(ctxt.get_alignment());
  };

  double get_alignment_start(const alignment) const override {
    return 0;
  };

  void apply_tray_position(const tags::context&) override{};

  // a minimum width region pads like the renderer: what it holds, moved by the padding before it
  void begin_minwidth(const tags::context& ctxt) override {
    minwidth_start.push_back(block_x[ctxt.get_alignment()]);
  }

  double end_minwidth(const tags::context& ctxt, extent_val width, char side) override {
    double start = minwidth_start.back();
    minwidth_start.pop_back();
    double drawn = block_x[ctxt.get_alignment()] - start;
    double pad = std::max(0.0, static_cast<double>(width.value) - drawn);
    double before = side == 'r' ? pad : side == 'c' ? std::floor(pad / 2) : 0.0;
    block_x[ctxt.get_alignment()] = static_cast<int>(start + drawn + pad);
    return before;
  }

  vector<double> minwidth_start;

 protected:
  map<alignment, int> block_x = {
      {alignment::LEFT, 0},
      {alignment::CENTER, 0},
      {alignment::RIGHT, 0},
  };
};

/**
 * A FakeRenderer whose left block has room for limit pixels, with an ellipsis of one
 */
class ShrinkRenderer : public FakeRenderer {
 public:
  ShrinkRenderer(action_context& action_ctxt, int limit) : FakeRenderer(action_ctxt), limit(limit){};

  double left_overflow() const override {
    return block_x.at(alignment::LEFT) - limit;
  }

  void restart() override {
    EXPECT_TRUE(starts.empty());
    restarts++;
    text.clear();
    for (auto& b : block_x) {
      b.second = 0;
    }
  }

  void render_text(const tags::context& ctxt, const string&& str) override {
    if (ctxt.get_alignment() == alignment::LEFT) {
      text += str;
    }
    FakeRenderer::render_text(ctxt, string{str});
  }

  void begin_shrink(const tags::context& ctxt) override {
    starts.push_back(block_x[ctxt.get_alignment()]);
  }

  shrink_window end_shrink(
      const tags::context& ctxt, double width, double keep, const vector<double>& edges) override {
    int start = starts.back();
    starts.pop_back();
    auto w = fit_shrink_window(block_x[ctxt.get_alignment()] - start, width, 1, keep, edges);
    text = text.substr(0, start) + (w.lead ? "~" : "") + text.substr(start + w.from, w.to - w.from) +
           (w.tail ? "~" : "");
    block_x[ctxt.get_alignment()] = start + w.width();
    return w;
  }

  int limit;
  int restarts{0};
  /// what the left block shows
  string text;
  vector<int> starts;
};

class MockRenderer : public renderer_interface {
 public:
  MockRenderer(action_context& action_ctxt) : renderer_interface(action_ctxt), fake(action_ctxt){};

  MOCK_METHOD(void, render_offset, (const context& ctxt, const extent_val offset), (override));
  MOCK_METHOD(void, render_text, (const context& ctxt, const string&& str), (override));
  MOCK_METHOD(void, change_alignment, (const context& ctxt), (override));
  MOCK_METHOD(double, get_x, (const context& ctxt), (const, override));
  MOCK_METHOD(double, get_alignment_start, (const alignment align), (const, override));
  MOCK_METHOD(void, apply_tray_position, (const polybar::tags::context& context), (override));
  MOCK_METHOD(void, begin_minwidth, (const context& ctxt), (override));
  MOCK_METHOD(double, end_minwidth, (const context& ctxt, extent_val width, char side), (override));

  void DelegateToFake() {
    ON_CALL(*this, render_offset).WillByDefault([this](const context& ctxt, const extent_val offset) {
      fake.render_offset(ctxt, offset);
    });

    ON_CALL(*this, render_text).WillByDefault([this](const context& ctxt, const string&& str) {
      fake.render_text(ctxt, std::forward<const string>(str));
    });

    ON_CALL(*this, get_x).WillByDefault([this](const context& ctxt) { return fake.get_x(ctxt); });

    ON_CALL(*this, get_alignment_start).WillByDefault([this](const alignment a) {
      return fake.get_alignment_start(a);
    });

    ON_CALL(*this, apply_tray_position).WillByDefault([this](const context& context) {
      return fake.apply_tray_position(context);
    });

    ON_CALL(*this, begin_minwidth).WillByDefault([this](const context& ctxt) { fake.begin_minwidth(ctxt); });

    ON_CALL(*this, end_minwidth).WillByDefault([this](const context& ctxt, extent_val width, char side) {
      return fake.end_minwidth(ctxt, width, side);
    });
  }

 private:
  FakeRenderer fake;
};

static auto match_fg = [](rgba c) { return Property("get_fg", &context::get_fg, c); };
static auto match_bg = [](rgba c) { return Property("get_bg", &context::get_bg, c); };
static auto match_ol = [](rgba c) { return Property("get_ol", &context::get_ol, c); };
static auto match_ul = [](rgba c) { return Property("get_ul", &context::get_ul, c); };
static auto match_font = [](int font) { return Property("get_font", &context::get_font, font); };
static auto match_overline = [](bool has) { return Property("has_overline", &context::has_overline, has); };
static auto match_underline = [](bool has) { return Property("has_underline", &context::has_underline, has); };

static auto match_align = [](alignment align) { return Property("get_alignment", &context::get_alignment, align); };
static auto match_left_align = match_align(alignment::LEFT);
static auto match_center_align = match_align(alignment::CENTER);
static auto match_right_align = match_align(alignment::RIGHT);

class DispatchTest : public ::testing::Test {
 protected:
  unique_ptr<action_context> m_action_ctxt = make_unique<action_context>();

  unique_ptr<dispatch> m_dispatch = make_unique<dispatch>(logger(loglevel::NONE), *m_action_ctxt);

  ::testing::NiceMock<MockRenderer> r{*m_action_ctxt};
  void SetUp() override {
    r.DelegateToFake();
  }
};

TEST_F(DispatchTest, ignoreFormatting) {
  {
    InSequence seq;
    EXPECT_CALL(r, render_offset(_, extent_val{extent_type::PIXEL, 10})).Times(1);
    EXPECT_CALL(r, render_text(_, string{"abc"})).Times(1);
    EXPECT_CALL(r, render_text(_, string{"foo"})).Times(1);
  }

  bar_settings settings;
  m_dispatch->parse(settings, r, "%{l}%{O10}%{F#ff0000}abc%{F-}foo");
}

TEST_F(DispatchTest, formatting) {
  bar_settings settings;
  rgba bar_fg = settings.foreground;
  rgba bar_bg = settings.background;

  rgba c1{"#ff0000"};
  rgba c2{"#00ff00"};
  rgba c3{"#0000ff"};
  rgba c4{"#f0f0f0"};

  {
    InSequence seq;
    EXPECT_CALL(r, change_alignment(match_left_align)).Times(1);
    EXPECT_CALL(r, render_offset(_, extent_val{extent_type::PIXEL, 10})).Times(1);
    EXPECT_CALL(r, render_text(match_fg(c1), string{"abc"})).Times(1);
    EXPECT_CALL(r, render_text(match_fg(bar_fg), string{"foo"})).Times(1);
    EXPECT_CALL(r, change_alignment(match_left_align)).Times(1);
    EXPECT_CALL(r, render_text(AllOf(match_left_align, match_bg(c2), match_fg(bar_fg)), string{"bar"})).Times(1);
    EXPECT_CALL(r, render_text(AllOf(match_left_align, match_fg(c2), match_bg(bar_fg)), string{"123"})).Times(1);
    EXPECT_CALL(r, change_alignment(match_center_align)).Times(1);
    EXPECT_CALL(r, render_text(match_center_align, string{"baz"})).Times(1);
    EXPECT_CALL(r, change_alignment(match_right_align)).Times(1);
    EXPECT_CALL(r, render_text(AllOf(match_right_align, match_font(123)), string{"def"})).Times(1);
    EXPECT_CALL(r, render_text(AllOf(match_right_align, match_fg(bar_fg), match_bg(bar_bg)), string{"ghi"})).Times(1);
  }

  m_dispatch->parse(settings, r,
      "%{l}%{O10}%{F#ff0000}abc%{F-}foo%{l}%{B#00ff00}bar%{R}123%{c}baz%{r}%{T123}def%{PR}"
      "ghi");
}

TEST_F(DispatchTest, formattingAttributes) {
  bar_settings settings;
  rgba bar_ol = settings.overline.color;
  rgba bar_ul = settings.underline.color;

  rgba c1{"#0000ff"};
  rgba c2{"#f0f0f0"};

  {
    InSequence seq;
    EXPECT_CALL(
        r, render_text(AllOf(match_ul(c1), match_ol(c2), match_overline(true), match_underline(true)), string{"123"}))
        .Times(1);
    EXPECT_CALL(
        r, render_text(AllOf(match_ul(c1), match_ol(c2), match_overline(false), match_underline(false)), string{"456"}))
        .Times(1);
    EXPECT_CALL(
        r, render_text(AllOf(match_ul(c1), match_ol(c2), match_overline(true), match_underline(true)), string{"789"}))
        .Times(1);
    EXPECT_CALL(r, render_text(AllOf(match_ul(bar_ul), match_ol(bar_ol), match_overline(false), match_underline(false)),
                       string{"0"}))
        .Times(1);
  }

  m_dispatch->parse(settings, r, "%{l}%{u#0000ff o#f0f0f0 +o +u}123%{-u -o}456%{!u !o}789%{PR}0");
}

TEST_F(DispatchTest, unclosedActions) {
  { InSequence seq; }

  bar_settings settings;
  EXPECT_THROW(m_dispatch->parse(settings, r, "%{l}%{A1:cmd:}foo"), runtime_error);
}

TEST_F(DispatchTest, actions) {
  bar_settings settings;
  m_dispatch->parse(settings, r, "%{l}foo%{A1:cmd:}bar%{A}");

  const auto& actions = m_action_ctxt->get_blocks();

  ASSERT_EQ(1, actions.size());

  const auto& blk = actions[0];

  EXPECT_EQ(3, blk.start_x);
  EXPECT_EQ(6, blk.end_x);
  EXPECT_EQ(alignment::LEFT, blk.align);
  EXPECT_EQ(mousebtn::LEFT, blk.button);
  EXPECT_EQ("cmd", blk.cmd);
}

TEST_F(DispatchTest, minwidthMovesActions) {
  bar_settings settings;
  // a, then 10 px holding "bar" at the right (7 px of padding before it), then z
  m_dispatch->parse(settings, r, "%{l}a%{W10px:r}%{A1:cmd:}bar%{A}%{W-}%{A1:z:}z%{A}");

  const auto& actions = m_action_ctxt->get_blocks();
  ASSERT_EQ(2, actions.size());
  EXPECT_EQ(8, actions[0].start_x);
  EXPECT_EQ(11, actions[0].end_x);
  EXPECT_EQ(11, actions[1].start_x);
  EXPECT_EQ(12, actions[1].end_x);
}

TEST_F(DispatchTest, minwidthLeftMovesNothing) {
  bar_settings settings;
  m_dispatch->parse(settings, r, "%{l}%{W10px}%{A1:cmd:}bar%{A}%{W-}%{A1:z:}z%{A}");

  const auto& actions = m_action_ctxt->get_blocks();
  ASSERT_EQ(2, actions.size());
  EXPECT_EQ(0, actions[0].start_x);
  EXPECT_EQ(3, actions[0].end_x);
  EXPECT_EQ(10, actions[1].start_x);
}

TEST_F(DispatchTest, minwidthEndOfAnOlderAction) {
  bar_settings settings;
  // the action opens before the region and closes inside it: its end moves with b
  m_dispatch->parse(settings, r, "%{l}%{A1:cmd:}a%{W10px:r}b%{A}%{W-}");

  const auto& actions = m_action_ctxt->get_blocks();
  ASSERT_EQ(1, actions.size());
  EXPECT_EQ(0, actions[0].start_x);
  EXPECT_EQ(11, actions[0].end_x);
}

TEST_F(DispatchTest, minwidthCalls) {
  bar_settings settings;
  {
    InSequence seq;
    EXPECT_CALL(r, begin_minwidth(match_left_align)).Times(1);
    EXPECT_CALL(r, end_minwidth(_, extent_val{extent_type::POINT, 12}, 'c')).Times(1);
    EXPECT_CALL(r, begin_minwidth(_)).Times(1);
    // left open: closed at the end of the text
    EXPECT_CALL(r, end_minwidth(_, extent_val{extent_type::PIXEL, 5}, 'l')).Times(1);
  }
  m_dispatch->parse(settings, r, "%{l}%{W12pt:c}x%{W-}%{W-}%{W5}y");
}

TEST_F(DispatchTest, minwidthDroppedOnAlignmentChange) {
  bar_settings settings;
  EXPECT_CALL(r, begin_minwidth(_)).Times(1);
  EXPECT_CALL(r, end_minwidth(_, _, _)).Times(0);
  m_dispatch->parse(settings, r, "%{l}%{W12}x%{r}y%{W-}");
}

TEST_F(DispatchTest, shrinkFits) {
  bar_settings settings;
  ShrinkRenderer s{*m_action_ctxt, 5};
  m_dispatch->parse(settings, s, "%{l}a%{S}bcd%{S-}e");
  EXPECT_EQ("abcde", s.text);
  EXPECT_EQ(0, s.restarts);
}

TEST_F(DispatchTest, shrinkCuts) {
  bar_settings settings;
  ShrinkRenderer s{*m_action_ctxt, 6};
  m_dispatch->parse(settings, s, "%{l}ab%{S}cde%{F#f00}fgh%{F-}%{S-}ij%{c}center");
  EXPECT_EQ("abc~ij", s.text);
  EXPECT_EQ(1, s.restarts);
  // the next text is measured afresh
  s.restart();
  m_dispatch->parse(settings, s, "%{l}ab%{S}cd%{S-}ij");
  EXPECT_EQ("abcdij", s.text);
}

TEST_F(DispatchTest, shrinkNothingToCut) {
  bar_settings settings;
  ShrinkRenderer s{*m_action_ctxt, 3};
  m_dispatch->parse(settings, s, "%{l}abcdef%{r}%{S}right%{S-}");
  EXPECT_EQ("abcdef", s.text);
  EXPECT_EQ(0, s.restarts);
}

TEST_F(DispatchTest, shrinkToNothing) {
  bar_settings settings;
  ShrinkRenderer s{*m_action_ctxt, 3};
  m_dispatch->parse(settings, s, "%{l}abcd%{S}ef%{S-}gh");
  EXPECT_EQ("abcdgh", s.text);
}

TEST_F(DispatchTest, shrinkKeepsAPoint) {
  bar_settings settings;
  ShrinkRenderer s{*m_action_ctxt, 8};
  m_dispatch->parse(settings, s, "%{l}%{S}abcdefghij%{S+}kl%{S-}xy");
  EXPECT_EQ("~hijklxy", s.text);
}

TEST_F(DispatchTest, shrinkSharedOut) {
  bar_settings settings;
  ShrinkRenderer s{*m_action_ctxt, 9};
  // 6 px too wide: the one twice as wide loses 4, the other 2
  m_dispatch->parse(settings, s, "%{l}%{S}abcdefgh%{S-}-%{S}ijkl%{S-}--");
  EXPECT_EQ("abc~-i~--", s.text);
}

TEST_F(DispatchTest, shrinkNestedAndMismatched) {
  bar_settings settings;
  ShrinkRenderer s{*m_action_ctxt, 6};
  m_dispatch->parse(settings, s, "%{l}%{S-}a%{S}bc%{S}defg%{S-}%{S-}%{W-}h");
  EXPECT_EQ("abcd~h", s.text);
  // a minimum width region around it closes it; left open, it ends with the block
  ShrinkRenderer u{*m_action_ctxt, 6};
  m_dispatch->parse(settings, u, "%{l}%{W1px}a%{S}bcdefg%{W-}h%{S-}%{c}c");
  EXPECT_EQ("abcd~h", u.text);
  EXPECT_TRUE(u.minwidth_start.empty());
}

TEST_F(DispatchTest, shrinkMovesActions) {
  bar_settings settings;
  ShrinkRenderer s{*m_action_ctxt, 8};
  m_dispatch->parse(settings, s, "%{l}%{A1:all:}ab%{S}cdefghij%{S-}k%{A}%{A1:next:}l%{A}");
  EXPECT_EQ("abcde~kl", s.text);

  const auto& actions = m_action_ctxt->get_blocks();
  ASSERT_EQ(2, actions.size());
  EXPECT_EQ(0, actions[0].start_x);
  EXPECT_EQ(7, actions[0].end_x);
  EXPECT_EQ(7, actions[1].start_x);
  EXPECT_EQ(8, actions[1].end_x);
}

TEST_F(DispatchTest, shrinkCutsWholeCharacters) {
  bar_settings settings;
  ShrinkRenderer s{*m_action_ctxt, 6};
  // two bytes each, so two of the fake renderer's pixels
  m_dispatch->parse(settings, s, "%{l}%{S}\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9%{S-}");
  EXPECT_EQ("\xc3\xa9\xc3\xa9~", s.text);
}

TEST_F(DispatchTest, actionOffsetStart) {
  bar_settings settings;
  m_dispatch->parse(settings, r, "%{l}a%{A1:cmd:}%{O-1}bar%{A}");

  const auto& actions = m_action_ctxt->get_blocks();

  ASSERT_EQ(1, actions.size());

  const auto& blk = actions[0];

  EXPECT_EQ(0, blk.start_x);
  EXPECT_EQ(3, blk.end_x);
  EXPECT_EQ(alignment::LEFT, blk.align);
  EXPECT_EQ(mousebtn::LEFT, blk.button);
  EXPECT_EQ("cmd", blk.cmd);
}

TEST_F(DispatchTest, actionOffsetEnd) {
  bar_settings settings;
  m_dispatch->parse(settings, r, "%{l}a%{A1:cmd:}bar%{O-3}%{A}");

  const auto& actions = m_action_ctxt->get_blocks();

  ASSERT_EQ(1, actions.size());

  const auto& blk = actions[0];

  EXPECT_EQ(1, blk.start_x);
  EXPECT_EQ(4, blk.end_x);
  EXPECT_EQ(alignment::LEFT, blk.align);
  EXPECT_EQ(mousebtn::LEFT, blk.button);
  EXPECT_EQ("cmd", blk.cmd);
}

TEST_F(DispatchTest, actionOffsetBefore) {
  bar_settings settings;
  m_dispatch->parse(settings, r, "%{l}%{O100 O-100}a%{A1:cmd:}bar%{O-3}%{A}");

  const auto& actions = m_action_ctxt->get_blocks();

  ASSERT_EQ(1, actions.size());

  const auto& blk = actions[0];

  EXPECT_EQ(1, blk.start_x);
  EXPECT_EQ(4, blk.end_x);
  EXPECT_EQ(alignment::LEFT, blk.align);
  EXPECT_EQ(mousebtn::LEFT, blk.button);
  EXPECT_EQ("cmd", blk.cmd);
}
