#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "stair_climber_supervisor/checks.hpp"

using namespace stair_climber_supervisor;  // NOLINT

TEST(Freshness, Levels)
{
  EXPECT_EQ(freshness("sonar", "/front_distance", false, 1e9, 0.5, false).level, kOk);
  EXPECT_EQ(freshness("sonar", "/front_distance", true, 0.1, 0.5, false).level, kOk);
  EXPECT_EQ(freshness("sonar", "/front_distance", true, 1e9, 0.5, true).level, kStale);
  const Item never = freshness("sonar", "/front_distance", true, 1e9, 0.5, false);
  EXPECT_EQ(never.level, kError);
  EXPECT_EQ(never.message, "nunca ha llegado /front_distance");
  const Item lost = freshness("sonar", "/front_distance", true, 3.21, 0.5, false);
  EXPECT_EQ(lost.message, "sin /front_distance desde hace 3.2 s");
}

TEST(Summary, Line)
{
  std::vector<Item> items = {{"sonar", kOk, "OK", {}}, {"wifi", kOk, "OK", {}}};
  EXPECT_EQ(summary(items), "OK");
  EXPECT_EQ(worst(items), kOk);
  items[0] = {"sonar", kError, "sin datos", {}};
  items[1] = {"wifi", kWarn, "sin Wi-Fi", {}};
  items.push_back({"servos", kStale, "esperando", {}});
  EXPECT_EQ(summary(items), "ARRANCANDO: servos | ERROR: sonar (sin datos) | AVISO: wifi (sin Wi-Fi)");
  EXPECT_EQ(worst(items), kError);
}

TEST(Parsers, ProcFiles)
{
  EXPECT_EQ(mem_available_kb("MemTotal:  944000 kB\nMemFree:   10000 kB\nMemAvailable:   123456 kB\n").value(), 123456);
  EXPECT_FALSE(mem_available_kb("nothing").has_value());
  EXPECT_NEAR(load1("0.52 0.40 0.30 1/200 1234\n").value(), 0.52, 1e-9);
  const std::string wireless =
    "Inter-| sta-|   Quality        |   Discarded packets               | Missed | WE\n"
    " face | tus | link level noise |  nwid  crypt   frag  retry   misc | beacon | 22\n"
    " wlan0: 0000   54.  -56.  -256        0      0      0      0      0        0\n";
  EXPECT_NEAR(wifi_signal_dbm(wireless, "wlan0").value(), -56.0, 1e-9);
  EXPECT_FALSE(wifi_signal_dbm(wireless, "wlan1").has_value());
}

TEST(Nodes, Ignored)
{
  const std::vector<std::string> p = {"spawner", "_ros2cli", "launch_ros"};
  EXPECT_TRUE(ignored_node("/spawner_legs_controller", p));
  EXPECT_TRUE(ignored_node("/_ros2cli_12345", p));
  EXPECT_FALSE(ignored_node("/hc_sr04", p));
  EXPECT_FALSE(ignored_node("/stairclimber_vision", p));
}
