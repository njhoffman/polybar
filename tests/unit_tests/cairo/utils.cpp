#include "cairo/utils.hpp"

#include "common/test.hpp"

using namespace polybar;
using namespace cairo;

using order = vector<size_t>;

TEST(FontOrder, defaultFontKeepsConfigOrder) {
  EXPECT_EQ(order({0, 1, 2, 3}), utils::font_order(4, 0));
}

TEST(FontOrder, preferredFirstThenConfigOrder) {
  // %{T3} is font-2: tried first, then font-0, font-1, font-3, ...
  EXPECT_EQ(order({2, 0, 1, 3, 4}), utils::font_order(5, 3));
  // font-0 stays ahead of every later font (the swap put it in font-12's place)
  EXPECT_EQ(order({12, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 13}), utils::font_order(14, 13));
}

TEST(FontOrder, firstAndLastIndex) {
  EXPECT_EQ(order({0, 1, 2}), utils::font_order(3, 1));
  EXPECT_EQ(order({2, 0, 1}), utils::font_order(3, 3));
}

TEST(FontOrder, outOfRangeIsConfigOrder) {
  EXPECT_EQ(order({0, 1, 2}), utils::font_order(3, 4));
  EXPECT_EQ(order({0, 1, 2}), utils::font_order(3, 20));
  EXPECT_EQ(order({0, 1, 2}), utils::font_order(3, -1));
}

TEST(FontOrder, noFonts) {
  EXPECT_EQ(order{}, utils::font_order(0, 0));
  EXPECT_EQ(order{}, utils::font_order(0, 2));
}

TEST(FontWarnings, unmatchedOncePerCodepoint) {
  utils::font_warnings w;
  EXPECT_TRUE(w.unmatched(0x27ab));
  EXPECT_FALSE(w.unmatched(0x27ab));
  EXPECT_FALSE(w.unmatched(0x27ab));
  EXPECT_TRUE(w.unmatched(0x2581));
}

TEST(FontWarnings, fallbackOncePerFontAndCodepoint) {
  utils::font_warnings w;
  EXPECT_TRUE(w.fallback(13, 0x2581));
  EXPECT_FALSE(w.fallback(13, 0x2581));
  // Same character asked for in another font, another character in the same font
  EXPECT_TRUE(w.fallback(12, 0x2581));
  EXPECT_TRUE(w.fallback(13, 0x2582));
}

TEST(FontWarnings, missingFontOncePerIndex) {
  utils::font_warnings w;
  EXPECT_TRUE(w.missing_font(20));
  EXPECT_FALSE(w.missing_font(20));
  EXPECT_TRUE(w.missing_font(15));
}

TEST(FontWarnings, kindsAreIndependent) {
  utils::font_warnings w;
  EXPECT_TRUE(w.unmatched(20));
  EXPECT_TRUE(w.missing_font(20));
  EXPECT_TRUE(w.fallback(20, 20));
}

namespace {
  string bad_bytes(const string& text) {
    string_util::unicode_charlist chars;
    (void)string_util::utf8_to_ucs4(text, chars);
    return utils::invalid_utf8_bytes(text, chars);
  }
}  // namespace

TEST(InvalidUtf8Bytes, validTextHasNone) {
  EXPECT_EQ("", bad_bytes("plain"));
  EXPECT_EQ("", bad_bytes("caf\xc3\xa9 \xe2\x96\x81"));
  EXPECT_EQ("", bad_bytes(""));
}

TEST(InvalidUtf8Bytes, strayBytes) {
  // Latin-1 e-acute, and a byte that never starts UTF-8
  EXPECT_EQ("e9", bad_bytes("caf\xe9"));
  EXPECT_EQ("ff", bad_bytes("a\xff" "b\xff"));
  // each byte once, ascending
  EXPECT_EQ("e9 ff", bad_bytes("\xff" "x\xe9" "y\xff"));
}

TEST(InvalidUtf8Bytes, truncatedSequence) {
  // a three-byte lead with one continuation byte, then ASCII
  EXPECT_EQ("82 e2", bad_bytes("\xe2\x82" "a"));
}

TEST(FontWarnings, invalidUtf8OncePerByteSet) {
  utils::font_warnings w;
  EXPECT_TRUE(w.invalid_utf8("e9"));
  EXPECT_FALSE(w.invalid_utf8("e9"));
  EXPECT_TRUE(w.invalid_utf8("e9 ff"));
}
