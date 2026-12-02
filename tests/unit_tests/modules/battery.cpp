#include "modules/battery.hpp"

#include <climits>
#include <limits>

#include "common/test.hpp"

using namespace polybar;
using namespace modules::battery_util;

TEST(BatteryParse, values) {
  EXPECT_EQ(27920000, parse_sysfs_value("27920000\n"));
  EXPECT_EQ(-1520000, parse_sysfs_value("-1520000\n"));
  EXPECT_EQ(0, parse_sysfs_value("0"));
  EXPECT_EQ(42, parse_sysfs_value("  42 \n"));
}

TEST(BatteryParse, rejectsGarbage) {
  // an empty read happens while a battery is being removed
  EXPECT_FALSE(parse_sysfs_value(""));
  EXPECT_FALSE(parse_sysfs_value("\n"));
  EXPECT_FALSE(parse_sysfs_value("abc"));
  EXPECT_FALSE(parse_sysfs_value("12abc"));
  EXPECT_FALSE(parse_sysfs_value("99999999999999999999999"));
}

TEST(BatteryRemaining, discharging) {
  // 30 Wh left at 10 W: 3 h
  EXPECT_EQ(3UL * 3600, seconds_remaining(30000000, 50000000, 10000000, false));
}

TEST(BatteryRemaining, negativeRateWhileDischarging) {
  // upstream #3219: drivers that report discharge current as negative
  EXPECT_EQ(3UL * 3600, seconds_remaining(3000000, 5000000, -1000000, false));
}

TEST(BatteryRemaining, charging) {
  // 20 Wh to go at 40 W: 30 min
  EXPECT_EQ(30UL * 60, seconds_remaining(30000000, 50000000, 40000000, true));
}

TEST(BatteryRemaining, chargeAboveFullIsNothingLeft) {
  // charge_now can exceed charge_full near the end of charging; this used to wrap
  EXPECT_EQ(0UL, seconds_remaining(5100000, 5000000, 200000, true));
}

TEST(BatteryRemaining, zeroRateOrEmpty) {
  EXPECT_EQ(0UL, seconds_remaining(27920000, 27930000, 0, false));
  EXPECT_EQ(0UL, seconds_remaining(0, 50000000, 1000000, false));
}

TEST(BatteryRemaining, extremeRateDoesNotOverflow) {
  EXPECT_EQ(0UL, seconds_remaining(5000000, 6000000, LLONG_MIN, false));
  EXPECT_EQ(std::numeric_limits<unsigned long>::max(), seconds_remaining(LLONG_MAX, 0, 1, false));
}

TEST(BatteryConsumption, fromCurrent) {
  // 1.5 A at 11.4 V
  EXPECT_DOUBLE_EQ(17.1, consumption_watts(1500000, 11400000, true));
  EXPECT_DOUBLE_EQ(17.1, consumption_watts(-1500000, 11400000, true));
}

TEST(BatteryConsumption, fromPower) {
  EXPECT_DOUBLE_EQ(8.25, consumption_watts(8250000, 0, false));
  EXPECT_DOUBLE_EQ(8.25, consumption_watts(-8250000, 0, false));
}

TEST(BatteryConsumption, format) {
  EXPECT_EQ("17.10", format_watts(17.1));
  EXPECT_EQ("0.00", format_watts(0));
  // the old 16-byte buffer padded a long value with NUL bytes
  string big = format_watts(1e20);
  EXPECT_EQ(string::npos, big.find('\0'));
  EXPECT_EQ("100000000000000000000.00", big);
}

TEST(BatteryStatus, parse) {
  EXPECT_EQ(status::CHARGING, parse_status("Charging\n"));
  EXPECT_EQ(status::DISCHARGING, parse_status("Discharging\n"));
  EXPECT_EQ(status::NOT_CHARGING, parse_status("Not charging\n"));
  EXPECT_EQ(status::FULL, parse_status("Full"));
  EXPECT_EQ(status::UNKNOWN, parse_status("Unknown\n"));
  EXPECT_EQ(status::UNKNOWN, parse_status(""));
  // not a prefix match: "Charging" used to match anything starting with it
  EXPECT_EQ(status::UNKNOWN, parse_status("Chargingx"));
}

namespace {
  using st = modules::battery_module::state;
  st state(status s, int charge, std::optional<long long> rate = std::nullopt) {
    return battery_state(s, charge, 99, 10, rate);
  }
}  // namespace

TEST(BatteryState, byStatus) {
  EXPECT_EQ(st::CHARGING, state(status::CHARGING, 50, 1500000));
  EXPECT_EQ(st::DISCHARGING, state(status::DISCHARGING, 50, 1500000));
  EXPECT_EQ(st::LOW, state(status::DISCHARGING, 10));
  EXPECT_EQ(st::DISCHARGING, state(status::UNKNOWN, 50));
}

TEST(BatteryState, fullAt) {
  EXPECT_EQ(st::FULL, state(status::CHARGING, 99, 1500000));
  EXPECT_EQ(st::FULL, state(status::DISCHARGING, 100, 1500000));
}

TEST(BatteryState, pluggedInNotCharging) {
  // a charge threshold: plugged in, holding below full-at
  EXPECT_EQ(st::FULL, state(status::NOT_CHARGING, 80, 0));
  // still FULL near the low mark: it is on the adapter, not draining
  EXPECT_EQ(st::FULL, state(status::NOT_CHARGING, 5));
  // reported full below full-at
  EXPECT_EQ(st::FULL, state(status::FULL, 97));
}

TEST(BatteryState, chargingAtZeroRate) {
  // upstream #3157: some drivers keep reporting Charging at a threshold
  EXPECT_EQ(st::FULL, state(status::CHARGING, 80, 0));
  // no rate file or an unreadable one: trust the status
  EXPECT_EQ(st::CHARGING, state(status::CHARGING, 80, std::nullopt));
  // a zero rate while discharging is not full (the PR's version said so)
  EXPECT_EQ(st::DISCHARGING, state(status::DISCHARGING, 80, 0));
}
