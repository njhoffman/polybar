#include "x11/extensions/randr.hpp"

#include "components/types.hpp"

#include "common/test.hpp"

using namespace polybar;
using randr_util::shows_current_desktop;

namespace {
  randr_output monitor(short int x, short int y, unsigned short int w, unsigned short int h) {
    randr_output m;
    m.x = x;
    m.y = y;
    m.w = w;
    m.h = h;
    return m;
  }

  position at(int x, int y) {
    position p;
    p.x = x;
    p.y = y;
    return p;
  }
}  // namespace

TEST(ShowsCurrentDesktop, viewportOnTheMonitor) {
  // i3: one viewport per workspace, the origin of the output showing it
  auto left = monitor(0, 0, 1920, 1080);
  auto right = monitor(1920, 0, 2560, 1440);
  std::vector<position> viewports{at(0, 0), at(1920, 0), at(1920, 0)};
  EXPECT_TRUE(shows_current_desktop(left, viewports, 0));
  EXPECT_FALSE(shows_current_desktop(right, viewports, 0));
  EXPECT_FALSE(shows_current_desktop(left, viewports, 2));
  EXPECT_TRUE(shows_current_desktop(right, viewports, 2));
}

TEST(ShowsCurrentDesktop, noDataMeansActive) {
  // a WM without viewports, or fewer than desktops: every bar stays active
  auto m = monitor(1920, 0, 1920, 1080);
  EXPECT_TRUE(shows_current_desktop(m, {}, 0));
  EXPECT_TRUE(shows_current_desktop(m, {at(0, 0)}, 3));
}
