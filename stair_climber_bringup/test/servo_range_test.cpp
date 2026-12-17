// Tests of the servo post-calibration maths (include/stair_climber_bringup/servo_range.hpp).

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "stair_climber_bringup/servo_range.hpp"

namespace scb = stair_climber_bringup;
namespace fs = std::filesystem;

// A "real" servo: a line and two mechanical stops, as fake_servo_robot.
struct Truth
{
  double pa, aa, pb, ab, lo, hi;
  double angle(double p) const {return std::clamp(aa + (p - pa) * (ab - aa) / (pb - pa), lo, hi);}
  double pulse(double q) const {return pa + (q - aa) * (pb - pa) / (ab - aa);}
};

// Perfect user: lowers/raises the pulse until the stop, then matches the twin exactly.
static scb::ServoRange calibrate(const Truth & t)
{
  scb::ServoRange r;
  const double p1 = t.pulse(t.lo), p2 = t.pulse(t.hi);
  r.pulse_a = std::min(p1, p2);
  r.pulse_b = std::max(p1, p2);
  r.angle_a = t.angle(r.pulse_a);
  r.angle_b = t.angle(r.pulse_b);
  r.center = t.angle(1500.0);
  r.calibrated = true;
  return r;
}

TEST(ServoRange, RecoversTheRealLine)
{
  const Truth t{458.2, 0.0, 2338.2, M_PI, 0.0524, 2.0210};  // slower than 180 deg / 2000 us
  const auto r = calibrate(t);
  ASSERT_TRUE(r.valid());
  EXPECT_NEAR(r.lower(), t.lo, 1e-9);
  EXPECT_NEAR(r.upper(), t.hi, 1e-9);
  for (double q = t.lo; q <= t.hi; q += 0.1) {
    EXPECT_NEAR(t.angle(r.pulse(q)), q, 1e-9) << q;   // commanding q puts the real joint at q
  }
  EXPECT_NEAR(r.center_error(), 0.0, 1e-9);
}

TEST(ServoRange, InvertedServo)
{
  const Truth t{2525.7, 0.0, 465.7, M_PI, 0.8718, 3.0369};  // more pulse = smaller angle
  const auto r = calibrate(t);
  EXPECT_GT(r.angle_a, r.angle_b);
  for (double q = t.lo; q <= t.hi; q += 0.1) {EXPECT_NEAR(t.angle(r.pulse(q)), q, 1e-9);}
  EXPECT_NEAR(r.pulse(t.lo - 0.5), r.pulse(t.lo), 1e-9);  // clamped to the measured ends
  EXPECT_NEAR(r.pulse(t.hi + 0.5), r.pulse(t.hi), 1e-9);
}

TEST(ServoRange, TrimShiftsTheCommand)
{
  const Truth t{500.0, 0.0, 2500.0, M_PI, 0.1, 3.0};
  auto r = calibrate(t);
  r.trim = 0.05;
  EXPECT_NEAR(t.angle(r.pulse(1.0)), 1.05, 1e-9);  // the servo moves as if the command were q + trim
  EXPECT_NEAR(r.lower(), 0.05, 1e-9);
  EXPECT_NEAR(r.angle(r.pulse(1.2)), 1.2, 1e-9);
}

TEST(ServoRange, NonLinearServoShowsUpInTheCenterCheck)
{
  const Truth t{500.0, 0.0, 2500.0, M_PI, 0.1, 3.0};
  auto r = calibrate(t);
  r.center = t.angle(1500.0) + 0.05;  // the twin had to be moved 0.05 rad at 1500 us
  EXPECT_NEAR(r.center_error(), -0.05, 1e-9);
}

TEST(MountMap, InverseAndInverted)
{
  for (bool inv : {false, true}) {
    scb::MountMap m{500, 2500, M_PI, -0.1, inv};
    for (double q = 0.2; q < 2.8; q += 0.3) {EXPECT_NEAR(m.angle(m.pulse(q)), q, 1e-9);}
  }
}

TEST(ServoRange, Ramp)
{
  EXPECT_DOUBLE_EQ(scb::ramp(1500, 1000, 200, 0.05), 1490);
  EXPECT_DOUBLE_EQ(scb::ramp(1500, 1505, 200, 0.05), 1505);
}

TEST(ServoRangeFile, SaveKeepsTheHeaderAndFollowsSymlinks)
{
  const fs::path dir = fs::temp_directory_path() / "servo_range_test";
  fs::remove_all(dir);
  fs::create_directories(dir / "src");
  const fs::path real = dir / "src" / "servo_ranges.yaml", link = dir / "link.yaml";
  std::ofstream(real) << "# header line\n# second\ncalibration_date: ''\njoints:\n"
    "  a: {calibrated: false, pulse_a_us: 0, angle_a_rad: 0.0, pulse_b_us: 0, angle_b_rad: 0.0, center_rad: 0.0, "
    "trim_rad: 0.0}\n";
  fs::create_symlink(real, link);
  std::map<std::string, scb::ServoRange> m;
  m["a"] = {true, 640, 0.05, 2410, 2.25, 1.2, 0.01};
  scb::save_servo_ranges(link.string(), {"a"}, m, "2026-12-17 12:00");
  EXPECT_TRUE(fs::is_symlink(link));
  const auto back = scb::load_servo_ranges(link.string());
  EXPECT_TRUE(back.at("a").calibrated);
  EXPECT_NEAR(back.at("a").angle_b, 2.25, 1e-4);
  EXPECT_NEAR(back.at("a").trim, 0.01, 1e-4);
  std::ifstream in(real);
  std::string first;
  std::getline(in, first);
  EXPECT_EQ(first, "# header line");
  fs::remove_all(dir);
}
