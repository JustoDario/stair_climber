# stair_climber_manager

Calleja's high-level behaviour for **test 2** (avoid the obstacle and detect the riser) followed by **test 1** (climb
the steps). There are two alternative nodes:

| Node | Sensors | When to use it |
|---|---|---|
| [`stairclimber_vision`](#stairclimber_vision-sonar--camera) | HC-SR04 + camera angles ([`stair_climber_vision`](../stair_climber_vision/README.md)) | Default if the camera works: goes around the tube in ≈ 2 min instead of ≈ 4.5-5.5 min and knows which side to take |
| [`stairclimber_simple`](#stairclimber_simple-sonar-only) | Only the HC-SR04 | If the camera or the vision fails |

Both assume a **fixed scenario**:

- the robot starts facing the staircase, with the casters 20 cm from the first riser;
- in front of it there is an obstacle: a grey PVC tube of Ø 11 cm (team data, 2026-12-16), 50 cm tall in simulation
  (estimated height).

They only use the robot's sensor contract, so the same nodes work in simulation and on the real robot:

- **sensors:** the HC-SR04 (`/front_distance`) and, in `stairclimber_vision`, `/vision/*` (computed from
  `/camera/image_raw`);
- **motion:** the crawl (`/cmd_vel`) and the climb emote (`climb_178`, or `climb_178_real` on the real robot).

## stairclimber_vision (sonar + camera)

![stairclimber_vision: goes around the tube and climbs 3 steps](../docs/gifs/autonomia_vision.gif)

[Full video (x8)](../docs/videos/calleja_autonomia_vision_x8.mp4): `autonomy_simulation.launch.py behavior:=vision` with
the defaults (grey Ø 11 cm tube, centred, dynamic; beige staircase), recorded on 2026-12-16 with the current version
(`straight_after_first_step`). On the left, Gazebo; on the right, the vision debug image (nose-down posture), the
angles of both postures, the node state and the HC-SR04. It goes around the tube on the right without touching it,
sends the first climb ≈ 130 s after starting and climbs the 3 steps (`DONE` ≈ 510 s after starting).

**Full climb (3 steps), one run at a time, Gazebo 2026-12-16** (real Gazebo pose, not the node's):

| Case | With corrections on the tread (before) | `straight_after_first_step` (default) |
|---|---|---|
| Centred tube | 2 of 2 | 3 of 3 (one is the video) |
| Tube at +8 cm (`obstacle_y:=0.08`) | Climbs the 1st and falls off the tread | Climbs the 3 |
| Tube at −8 cm | Climbs the 3 | Climbs the 3 |
| Robot turned +10° (`yaw:=0.1745`) | Climbs the 3 | Climbs the 3 |

With `straight_after_first_step` it finishes at 506-515 s of simulation. Of these trials, two centred ones (one, the
video) and the +8 cm one already include the wait before the emote (`CLIMB_WAIT`); the other three do not (see
[`docs/ensayos.md`](../docs/ensayos.md)).

### Improvement over `stairclimber_simple`

Same scenario, Gazebo, 2026-12-16 (dynamic 0.5 kg tube to see whether the robot touches it). Time = simulated time from
the node start until it sends the climb of the first step.

| Case | `stairclimber_simple` | `stairclimber_vision` |
|---|---|---|
| Centred tube | 325 s, clearance 0.245 m | 127 s, clearance 0.305 m; in the 3 full recorded runs, 118-126 s |
| Tube moved 8 cm to the left (`obstacle_y:=0.08`) | **Fails**: the sonar does not see the tube (it sees the riser at 0.23 m), does not back off, the left leg pushes the tube 9.4 cm while turning and it stops (`FAILED`) | 120 s, clearance 0.351 m |
| Tube moved 8 cm to the right (`obstacle_y:=-0.08`) | Not tested | 137 s, clearance 0.345 m (chooses to go around it on the left) |
| Robot turned 10° to the left (`yaw:=0.1745`) | 261 s, clearance 0.318 m | 138 s, clearance 0.319 m |

- Clearance = minimum lateral distance from `base_link` to the tube axis when passing beside it (the robot needs
  0.185 + 0.05 = 0.235 m with the 10 cm tube of these trials; with the 11 cm one, 0.24 m).
- In all trials of the final version (4 of 4) the tube did not move and the robot climbed the first step.
- **It is ≈ 2-2.5 times faster**, because it does not turn 55-110° after each segment to look for the tube with the
  sonar, nor sweep ±20° in front of the riser. It is still far from the minute the test asks for: the crawl moves at
  ≈ 1 cm/s and the minimum path (back off 15 cm, turn 90°, 30 cm sideways, turn 90°, ≈ 40 cm to the riser) takes
  ≈ 110 s.
- **It knows where the tube is**: it chooses the side and the distance of the detour, and does not touch it even if it
  is not centred.
- It reaches the riser with the heading corrected by the camera (error < 3° in the last measurement).

### Usage

```bash
# Full simulation: Gazebo + Lab III staircase + tube + crawl + vision + stairclimber_vision
ros2 launch stair_climber_bringup autonomy_simulation.launch.py behavior:=vision
# Variants: obstacle_y:=0.08 (tube moved), yaw:=0.17 (robot turned), avoid_side:=right|left|auto

# Only the behaviour (+ the vision node), with the simulation already launched (manager:=false)
ros2 launch stair_climber_manager stairclimber_vision.launch.py use_sim_time:=true

# On the real robot: on the Pi, with `calleja start` running (it launches the line below with real_robot:=true)
calleja auto
ros2 launch stair_climber_manager stairclimber_vision.launch.py real_robot:=true

# See what it does and what it sees
ros2 topic echo /calleja/behavior_state
ros2 run rqt_image_view rqt_image_view /vision/debug_image
```

`stairclimber_vision.launch.py` launches the node and `stair_vision_node`, which measures each image with both postures
(see below). Arguments: `use_sim_time`, `avoid_side` (`auto` by default), `vision` (`false` if the vision node is
already launched), `real_robot` (`true`: postures measured on the real robot,
`stair_climber_vision/config/vision_robot_real.yaml`, and the climb tuned on the real robot, emote `climb_178_real`,
84.6 s), `climb_emote` (another climb emote) and `nose_up_height` / `nose_up_pitch` (second posture; empty, the one in
the yaml: in Gazebo, nose up).

### The posture problem (and why there are two sets of angles)

The angles from `stair_climber_vision` depend on the height and tilt of the camera above the floor, which the node
takes from two fixed parameters (`base.height`, `base.pitch`). In Gazebo, with the same joint angles, the robot rests
in one of two postures: **nose 12.5° down** (casters on the floor) or **11.3° up** (casters in the air), and there is no
IMU to know which one it is in.

Facts measured in Gazebo (2026-12-16, robot placed with `set_pose`, crawl, stop and median over 1.5 s):

- With the wrong posture, the staircase angle comes out **15-50° wrong**, sometimes with the sign flipped.
- After moving forward for 1.5-5 s, the robot ended **nose up in 6 of 6** tests (the vision README says that after
  moving forward it ends nose down). After moving backward, sometimes one and sometimes the other. A short emote that
  sinks and moves back the feet left it nose down in 4 of 8: there is no reliable manoeuvre to set the posture.
- Measured with the nose-up posture (`alt_posture.height` 0.048, `alt_posture.pitch` −0.197), the staircase comes out
  with **< 1.5° of error when the robot is nose up**, and is almost never detected when it is nose down (and vice
  versa with the normal posture). It was measured with two vision nodes; now a single one publishes both sets of
  angles, with the same topics and the same result, and uses 32 % more than with one posture instead of double.

That is why `stairclimber_vision` uses both sets of angles (`/vision/...` and `/vision/nose_up/...`):

- **staircase:** if only one gives a valid value, that one; if both, the one closest to the estimated heading (near 0°
  both agree and far from 0° they differ by tens of degrees);
- **tube:** each instance gives a candidate position. At start-up the one closest to the robot's axis is used (the one
  that asks for more lateral offset). After backing off it measures again and only accepts a candidate within < 4 cm
  of one of the initial ones.

This is not needed if the real robot has a single rest posture: then it is enough to put that posture in `base.*`,
`alt_posture.enabled: false` in the vision and `stairs_angle_nose_up_topic: ""` here.

**Real robot (measured on 2026-12-16, [camera calibration](../stair_climber_bringup/tools/calibracion_camara/README.md)):**
a single posture: the body flat on the floor (after starting, crawling 1-5 s and `lift_feet`); the nose-up posture
does not appear. `base_link` at 0.034 m (CAD) and the camera 3.0° down (measured). With `real_robot:=true`, `base.*`
and `alt_posture.*` are that same posture, so both instances give the same angle. It is still to be tested with the
real staircase and then the second one removed (`alt_posture.enabled: false`, `stairs_angle_nose_up_topic: ""`), which
uses 32 % more CPU.

### What it does

There is no odometry: the pose (x towards the staircase, y to the left, heading) is integrated from the commands with
the speeds measured in Gazebo, and the staircase angle resets the heading. The vision angles are only read **while
stopped** (state `MEASURE`: stop, wait 1 s and take the median over 1.5 s).

1. **Look** (`MEASURE`): bearing of the tube (both postures) and sonar distance if the tube is in its cone → tube
   position. If there is no tube, it goes straight to the staircase.
2. **Side and distance:** with `avoid_side: auto` it goes around the tube on the side opposite to where it is shifted
   (centred, within 4 cm: on the right). Offset = 0.31 m (half-width 0.185 + margin 0.07 + radius 0.055) minus how far
   the tube is already shifted to the other side. If it is already shifted enough, it does not go around it.
3. **Back off** (`BACKOFF`) until the tube is 0.31 m from `base_link` (to turn without a leg hitting it) and look
   again.
4. **Turn 90°, side-step and face the staircase again** (`TURN_AWAY`, `SIDESTEP`, `FACE_STAIRS`).
5. **Check the heading** with the staircase (`MEASURE` + `CORRECT`, up to 3 corrections if the error is above 3°). If
   the camera still sees the tube where it should be, the side-step was not enough: another side-step. A tube bearing
   more than 20° from where it should be is ignored (see "Limitations").
6. **Go to the riser** (`APPROACH`) stopping every 10 cm to check the heading, until the sonar reads < 5 cm, and send
   `climb_178` (`CLIMB`).
7. **On each tread** (`ON_TREAD`, with `straight_after_first_step: true`, the default): move forward 6 cm (or until the
   riser is at 12 cm) and go **straight** to the riser, without measuring or turning. `climb_178` pushes the head
   against the riser before climbing and squares the robot by itself, so the only part with decisions is on the floor,
   before the first step. If the sonar sees no riser ahead (within 0.6 m), it has reached the top (`DONE`). With
   `straight_after_first_step: false` (previous version) it looks at the staircase, corrects the heading at most once
   and, if the camera does not see it (almost always the case on the tread), does the ±20° sonar sweep of
   `stairclimber_simple` (`ALIGN_*`). Turning on the tread is what made the robot fall (see "Limitations").
8. **Before each climb** (`CLIMB_WAIT`): stop the crawl and wait 1 s. An emote sent right when stopping sometimes ended
   instantly without moving. If `climb_178` still ends in less than 30 s (it lasts ≈ 122 s), the step does not count
   and it approaches again (up to 2 times).

| State | What it does | Leaves when |
|---|---|---|
| `WAIT_START` | Waits for `/front_distance`, the emote server, `start_delay_s` and the vision angles (up to `vision_wait_s`, 60 s: on the Pi the vision takes ≈ 10 s to start) | Everything ready (without vision after `vision_wait_s` it warns and continues with the sonar only) |
| `MEASURE` | Stopped: samples the vision and the sonar | Samples taken: decides depending on what it was measuring for (start, tube or heading) |
| `BACKOFF` | Backs off the computed distance | Distance travelled |
| `TURN_AWAY` | Turns 90° towards the chosen side | Turn completed. Fails if there is something on that side |
| `SIDESTEP` | Moves forward the computed lateral offset | Distance travelled |
| `FACE_STAIRS` | Faces the staircase again | Turn completed |
| `CORRECT` | Turns by the staircase angle | Turn completed: measures again |
| `APPROACH` | Moves forward towards the riser | Echo < 5 cm: `CLIMB`. On the floor, every 10 cm: `MEASURE` |
| `ALIGN_START` / `ALIGN_SWEEP` / `ALIGN_RETURN` | Fallback without camera: ±20° sweep with the sonar | Facing |
| `CLIMB_WAIT` | Stopped 1 s (`settle_wait_s`) before the emote | Wait done: `CLIMB` |
| `CLIMB` | Emote `climb_178` | End of the emote: `ON_TREAD`, or `DONE` after `max_steps`. If it lasted < 30 s: `APPROACH` again |
| `ON_TREAD` | Moves forward on the tread | 6 cm or riser at 12 cm: straight `APPROACH` (or `MEASURE` with `straight_after_first_step: false`) |
| `DONE` / `FAILED` | Robot stopped. The reason is published on `/calleja/behavior_state` | — |

### Topics and parameters

| Topic | Type | Direction |
|---|---|---|
| `/front_distance` | `sensor_msgs/Range` | Input: HC-SR04 |
| `/vision/stairs/angle`, `/vision/obstacle/angle` | `std_msgs/Float64` | Input: `stair_vision_node` (nose-down posture) |
| `/vision/nose_up/stairs/angle`, `/vision/nose_up/obstacle/angle` | `std_msgs/Float64` | Input: `stair_vision_node` (nose-up posture, `alt_posture.*`) |
| `/cmd_vel` | `geometry_msgs/Twist` | Output: the crawl |
| `/stair_climber/execute_emote` | `lsrc_interfaces/action/ExecuteEmote` | Client: `climb_178` |
| `/calleja/behavior_state` (`~/state` remapped in the launch) | `std_msgs/String` (transient local) | Output: `STATE: reason`. Shown by the LEDs ([contract](../docs/estado_robot/README.md)) |

Parameters in [`config/stairclimber_vision.yaml`](config/stairclimber_vision.yaml), each with its source. Those shared
with `stairclimber_simple` have the same value. Its own:

| Parameter | Value | Notes |
|---|---|---|
| `avoid_side` | `auto` | `auto`, `right` or `left` |
| `spin_clearance` | 0.31 m | Distance from the tube to `base_link` to turn without touching it (the one from `stairclimber_simple`) |
| `obstacle_default_distance` | 0.16 m | Distance to the tube if the sonar does not see it (in the middle of the free 20 cm) |
| `settle_wait_s`, `sample_s` | 1.0 s, 1.5 s | Wait after stopping and duration of each measurement |
| `heading_tolerance_deg`, `max_corrections` | 3°, 3 | Heading correction |
| `recheck_distance`, `recheck_min_range` | 0.10 m, 0.20 m | Stops to check the heading (only on the floor) |
| `tread_advance`, `tread_stop_distance` | 0.06 m, 0.12 m | Advance on the tread after each climb |
| `straight_after_first_step` | `true` | After the first step, only go straight and climb (no measuring or turning on the tread) |
| `min_climb_duration_s` | 30 s | A shorter `climb_178` does not count as a step: the approach is repeated (2 retries) |
| `tube_match_deg`, `tube_match_distance` | 20°, 0.04 m | Filters against false tubes |
| `backward_speed` | 0.0123 m/s | Measured in Gazebo (`stair_climber_locomotion` README). **Measure on the real robot** |

### Limitations and failed trials

- **On the tread (solved in simulation with `straight_after_first_step`).** After each climb the base is only ≈ 4 cm
  from the edge of the tread. The versions that measured and turned on the tread sometimes slid backwards and fell or
  got stuck (also `stairclimber_simple`); on 2026-12-16, one at a time, the version with corrections climbed the 3
  steps in 4 of 5 cases. Going straight after the first step, 5 of 5 (see [`docs/ensayos.md`](../docs/ensayos.md)).
- **False `DONE`.** Without an IMU the node does not know whether the robot has fallen: if `climb_178` lasts the normal
  time, it counts the step even if it did not climb. The case of an emote that ends instantly is detected
  (`min_climb_duration_s`).
- **Several simulations at once** (loaded PC) make the climb fail even with working code: the trials are run one at a
  time.
- **False tubes.** When the vision node does not detect the staircase and sees the riser head-on, it sometimes takes
  its base for the obstacle (bearings from −7° to +17°). They are filtered by comparing with the known tube position
  (`tube_match_*`).
- **On the tread** the camera almost never sees the staircase (the next riser is 8-20 cm away): that is why, with
  `straight_after_first_step: false`, the sonar sweep is used.
- Small heading corrections (3-4°) sometimes barely turn the robot (the gait takes a while to start); that is why the
  measurement is repeated up to 3 times.
- **Stopping in the middle of a climb** (fixed on 2026-12-18 in `lsrc_mov_control`, PR #2 of
  `legged_servo_robot_control`): when stopped, the node cancels the running emote and the robot stays still where it
  is. Before, the FTG sent the whole climb to the KT and only checked the cancellation at the end. Tested in Gazebo and
  on the Pi with `dry_run` (it is cut at 13 s); not tested with the servos.
- **Real robot:** the crawl and turn speeds with the tuned gait have to be measured
  ([`medir_gateo`](../stair_climber_bringup/tools/medir_gateo/README.md)) and put in `stairclimber_vision.yaml`: with
  the Gazebo ones the detour around the tube goes wrong. The Pi 3B runs the vision with both postures with the camera
  at 5 fps ([Pi resources](../docs/robot_real/recursos_pi/README.md)). First run on the real robot (2026-12-19, at
  home): `FAILED` in `SIDESTEP`, because the sonar saw something ahead after ≈ 16 cm of side-stepping (see
  [`docs/ensayos.md`](../docs/ensayos.md#real-robot)).

## stairclimber_simple (sonar only)

![Avoiding the tube and climbing 3 steps](../docs/gifs/autonomia_evasion_subida.gif)

[Full video (x8)](../docs/videos/calleja_autonomia_evasion_subida_x8.mp4).

- **Centre:** Gazebo.
- **Left:** the camera in RViz.
- **Right:** the model and the HC-SR04 cone in RViz (`base_link` fixed).

### Usage

```bash
# Full simulation: Gazebo + Lab III staircase + tube + crawl + stairclimber_simple
ros2 launch stair_climber_bringup autonomy_simulation.launch.py   # behavior:=simple by default

# Only the behaviour, with the simulation already launched
ros2 launch stair_climber_manager stairclimber_simple.launch.py use_sim_time:=true avoid_side:=right

# On the real robot (with stair_climber_bringup robot.launch.py running; use_sim_time is false by default)
ros2 launch stair_climber_manager stairclimber_simple.launch.py

# See what it does
ros2 topic echo /calleja/behavior_state
```

Arguments of `autonomy_simulation.launch.py`:

| Argument | Default | What it does |
|---|---|---|
| `obstacle_diameter` | `0.11` | Tube diameter, in m (grey PVC tube, team data, 2026-12-16) |
| `obstacle_height` | `0.50` | Tube height, in m (estimated) |
| `obstacle_x` | `0.40` | Tube position: centred in the free 20 cm |
| `obstacle_y` | `0.0` | Lateral position of the tube |
| `obstacle_static` | `true` | With `false`, the tube weighs 0.5 kg and moves if the robot touches it (used to check the clearance) |
| `behavior` | `simple` | `simple` (`stairclimber_simple`) or `vision` (`stairclimber_vision` + the vision node) |
| `avoid_side` | empty | Side to go around the tube: `right`, `left` or (only `vision`) `auto`. Empty: each node's default (`right` / `auto`) |
| `manager` | `true` | With `false` the behaviour is not launched |
| `gui` | `true` | Gazebo window |
| `x`, `y`, `yaw` | `0.242`, `0`, `0` | Initial robot pose |

### What it does

There is no odometry. The heading is estimated by integrating the commanded turns at the measured speed
(`spin_rate_dps`) and the distances from the crawl speed (`forward_speed`). The HC-SR04 corrects both estimates:

- While going around the tube, after each short segment the robot **turns towards the tube until it sees it again**.
  The distance and bearing of that echo say where the tube is:
  - how far it is to the side (to know whether it has moved away enough);
  - how much of it is still ahead.
- When it faces the staircase, a **±20° sweep in front of the riser** looks for the heading with the minimum distance.
  That is the heading perpendicular to the wall, and it corrects the error of the estimated heading.
- It only treats an echo as a **riser** when it already has the tube beside it. That way it does not confuse the tube
  with the step. When looking for the tube, it only counts echoes more than 55° from the front (`look_min_yaw_deg`),
  because below that angle the cone still sees the riser.

| State | What it does | Leaves when |
|---|---|---|
| `WAIT_START` | Waits for `/front_distance` and the emote server, then `start_delay_s` | Everything ready |
| `APPROACH_OBSTACLE` | Moves forward straight | Echo < `obstacle_detect_distance` (0.30 m) |
| `AVOID_BACKOFF` | Backs off to be able to turn without a leg hitting the tube (the legs stick out 18.5 cm on each side) | Echo ≥ `backoff_distance` (0.22 m) |
| `AVOID_TURN_AWAY` | Turns 90° towards `avoid_side` | Turn completed. Fails if there is something on that side |
| `AVOID_SIDESTEP` | Moves forward what is left to clear the tube: half-width + margin + radius = 0.305 m | Distance travelled |
| `AVOID_FACE_STAIRS` | Faces the staircase again and corrects the heading with the sweep (`ALIGN_*`) | Turn completed |
| `AVOID_FORWARD` | Moves forward one segment (≤ `pass_step`, 8 cm) | Segment done, or riser at < 12 cm |
| `AVOID_LOOK` | Turns towards the tube until it sees it (echoes at ≥ 55° and < 0.8 m) and computes where it is | Sees it, or reaches 110° without seeing it (already passed) |
| `AVOID_LOOK_BACK` | Faces the staircase again | If it is too close to the tube, another side-step; if the tube is still ahead, another segment; if it already has it beside it, on to the riser |
| `ALIGN_START` / `ALIGN_SWEEP` / `ALIGN_RETURN` | ±20° sweep and back to the heading perpendicular to the riser | Facing. If there is no riser after having climbed some step, `DONE` |
| `APPROACH_STEP` | Moves forward towards the riser | Echo < `climb_trigger_distance` (5 cm) |
| `CLIMB` | Sends the emote `climb_178`. The emote does the final approach, squares against the wall and climbs | End of the emote: back to `ALIGN_START` for the next step |
| `DONE` / `FAILED` | Robot stopped. The reason is published on `/calleja/behavior_state` | — |

#### Why the climb starts at 5 cm and not at 2 cm

- The HC-SR04 does not measure below 2 cm (`-inf`). The casters touch the riser when the sensor reads ≈ 1.8 cm.
- The emote already does the final approach and squares against the wall, so it is enough to launch it a few
  centimetres away.

### Topics and parameters

| Topic | Type | Direction |
|---|---|---|
| `/front_distance` | `sensor_msgs/Range` | Input: real or simulated HC-SR04 |
| `/cmd_vel` | `geometry_msgs/Twist` | Output: the crawl (forward 0.05, backward −0.05, turn ±0.5) |
| `/stair_climber/execute_emote` | `lsrc_interfaces/action/ExecuteEmote` | Client: `climb_178` |
| `/calleja/behavior_state` (`~/state` remapped in the launch) | `std_msgs/String` (transient local) | Output: `STATE: reason`. Shown by the LEDs ([contract](../docs/estado_robot/README.md)) |

- Parameters in `config/stairclimber_simple.yaml`, each with its source.
- Time: the node uses the ROS clock, so in simulation it follows the simulated clock.
- `forward_speed` (0.0105 m/s) and `spin_rate_dps` (5.0°/s) were measured in Gazebo, including how much the gait keeps
  moving after stopping. **They have to be measured again on the real robot.**

### Results in simulation (2026-12-13)

**Verified facts in Gazebo:**

| Trial | Result |
|---|---|
| Ø 10 cm tube at x = 0.40 (centred in the 20 cm), going around on the right | 3 full trials: it goes around the tube and climbs the first 3 Lab III steps in all 3 |
| Same trial with the dynamic tube (0.5 kg, `obstacle_static:=false`) | The tube did not move: the robot did not touch it |

- **Clearance:** the minimum distance from `base_link` to the tube centre was 0.18 m (the half-width of the legs is
  0.185 and the radius of that trial's tube 0.05; the real tube's is 0.055).
- **Detour:**
  - it finishes going around with a lateral offset of ≈ 0.33 m;
  - it climbs the first step at y ≈ −0.32 m from the centre of the staircase (the staircase is 1.95 m wide).
- **Times:**
  - from the first tube echo to the riser detection: ≈ 4.5 min (the test asks for ≤ 1 min; time has not been
    optimised yet);
  - ≈ 2 min per step (the emote).

**Failed trials (before the current version):**

1. Turning 90° without backing off: the left leg hit the tube, which was 5 cm away, and the robot pivoted on it.
2. Looking for the tube by turning from the front:
   - with the turn speed underestimated (3.8 instead of 5.0°/s), the robot over-turned;
   - it took an echo from the test staircase (at 2.2 m) for the tube;
   - the alignment sweep found the tube (at 0.39 m) closer than the riser;
   - result: it launched the climb against the tube.
3. Without correcting the heading with the riser between segments:
   - the error of the estimated heading accumulated, and the tube appeared closer and closer;
   - it needed 3 side-steps;
   - it reached the staircase turned ≈ 20° (it still climbed 2 steps).

### Pending

- Measure on the real robot `forward_speed`, `spin_rate_dps` and the maximum angle of incidence at which the HC-SR04
  sees the wall (`look_min_yaw_deg`).
- Bring the test 2 time down to ≤ 1 min:
  - fewer segments;
  - faster turns;
  - start the detour without backing off if the tube is smaller.
- Test with a smaller obstacle and with the tube moved to one side.
- Start/stop button (the GPIO17 button is wired but has no code yet).

## Dependencies

`rclcpp`, `rclcpp_action`, `geometry_msgs`, `sensor_msgs`, `std_msgs`, `lsrc_interfaces`
(from [`legged_servo_robot_control`](https://github.com/JustoDario/legged_servo_robot_control)).
