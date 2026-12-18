#include <gtest/gtest.h>

#include <string>

#include "stair_climber_leds/status_leds_logic.hpp"

using namespace stair_climber_leds;  // NOLINT

namespace
{
// Supervisor running, everything OK, idle, no network.
StatusInputs all_ok()
{
  StatusInputs in;
  in.supervisor_ok = true;
  in.supervisor_grace = false;
  in.sonar = in.servos = in.locomotion = in.camera = Level::kOk;
  return in;
}

int rising_edges(const Led & led, double period)
{
  int edges = 0;
  bool prev = false;
  for (double t = 0.0; t < period; t += 0.01) {
    const bool on = pattern_on(led, t);
    if (on && !prev) {++edges;}
    prev = on;
  }
  return edges;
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
  for (int n = 1; n <= 9; ++n) {
    EXPECT_EQ(rising_edges({Pattern::kCode, n}, n * 0.5 + 1.5), n) << "code " << n;
  }
}

TEST(Patterns, WarningFlashes)
{
  for (int k = 1; k <= 4; ++k) {
    int edges = 0;
    bool prev = false;
    for (double t = 0.0; t < 2.0; t += 0.01) {
      const bool on = warning_on(k, t);
      if (on && !prev) {++edges;}
      prev = on;
    }
    EXPECT_EQ(edges, k);
  }
  EXPECT_FALSE(warning_on(0, 0.05));
}

TEST(Parsing, ControllerMessages)
{
  EXPECT_EQ(state_name("CLIMB: riser at 0.04 m: emote climb_178"), "CLIMB");
  EXPECT_EQ(state_name("DONE"), "DONE");
  EXPECT_EQ(state_name("FAILED(4): riser not reached"), "FAILED");
  EXPECT_EQ(explicit_code("FAILED(4): riser not reached"), 4);
  EXPECT_EQ(explicit_code("FAILED: riser (4) not reached"), -1);
  EXPECT_EQ(explicit_code("DONE(x): bad"), -1);
  EXPECT_EQ(done_steps("DONE: 3 steps climbed"), 3);
  EXPECT_EQ(done_steps("DONE: no riser in front after 2 steps: top reached"), 2);
  EXPECT_EQ(done_steps("DONE(3): top reached"), 3);
  EXPECT_EQ(done_steps("DONE"), 0);
  EXPECT_EQ(failed_code("FAILED: could not back off from the obstacle"), 1);
  EXPECT_EQ(failed_code("FAILED: something 0.20 m away on the right side: cannot go around"), 2);
  EXPECT_EQ(failed_code("FAILED: still in front of the obstacle after 3 sidesteps"), 3);
  EXPECT_EQ(failed_code("FAILED: riser not reached"), 4);
  EXPECT_EQ(failed_code("FAILED: emote climb_178 rejected"), 5);
  EXPECT_EQ(failed_code("FAILED: could not move onto the tread"), 6);
  EXPECT_EQ(failed_code("FAILED: something new"), 7);
  EXPECT_EQ(failed_code("FAILED(8): fell from the step"), 8);
}

TEST(Decide, StartupThenErrorCode)
{
  StatusInputs in = all_ok();
  in.servos = Level::kStale;
  EXPECT_EQ(decide(in).id, "L03");
  in.servos = Level::kError;
  const Frame f = decide(in);
  EXPECT_EQ(f.id, "E2");
  EXPECT_EQ(f.red.pattern, Pattern::kCode);
  EXPECT_EQ(f.red.n, 2);
  EXPECT_EQ(f.green.pattern, Pattern::kOff);
}

TEST(Decide, SupervisorMissing)
{
  StatusInputs in;
  EXPECT_EQ(decide(in).id, "L03");  // grace time
  in.supervisor_grace = false;
  const Frame f = decide(in);
  EXPECT_EQ(f.id, "E5");
  EXPECT_EQ(f.red.n, 5);
}

TEST(Decide, Network)
{
  StatusInputs in = all_ok();
  EXPECT_EQ(decide(in).id, "L06");
  EXPECT_EQ(decide(in).blue.pattern, Pattern::kFast);
  in.wifi_connected = true;
  EXPECT_EQ(decide(in).blue.pattern, Pattern::kSlow);
  in.tailscale_connected = true;
  const Frame f = decide(in);
  EXPECT_EQ(f.id, "L04");
  EXPECT_EQ(f.green.pattern, Pattern::kOn);
  EXPECT_EQ(f.blue.pattern, Pattern::kOn);
  in.manual_motion = true;
  EXPECT_EQ(decide(in).id, "L07");
}

TEST(Decide, ControllerStates)
{
  StatusInputs in = all_ok();
  in.controller_state = "WAIT_START: waiting";
  EXPECT_EQ(decide(in).id, "L13");
  in.controller_state = "APPROACH: go forward";
  EXPECT_EQ(decide(in).id, "L14");
  in.controller_state = "AVOID_LOOK: look";
  EXPECT_EQ(decide(in).id, "L15");
  in.controller_state = "ALIGN_SWEEP: sweep";
  EXPECT_EQ(decide(in).id, "L15");
  in.controller_state = "TURN_LEFT: new controller";
  EXPECT_EQ(decide(in).id, "L15");
  in.controller_state = "MEASURE: start";
  EXPECT_EQ(decide(in).id, "L16");
  in.controller_state = "CLIMB_WAIT: stop";
  EXPECT_EQ(decide(in).id, "L17");
  in.controller_state = "STOPPED: by the user";
  EXPECT_EQ(decide(in).id, "L09");
  in.controller_state = "DONE: 3 steps climbed";
  Frame f = decide(in);
  EXPECT_EQ(f.id, "L18");
  EXPECT_EQ(f.blue.n, 3);
  in.controller_state = "FAILED: riser not reached";
  f = decide(in);
  EXPECT_EQ(f.id, "L19");
  EXPECT_EQ(f.red.pattern, Pattern::kOn);
  EXPECT_EQ(f.blue.n, 4);
}

TEST(Decide, HardwareErrorWinsOverController)
{
  StatusInputs in = all_ok();
  in.controller_state = "APPROACH: go";
  in.sonar = Level::kError;
  EXPECT_EQ(decide(in).id, "E1");
}

TEST(Decide, CameraOnlyBeforeTheRun)
{
  StatusInputs in = all_ok();
  in.camera = Level::kError;
  EXPECT_EQ(decide(in).id, "E4");
  in.controller_state = "APPROACH: go";
  const Frame f = decide(in);
  EXPECT_EQ(f.id, "L14");
  EXPECT_EQ(f.warning, 3);
}

TEST(Decide, Warnings)
{
  StatusInputs in = all_ok();
  in.other_warning = true;
  EXPECT_EQ(decide(in).warning, 4);
  in.temperature = Level::kWarn;
  EXPECT_EQ(decide(in).warning, 2);
  in.power = Level::kWarn;
  const Frame f = decide(in);
  EXPECT_EQ(f.warning, 1);
  EXPECT_TRUE(levels(f, 0.05).red);  // the overlay lights the red LED even when its pattern is off
}

TEST(LampTest, OneAtATime)
{
  const auto a = lamp_test(0.1), b = lamp_test(0.4), c = lamp_test(0.7);
  EXPECT_TRUE(a.green && !a.red && !a.blue);
  EXPECT_TRUE(!b.green && b.red && !b.blue);
  EXPECT_TRUE(!c.green && !c.red && c.blue);
}

// Supervisor as the service calleja-status (calleja/robot and calleja/actividad present).
TEST(Decide, RobotStoppedFailedAndBuilding)
{
  StatusInputs in = all_ok();
  in.wifi_connected = in.tailscale_connected = true;
  in.robot = Robot::kStopped;
  Frame f = decide(in);
  EXPECT_EQ(f.id, "L10");
  EXPECT_EQ(f.green.pattern, Pattern::kOff);
  EXPECT_EQ(f.blue.pattern, Pattern::kOn);
  in.tailscale_connected = false;
  EXPECT_EQ(decide(in).id, "L11");
  in.wifi_connected = false;
  f = decide(in);
  EXPECT_EQ(f.id, "L12");
  EXPECT_EQ(f.blue.pattern, Pattern::kFast);
  in.building = true;
  f = decide(in);
  EXPECT_EQ(f.id, "L08");
  EXPECT_EQ(f.green.pattern, Pattern::kFast);
  EXPECT_EQ(f.blue.pattern, Pattern::kFast);

  // Fallen robot: red 6x, even if a controller was publishing
  in.building = false;
  in.robot = Robot::kFailed;
  in.controller_state = "APPROACH: riser at 0.30 m";
  f = decide(in);
  EXPECT_EQ(f.id, "E6");
  EXPECT_EQ(f.red.pattern, Pattern::kCode);
  EXPECT_EQ(f.red.n, 6);

  // Robot running: the old rows
  in.robot = Robot::kRunning;
  in.controller_state.clear();
  in.wifi_connected = in.tailscale_connected = true;
  EXPECT_EQ(decide(in).id, "L04");
}

// Rescue network Calleja-AP: blue heartbeat, robot stopped (L20) or running without a controller (L21).
TEST(Decide, RescueAccessPoint)
{
  StatusInputs in = all_ok();
  in.rescue_ap = true;
  in.wifi_connected = true;   // wlan0 has 10.42.0.1
  in.tailscale_connected = false;
  in.robot = Robot::kStopped;
  Frame f = decide(in);
  EXPECT_EQ(f.id, "L20");
  EXPECT_EQ(f.green.pattern, Pattern::kOff);
  EXPECT_EQ(f.blue.pattern, Pattern::kBeat);
  in.robot = Robot::kRunning;
  f = decide(in);
  EXPECT_EQ(f.id, "L21");
  EXPECT_EQ(f.green.pattern, Pattern::kOn);
  EXPECT_EQ(f.blue.pattern, Pattern::kBeat);
  // A controller still wins (its state is what matters during a run)
  in.controller_state = "CLIMB: step 1";
  EXPECT_EQ(decide(in).id, "L17");
}

TEST(Patterns, Heartbeat)
{
  const Led b{Pattern::kBeat};
  EXPECT_TRUE(pattern_on(b, 0.05));
  EXPECT_FALSE(pattern_on(b, 0.15));
  EXPECT_TRUE(pattern_on(b, 0.30));
  EXPECT_FALSE(pattern_on(b, 0.40));
  EXPECT_FALSE(pattern_on(b, 1.0));
  EXPECT_TRUE(pattern_on(b, 1.55));
}
