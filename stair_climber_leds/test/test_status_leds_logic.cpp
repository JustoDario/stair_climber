#include <gtest/gtest.h>

#include <string>

#include "stair_climber_leds/status_leds_logic.hpp"

using namespace stair_climber_leds;  // NOLINT

namespace
{
// Everything required and OK, idle, no network.
StatusInputs all_ok()
{
  StatusInputs in;
  in.t = 100.0;
  in.startup = false;
  in.sonar_ok = in.servos_ok = in.locomotion_ok = in.camera_ok = in.vision_ok = true;
  return in;
}
}  // namespace

TEST(Patterns, Timing)
{
  EXPECT_TRUE(pattern_on({Pattern::kOn}, 3.3));
  EXPECT_FALSE(pattern_on({Pattern::kOff}, 3.3));
  EXPECT_TRUE(pattern_on({Pattern::kSlow}, 2.2));
  EXPECT_FALSE(pattern_on({Pattern::kSlow}, 2.7));
  EXPECT_FALSE(pattern_on({Pattern::kAlt}, 2.2));
  EXPECT_TRUE(pattern_on({Pattern::kAlt}, 2.7));
  EXPECT_TRUE(pattern_on({Pattern::kFast}, 0.05));
  EXPECT_FALSE(pattern_on({Pattern::kFast}, 0.2));
}

TEST(Patterns, CodeCountsBlinks)
{
  // Count rising edges in one period of a code of 3: 3 * 0.5 + 1.5 = 3 s.
  for (int n = 1; n <= 7; ++n) {
    const Led led{Pattern::kCode, n};
    const double period = n * 0.5 + 1.5;
    int edges = 0;
    bool prev = false;
    for (double t = 0.0; t < period; t += 0.01) {
      const bool on = pattern_on(led, t);
      if (on && !prev) {++edges;}
      prev = on;
    }
    EXPECT_EQ(edges, n) << "code " << n;
  }
}

TEST(Patterns, WarningFlashes)
{
  int edges = 0;
  bool prev = false;
  for (double t = 0.0; t < 2.0; t += 0.01) {
    const bool on = warning_on(2, t);
    if (on && !prev) {++edges;}
    prev = on;
  }
  EXPECT_EQ(edges, 2);
  EXPECT_FALSE(warning_on(0, 0.05));
}

TEST(Parsing, ManagerMessages)
{
  EXPECT_EQ(state_name("CLIMB: riser at 0.04 m: emote climb_178"), "CLIMB");
  EXPECT_EQ(state_name("DONE"), "DONE");
  EXPECT_EQ(first_number("3 steps climbed"), 3);
  EXPECT_EQ(first_number("no riser in front after 2 steps: top reached"), 2);
  EXPECT_EQ(first_number("nothing"), 0);
  EXPECT_EQ(failed_code("FAILED: could not back off from the obstacle"), 1);
  EXPECT_EQ(failed_code("FAILED: something 0.20 m away on the right side: cannot go around"), 2);
  EXPECT_EQ(failed_code("FAILED: still in front of the obstacle after 3 sidesteps"), 3);
  EXPECT_EQ(failed_code("FAILED: riser not reached"), 4);
  EXPECT_EQ(failed_code("FAILED: emote climb_178 rejected"), 5);
  EXPECT_EQ(failed_code("FAILED: could not move onto the tread"), 6);
  EXPECT_EQ(failed_code("FAILED: something new"), 7);
}

TEST(Decide, StartupThenErrorCode)
{
  StatusInputs in = all_ok();
  in.servos_ok = false;
  in.startup = true;
  EXPECT_EQ(decide(in).id, "L03");
  in.startup = false;
  const Frame f = decide(in);
  EXPECT_EQ(f.id, "E2");
  EXPECT_EQ(f.red.pattern, Pattern::kCode);
  EXPECT_EQ(f.red.n, 2);
  EXPECT_EQ(f.green.pattern, Pattern::kOff);
}

TEST(Decide, NotRequiredIsNotAnError)
{
  StatusInputs in = all_ok();
  in.sonar_ok = false;
  in.need_sonar = false;
  EXPECT_EQ(decide(in).id, "L06");
}

TEST(Decide, Network)
{
  StatusInputs in = all_ok();
  EXPECT_EQ(decide(in).blue.pattern, Pattern::kFast);
  in.wifi_up = true;
  EXPECT_EQ(decide(in).blue.pattern, Pattern::kSlow);
  in.tailscale_up = true;
  const Frame f = decide(in);
  EXPECT_EQ(f.id, "L04");
  EXPECT_EQ(f.green.pattern, Pattern::kOn);
  EXPECT_EQ(f.blue.pattern, Pattern::kOn);
  in.manual_motion = true;
  EXPECT_EQ(decide(in).id, "L07");
}

TEST(Decide, ManagerStates)
{
  StatusInputs in = all_ok();
  in.manager_state = "WAIT_START: waiting";
  EXPECT_EQ(decide(in).id, "L13");
  in.manager_state = "APPROACH: go forward";
  EXPECT_EQ(decide(in).id, "L14");
  in.manager_state = "AVOID_LOOK: look";
  EXPECT_EQ(decide(in).id, "L15");
  in.manager_state = "ALIGN_SWEEP: sweep";
  EXPECT_EQ(decide(in).id, "L15");
  in.manager_state = "MEASURE: start";
  EXPECT_EQ(decide(in).id, "L16");
  in.manager_state = "CLIMB_WAIT: stop";
  EXPECT_EQ(decide(in).id, "L17");
  in.manager_state = "DONE: 3 steps climbed";
  Frame f = decide(in);
  EXPECT_EQ(f.id, "L18");
  EXPECT_EQ(f.blue.n, 3);
  in.manager_state = "FAILED: riser not reached";
  f = decide(in);
  EXPECT_EQ(f.id, "L19");
  EXPECT_EQ(f.red.pattern, Pattern::kOn);
  EXPECT_EQ(f.blue.n, 4);
}

TEST(Decide, CameraOnlyBeforeTheRun)
{
  StatusInputs in = all_ok();
  in.camera_ok = in.vision_ok = false;
  EXPECT_EQ(decide(in).id, "E4");
  in.manager_state = "APPROACH: go";
  const Frame f = decide(in);
  EXPECT_EQ(f.id, "L14");
  EXPECT_EQ(f.warning, 3);
}

TEST(Decide, Warnings)
{
  StatusInputs in = all_ok();
  in.hot = true;
  EXPECT_EQ(decide(in).warning, 2);
  in.undervoltage = true;
  EXPECT_EQ(decide(in).warning, 1);
  // The overlay lights the red LED even when its pattern is off.
  const Frame f = decide(in);
  EXPECT_TRUE(levels(f, 0.05).red);
}

TEST(LampTest, OneAtATime)
{
  const auto a = lamp_test(0.1), b = lamp_test(0.4), c = lamp_test(0.7);
  EXPECT_TRUE(a.green && !a.red && !a.blue);
  EXPECT_TRUE(!b.green && b.red && !b.blue);
  EXPECT_TRUE(!c.green && !c.red && c.blue);
}
