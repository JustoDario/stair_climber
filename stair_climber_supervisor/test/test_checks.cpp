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

TEST(Mode, RequirementsFromCallejaArgs)
{
  // calleja start (all), start sensors:=false, start camera:=false
  auto r = requirements_from_args("");
  EXPECT_TRUE(r.sonar && r.servos && r.locomotion && r.camera);
  r = requirements_from_args("sensors:=false");
  EXPECT_FALSE(r.sonar || r.camera);
  EXPECT_TRUE(r.servos && r.locomotion);
  r = requirements_from_args("camera:=false dry_run:=true");
  EXPECT_TRUE(r.sonar && r.locomotion);
  EXPECT_FALSE(r.camera);
  // calleja tune / climb / calib: no locomotion (FTG replaced) and no sensors
  EXPECT_EQ(robot_mode("gait_tuning:=true sensors:=false"), "tune");
  EXPECT_EQ(robot_mode("climb_tuning:=true sensors:=false"), "climb");
  const std::string calib = "pulse_mode:=true controller:=legs_position_controller locomotion:=false sensors:=false";
  EXPECT_EQ(robot_mode(calib), "calib");
  r = requirements_from_args(calib);
  EXPECT_TRUE(r.servos);
  EXPECT_FALSE(r.sonar || r.camera || r.locomotion);
  EXPECT_FALSE(requirements_from_args("gait_tuning:=true sensors:=false").locomotion);
  // An arg is matched whole: camera:=falsey is not camera:=false
  EXPECT_TRUE(requirements_from_args("camera:=falsey").camera);
}
