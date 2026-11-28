#include "modules/fs.hpp"

#include <fstream>

#include "common/test.hpp"

using namespace polybar;
using modules::mountinfo_entry;
using modules::parse_mountinfo_line;

namespace {
  void expect_entry(const string& line, const string& mountpoint, const string& type, const string& fsname) {
    auto entry = parse_mountinfo_line(line);
    ASSERT_TRUE(entry.has_value()) << line;
    EXPECT_EQ(mountpoint, entry->mountpoint) << line;
    EXPECT_EQ(type, entry->type) << line;
    EXPECT_EQ(fsname, entry->fsname) << line;
  }
} // namespace

TEST(ParseMountinfo, oneOptionalField) {
  expect_entry("26 1 259:2 / / rw,relatime shared:1 - ext4 /dev/nvme0n1p2 rw", "/", "ext4", "/dev/nvme0n1p2");
}

TEST(ParseMountinfo, noOptionalFields) {
  // private mounts have none; fixed columns would have read "-" and "tmpfs" here
  expect_entry("40 26 0:35 / /tmp rw,nosuid - tmpfs tmpfs rw,size=8G", "/tmp", "tmpfs", "tmpfs");
}

TEST(ParseMountinfo, twoOptionalFields) {
  expect_entry("612 26 259:2 /var/lib /mnt/bind rw shared:300 master:1 - ext4 /dev/nvme0n1p2 rw", "/mnt/bind",
      "ext4", "/dev/nvme0n1p2");
}

TEST(ParseMountinfo, spaceInMountpoint) {
  // upstream #3214
  expect_entry("90 26 8:17 / /mnt/my\\040disk rw shared:50 - ext4 /dev/sdb1 rw", "/mnt/my disk", "ext4", "/dev/sdb1");
}

TEST(ParseMountinfo, otherEscapes) {
  expect_entry("91 26 8:18 / /mnt/a\\011b\\012c\\134d rw - vfat /dev/my\\040stick rw", "/mnt/a\tb\nc\\d", "vfat",
      "/dev/my stick");
}

TEST(ParseMountinfo, malformedEscapesKeptLiterally) {
  // not three octal digits, out of range, or cut off at the end of the field
  expect_entry("92 26 8:19 / /mnt/\\x41\\9a\\400\\04 rw - ext4 /dev/sdc1 rw", "/mnt/\\x41\\9a\\400\\04", "ext4",
      "/dev/sdc1");
}

TEST(ParseMountinfo, malformedLines) {
  EXPECT_FALSE(parse_mountinfo_line(""));
  EXPECT_FALSE(parse_mountinfo_line("26 1 259:2 / /"));
  // no separator
  EXPECT_FALSE(parse_mountinfo_line("26 1 259:2 / / rw,relatime shared:1 ext4 /dev/nvme0n1p2 rw"));
  // separator without type and source after it
  EXPECT_FALSE(parse_mountinfo_line("26 1 259:2 / / rw shared:1 - ext4"));
}

TEST(ParseMountinfo, dashMountpointIsNotTheSeparator) {
  expect_entry("93 26 8:20 / - rw - ext4 /dev/sdd1 rw", "-", "ext4", "/dev/sdd1");
}

TEST(ParseMountinfo, thisSystem) {
  // every line the running kernel writes parses
  std::ifstream mountinfo("/proc/self/mountinfo");
  string line;
  size_t n = 0;
  while (std::getline(mountinfo, line)) {
    EXPECT_TRUE(parse_mountinfo_line(line).has_value()) << line;
    ++n;
  }
  EXPECT_GT(n, 0u);
}
