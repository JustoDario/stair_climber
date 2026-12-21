# stair_climber_vision

Calleja's vision (task 6, "Vision nodes: staircase and obstacle"). From the Raspberry Pi Camera v1.3 image it publishes
two angles:

- **Staircase:** angle between the robot's axis and the **perpendicular to the staircase**.
- **Obstacle:** **bearing of the obstacle** (the tube between the robot and the first step).

It does not compute distances, only angles. It uses classical OpenCV (Canny + Hough, colour segmentation), without
neural networks, so that it runs on the Raspberry Pi 3B.

## Interface

| Topic | Type | Meaning |
|---|---|---|
| `/vision/stairs/angle` | `std_msgs/Float64` | Yaw [rad] of the staircase normal in `base_link`. **0 = square with the staircase**; **> 0 = turn left** to square up. `NaN` = the staircase is not seen |
| `/vision/obstacle/angle` | `std_msgs/Float64` | Bearing [rad] of the obstacle axis in `base_link`. **0 = straight ahead**; **> 0 = to the left**. `NaN` = no obstacle |
| `/vision/stairs/quality` | `std_msgs/Float64MultiArray` | Staircase quality on each frame: `[spread (rad), support, inlier fraction, inliers, candidates]`. See "Staircase quality" |
| `/vision/debug_image` | `sensor_msgs/Image` | Image with the detections drawn. Only published if someone subscribes |
| `/vision/nose_up/...` | the same | The same four topics, computed with the second posture (`alt_posture.*`). See "Two postures" |

- **Inputs:** `/camera/image_raw` and `/camera/camera_info`. On the real robot they come from `camera_ros`; in
  simulation, from the Gazebo camera (`stair_climber_description/urdf/sensors.urdf.xacro`). The names are the same in
  both cases.
- **Camera pose:** taken from TF (`base_link` → `camera_optical_frame`).
- **Rate:** it publishes one value per processed frame (at the camera rate, or 1 in every `processing.every_n`).
- **Conventions:** SI units and REP-103 (x forward, y left, positive angles to the left).

### Two postures

The angles depend on the height and tilt of `base_link` above the floor (`base.height`, `base.pitch`), and in
simulation the robot rests in one of two postures that cannot be predicted (see "Robot posture"). That is why the node
can measure **each image with a second posture** (`alt_posture.enabled`, `alt_posture.height`, `alt_posture.pitch`)
and publish those angles on `/vision/nose_up/...`. The edges and the colour mask are computed only once: the second
posture costs 32 % more, not double (see "CPU"). Choosing which one to use is up to the node that consumes the angles.

The posture can also be changed **at runtime**, without restarting the node (for example, from the behaviour or from an
IMU if one is mounted):

```bash
ros2 param set /stair_vision_node base.pitch -0.197
ros2 param set /stair_vision_node base.height 0.048
```

It works for `base.height/pitch/roll` and `alt_posture.height/pitch/roll`. Changing it resets the filter of that
posture.

### Staircase quality

`/vision/stairs/quality` is published on every frame, whether the staircase is detected or not (`NaN` if there are no
edges):

| Field | Meaning |
|---|---|
| spread [rad] | Deviation (circular, weighted) of the directions of **all** candidate horizontal edges |
| support | Weight of the chosen family / image width (≥ `stairs.min_support` is required) |
| inlier fraction | Weight of the chosen family / weight of all candidates |
| inliers, candidates | Number of segments |

All the edges of a staircase are parallel: with the right posture their directions agree and with a wrong one they fan
out. In Gazebo, with the robot nose up, the spread was 1.4-3.7° with the right posture against 15-51° with the other
(Justo's review, 2026-12-16). **But it does not always discriminate:** nose down only 2-4 edges are visible and both
postures give similar spreads. And a patterned floor (tiles, boards) also raises it. `stairs.max_spread` publishes
`NaN` if the spread exceeds it; it is **disabled** (0) until set with real images.

## Usage

```bash
cd ~/calleja_ws && colcon build --packages-select stair_climber_vision && source install/setup.bash
ros2 launch stair_climber_vision vision.launch.py real_robot:=true    # real robot (measured posture)
ros2 launch stair_climber_vision vision.launch.py use_sim_time:=true  # with the simulation running
ros2 topic echo /vision/stairs/angle
ros2 run rqt_image_view rqt_image_view /vision/debug_image            # for tuning
```

To try it in the test scenario (robot 20 cm from the riser and the tube in between):

```bash
ros2 launch stair_climber_bringup autonomy_simulation.launch.py manager:=false
ros2 launch stair_climber_vision vision.launch.py use_sim_time:=true
```

## Camera and resolution

- **Camera:** Raspberry Pi Camera v1.3 (OV5647) at 640 × 480, in the 2×2 *binned* mode (full field of view).
- **Intrinsics:** from `/camera/camera_info`. On the real robot, calibrated on 2026-12-16 (fx 621.3, cx 330.2,
  cy 249.4, with distortion; `stair_climber_bringup/config/camera_info/rpi_camera_v13.yaml`, see the
  [calibration](../stair_climber_bringup/tools/calibracion_camara/README.md)). In Gazebo, the datasheet nominal values:
  horizontal FoV 53.5° → fx = fy = 634.8 px, no distortion.
- **Processing:** the node downsizes the image to **320 × 240** (`processing.width`) before processing it, for the Pi
  3B. All the tests below were done at that resolution.
- **Pose:** the camera is on the front face of the head, horizontal relative to `base_link`. In Gazebo, when stopped,
  `base_link` is ≈ 4.1 cm above the floor with the nose 12.6° down, or ≈ 4.8 cm with the nose 11.3° up (see "Robot
  posture"). On the real robot (measured on 2026-12-16) there is a single posture: body flat on the floor, `base_link`
  at 3.4 cm and the camera 3° down (`config/vision_robot_real.yaml`).
  - As TF does not give the height or the tilt relative to the floor, they go in the parameters `base.height` and
    `base.pitch`.
  - Result (Gazebo, nose down): the lens is **≈ 5 cm above the floor**, looking 12.6° down.

## How it works

### Staircase

1. **Horizontal edges:** each horizontal edge of a step (base of the riser, edge of the step) is a 3D line parallel to
   the floor. Each segment Hough finds defines a plane with the camera centre, and the horizontal line of that plane
   gives the direction of the edge in `base_link`.
2. **Direction families:** the directions are grouped in a histogram, weighted by segment length and by how well
   defined its direction is.
3. **Choosing the family:**
   - With the camera this low, the only staircase edge usually visible is the base of the first riser, which is a
     floor line just like the joints of some tiles.
   - Among the families with a plausible angle (`stairs.max_angle`), the one that reaches **furthest**, measured along
     its own normal, is chosen: the riser hides the floor behind it, so any other floor line is closer.
4. **Angle:** the normal to that direction is published.

### Obstacle (`floor_contrast`, default)

1. **Floor colour:** learned from the bottom strip of the image.
   - If the tube covers almost the whole image (start position), that strip is almost all tube.
   - To avoid it, columns where the colour continues without breaks from the bottom to above the horizon are
     discarded. The floor never reaches the horizon, so those columns are a vertical object.
2. **Obstacle pixels:** everything with another colour (Lab `a`, `b`) or a very different brightness. Shadows only
   darken the floor, so they do not count as an obstacle.
3. **Search area:** only the floor closer than `obstacle.max_distance` and in front of the staircase. The closest blob
   is taken.
4. **Bearing of the axis:**
   - For a vertical object, the rays to its left and right edges are vertical planes: the azimuth of each edge does
     not depend on the row. The axis lies between the two edges.
   - The distance to the axis comes from the floor contact point and the angular width. The tube diameter is not
     needed.
   - If one edge leaves the image, the other edge and the tube radius (`obstacle.tube_radius`) are used.
   - The azimuth shared by the most rows (±1°) is taken, not the median: that way a shadow attached to the tube does
     not shift it.
5. **Only tall objects:** blobs that rise above the horizon are accepted. The tube (50 cm) always does with the camera
   at 5 cm; floor marks (joints, grain, light spots) never. Rows covered from side to side (a riser seen head-on) do not
   count.
6. **Not a riser:** if the staircase has not been detected, the riser strip is also tall and different from the floor.
   A tube rests on the floor along an **arc** and a riser or a wall along a **line**: the blob whose lower edge is a
   line in the image (a line on the floor is also one in the image) and that measures on the floor more than
   `obstacle.max_base_length` (0.165 m), or more than the tube radius and much straighter than the base of a tube at
   that distance would look, is discarded. Far away, the base of a tube also looks straight, but it is short.

### Obstacle (`color`)

Like `floor_contrast`, but the obstacle pixels come from a fixed HSV range (`obstacle.hsv_low/high`) instead of the
floor colour measured in the image. The rest (regions taller than the camera, straight base, bearing) is the same.

- `obstacle.hsv_background: false`: the range is the tube colour.
- `obstacle.hsv_background: true`: the range is the background colour (floor and staircase) and the tube is what falls
  outside it. This is what suits the lab: the beige has a defined hue and fills almost the whole image. The grey of
  the tube, on the other hand, has no hue (H is useless) and only stands out by saturation.
- With V open, a shadow on the beige is still beige (brightness changes, not hue or saturation), so it is not confused
  with the tube. Nor does it depend on seeing the floor at the bottom, so it works with the tube covering the bottom
  of the image.
- The ranges in `config/vision.yaml` are **estimated**. They have to be measured with real lab images, with its light
  and the robot's camera. A warm tint in the light or a different white balance gives the grey some saturation.

A base cut by one side of the image only shows part of the tube's arc, which can look straight. In that case it is
only discarded if the straight section is longer than the tube diameter (`floor_contrast` and `color`).

### Obstacle (`vertical_edges`)

It uses neither the floor colour nor the tube colour, only its shape: the sides of the tube are **vertical edges in
3D**. It is the same trick as the staircase, but with vertical edges instead of horizontal ones.

1. **Edges:** Canny on the three Lab channels (brightness and colour changes) and Hough of almost vertical segments. It
   does not depend on the posture: it is computed once per image.
2. **Vertical in 3D?** The plane through the camera and a vertical edge is vertical
   (`obstacle.edge_vertical_tolerance`). The azimuth of that plane is the bearing of the edge, and all pieces of the
   same edge share it even if the contrast changes (floor behind at the bottom, staircase behind at the top): they are
   grouped by azimuth.
3. **Taller than the camera:** the edge has to rise above the horizon. A floor line receding from the robot (joints,
   tape) looks just like a vertical one, but never goes past the horizon. Near the sides of the image an edge can
   leave the image before the horizon: those only count when paired.
4. **Pair of sides:** with the tube radius known, the distance comes from the angular width: D = R / sin(half-width),
   and the axis lies in the middle. The foot of each side, if visible, must be where a tube of that size would rest.
   That rules out wider objects, such as the two ends of a narrow staircase. It only counts as a foot if the colour
   changes just inside the tube (tube → floor) and not just outside.
5. **Only one side visible** (tube close and off-centre). If the foot of the tube is visible, its base is a circle of
   known radius, tangent to the edge: it looks for the side (and the distance) where the visible base fits that circle.
   That gives the side and the distance, even if the floor and the staircase are the same colour. If it fits neither
   (the foot is not visible, or it is so far that the base looks straight), the tube is on the side where an object
   covers the image from above the horizon to below the end of the edge. On the side of a staircase or a wall, the
   object ends where the edge ends, on a line.
6. **Tube filling the image** (start position, tube centred): without edges and with a vertical object across the whole
   width, the tube is straight ahead. The error is how much the tube sticks out of the field of view (≈ 1°).

| Case | Error in the synthetic tests |
|---|---|
| Both sides visible | ≤ 0.1° |
| One side and its foot visible (floor a different colour from the tube) | ≤ 0.3° |
| One side, the tube reaches the bottom edge | ≤ 3° |
| One side and the foot **not** visible (tube the colour of the floor) | 3-7°, always on the right side |

In the last case the distance cannot be observed: it is bounded (the other side is out of the image; if the tube
reaches the bottom, its front is closer than the bottom row) and the bearing stays within a margin of several degrees.

Per image, on one core of the i7-14700K: 0.45 ms with both sides visible and 1.24 ms with one (the circle fit),
against 1.55 ms for `floor_contrast`. The second posture costs almost nothing.

**Look of the lab** (team data, 2026-12-16: grey PVC tube of Ø 11 cm; light beige staircase and floor of the same
colour. Synthetic tests, 7 positions):

- `vertical_edges` gives the bearing in all 7, with an error ≤ 0.3°.
- `color` with the beige range as background (estimated) gives it in all 7, with an error ≤ 1.7°. With the range of the
  tube grey, the same.
- `floor_contrast` gives it in 5, with an error ≤ 0.3°. It does not detect it in the two closest (tube at 16 cm): the
  tube covers the bottom of the image, which is where it measures the floor colour. With the floor colour given
  (`obstacle.floor_lab`) it gives it in all 7.
- Hard tube shadow on the beige: `vertical_edges` and `color` (background) give the bearing; `floor_contrast` does not
  see the tube.
- Gazebo's hard shadow does not affect `vertical_edges`: a shadow on the floor has no vertical edges going past the
  horizon.
- **Staircase the colour of the floor:** its edges are only visible through the difference in light between the riser
  (vertical) and the floor and treads (horizontal). With the riser 10 % darker it is detected as before. With 6 %,
  `stairs.canny_high` has to go down to 30 (and `stairs.canny_low` to 10), and with 3 % to 25. In the synthetic tests
  that did not give false staircases on an empty floor, but it has to be checked with real images before changing the
  defaults.

## Parameters

All in [`config/vision.yaml`](config/vision.yaml), commented. The main ones:

| Parameter | Value | Notes |
|---|---|---|
| `use_tf`, `base_frame` | `true`, `base_link` | Camera pose from TF |
| `camera.xyz`, `camera.rpy` | `[0.0393, 0.0001, 0.0185]`, `[0, 0, 0]` | Fallback without TF: `camera_link` in `base_link` (CAD, `sensors.urdf.xacro`) |
| `base.height`, `base.pitch` | 0.041 m, 0.219 rad | **Estimated** in Gazebo (nose down). With `real_robot:=true`, the real-robot ones: 0.034 m (CAD, body flat on the floor) and 0.052 rad (measured) ([`config/vision_robot_real.yaml`](config/vision_robot_real.yaml)). Can be changed at runtime |
| `alt_posture.enabled` / `height` / `pitch` | `true` / 0.048 m / −0.197 rad | Second posture (**estimated**, nose up), published on `/vision/nose_up/...`. Real robot: the same as `base` (there is a single posture) |
| `processing.width` / `every_n` / `smoothing` | 320 / 1 / 0.5 | Speed and filtering |
| `stairs.canny_low/high` | 20 / 60 | Low: riser and tread are usually the same material |
| `stairs.max_angle` | 1.0 rad | Largest plausible \|angle\|: the robot faces the staircase |
| `stairs.min_support` | 0.1 | Raise it if it sees "staircases" in floor joints |
| `stairs.max_spread` | 0 (disabled) | `NaN` if the edge spread is larger. Set it with real images |
| `obstacle.method` | `floor_contrast` | `color` (with `obstacle.hsv_*`) or `vertical_edges`. With the grey tube and beige background: `vertical_edges` or `color` with the background; still to be tested in Gazebo and with real images |
| `obstacle.chroma/bright/dark_threshold` | 12 / 90 / 90 | Lab difference from the floor |
| `obstacle.vertical_step/drift_threshold` | 10 / 25 | Detection of columns covered by a vertical object (0 = disabled) |
| `obstacle.floor_lab` | auto | Fixed floor colour `[L, a, b]` (OpenCV, 0-255). With the floor colour given, `floor_contrast` also sees the tube at 16 cm. It depends on the light (above all L): measure it in the lab |
| `obstacle.hsv_low` / `hsv_high` / `hsv_background` | beige `[8, 25, 50]`-`[32, 140, 255]`, background | `color` method (**estimated**). For the grey tube itself: `[0, 0, 40]`-`[179, 30, 230]` without background |
| `obstacle.max_distance` | 0.8 m | Search area on the floor |
| `obstacle.require_vertical` | `true` | Only obstacles that rise above the horizon (never floor marks) |
| `obstacle.tube_radius` | 0.055 m | Grey PVC tube of Ø 11 cm (team data, 2026-12-16) |
| `obstacle.max_base_length` / `straight_base_tolerance` | 0.165 m / 0.005 | A straight base longer than this = riser, not tube (1.5 × Ø; the factor is **estimated**; 0 = disabled) |
| `obstacle.edge_*` | Canny 20/60, 0.10, 0.03, 0.10 rad | Only `vertical_edges` |

## Tests

### Unit tests

`test/test_detectors.cpp`, without ROS. A small ray tracer draws the floor, a staircase rotated by a known angle and a
tube. It checks that the recovered angles match: staircase ±1.5° and obstacle ±2°, with the camera above and below the
step edge, and cases with nothing in view. Also:

- the riser seen head-on without detecting the staircase is not an obstacle (4 views, Gazebo look: light floor and
  dark staircase), and the tube is still detected from 25 to 55 cm and in front of the riser;
- the edge spread grows with the wrong posture;
- measuring two postures sharing the work gives the same as measuring them separately.

```bash
colcon test --packages-select stair_climber_vision && colcon test-result --verbose
```

### Gazebo, camera only

`test/sim/`: a world with the camera fixed at the height and tilt of the crawling robot, the Lab III staircase (riser
179 mm, tread 298 mm) and a tube (Ø 11 cm by default). To test robustness you can choose:

- `--floor`: smooth floor, 30 cm tiles aligned with the staircase or with the world, granite or wood;
- `--stairs`: smooth staircase, granite, with a dark anti-slip strip on the edge, or the same material as the floor;
- `--light`: hard sun with shadows, ceiling lights, low light, grazing side light or overexposed.

```bash
src/stair_climber/stair_climber_vision/test/sim/run_sim_check.sh --stair-angle 12 --stair-dist 0.45 \
  --tube 0.25 0.07 --floor tiles --stairs granite --light overhead
```

### Gazebo, full robot

Scenario of `autonomy_simulation.launch.py`. The results are in the next section.

## Results

All tests are from 2026-12-15, at 320 × 240 and in Gazebo Harmonic, except the unit tests. Error = measured − real.

### Turn-stop-measure cycle (full robot, no obstacle in view)

The robot starts shifted 20 cm to one side and turned ±34°. It repeats 7 times: turn 2 s with `/cmd_vel` (≈ 10°),
stop and read the angle. It was tested with `base.pitch` equal to the actual posture at that moment (−11.3°, see
"Robot posture").

| Run | Steps | Real range | Maximum error | Error near 0° |
|---|---|---|---|---|
| Turning right | 7 | −13° … +49° | 1.4° | 0.0° / 0.6° |
| Turning left | 7 | +19° … −37° | 1.0° | 0.0° / 0.5° |

The measurements were taken with the robot already stopped. While crawling, the mean error is 14-17°, because the tilt
changes on every step (see "Robot posture").

### Robot still, shifted after avoiding the tube (no obstacle in view)

| Position | Real | Measured | Error |
|---|---|---|---|
| y = −20 cm, turned −40° / −20° / 0° / +20° / +40° | +34.5° / +10.9° / +0.9° / −8.6° / −26.5° | +34.9° / +11.2° / +0.6° / −7.8° / −24.3° | +0.4° / +0.3° / −0.4° / +0.9° / +2.2° |
| y = +20 cm, turned −20° / 0° / +20° / +40° | +10.8° / +1.0° / −8.9° / −26.6° | +11.3° / +1.7° / −7.8° / −24.3° | +0.4° / +0.7° / +1.1° / +2.3° |
| Casters at 34 cm, y = −20 cm, turned ±20° | +11.3° / −9.5° | +9.6° / −8.4° | −1.7° / +1.1° |

There were no false obstacles.

### Test scenario (full robot, `autonomy_simulation.launch.py`)

Robot with the casters 20 cm from the riser and a Ø 10 cm tube in between (before knowing the real tube is 11 cm).

| Case | Obstacle: real → measured | Staircase |
|---|---|---|
| Straight ahead | +0.7° → +0.7° | Not visible (the tube hides it): `NaN` |
| Robot turned +10° / −15° | −5.7° → −4.1° / +9.6° → +8.0° | `NaN` / +2.2° error |
| Tube moved +4 / −4 / +8 cm | +14.8° → +14.2° / −13.5° → −9.8° / +23.1° → +24.4° | Error < 1° |
| Robot 25 cm further back, straight / turned +12° | +14.2° → +18.7° / −17.6° → −22.8° | Almost never detected (base at 50 cm) |
| Beside the tube after avoiding it | — (no false obstacles) | +1.0° error |

When the tube is so close that one of its edges leaves the image, the bearing uses the other edge and
`obstacle.tube_radius`; the error goes up to 2-5°.

### Robustness to textures and lighting (camera only)

75 combinations with the camera at the robot's height (5 cm, 12.6° down):

- **floors:** smooth, 30 cm tiles aligned with the staircase, tiles aligned with the world, granite, wood;
- **staircases:** smooth, granite, dark anti-slip strip, same material as the floor;
- **lights:** hard sun with shadows, ceiling lights, low light, grazing side light, overexposed;
- **scenes:**
  - "staircase": staircase at 40 cm;
  - "both": staircase at 45 cm with a tube in front;
  - "start": staircase at 26 cm with the tube in between (the staircase not being seen counts as correct).

| | Staircase | Obstacle |
|---|---|---|
| Total | 60 / 75 | 65 / 75 |
| Scene "staircase" / "both" / "start" | 23/25 · 14/25 · 23/25 | 23/25 · 21/25 · 21/25 |
| Wooden floor | 15/15 | 7/15 (same colour as the orange tube) |
| Other floors | 45/60 | 58/60 |
| Error in the correct cases (median / maximum) | 0.6° / 2.9° | 0.9° / 1.6° |

Remaining failures:

- **Tube the colour of the floor** (wood and orange tube): the `floor_contrast` method cannot tell them apart. Use
  `obstacle.method: color` if the tube is a different colour from the floor.
- **Staircase at ≥ 45 cm with the tube in front:** the base of the riser is seen almost at the horizon (camera at 5 cm)
  and partly hidden. At 40 cm or less, 23 of 24.
- **Granite or tiles with grazing light:** some floor edge beats the staircase one (errors of 3-20°).

### Robot posture (important)

In Gazebo, with **the same joint angles**, the robot rests in one of two postures:

- **nose 12.5° down** (casters on the floor);
- **nose 11.3° up** (casters in the air).

**Which of the two cannot be predicted.** After turning it ended nose up; after moving forward, in the author's tests
sometimes one and sometimes the other, and in Justo's (2026-12-16) nose up in 6 of 6; after moving backward, it varies.
A short emote to settle it left it nose down in 4 of 8. While crawling, the tilt goes through that whole range.

- There is no IMU, and the posture cannot be deduced from TF or `joint_states`.
- With the other posture's value, the staircase error is 15-50° and can change sign. However, it does not always give
  `NaN`: the consumer cannot know the value is bad from the angle alone.
- The error grows with the angle to the staircase: at 0° both postures give the same.
- That is why the node measures both (see "Two postures") and publishes the edge spread (see "Quality").
- **On the real robot** (measured on 2026-12-16) there is a single posture: body flat on the floor, the nose-up
  posture does not appear. `real_robot:=true` loads it in `base.*` and `alt_posture.*`.

**Condition of use for the node that consumes the angles:** they are only reliable with the robot stopped and in the
posture configured in `base.height` / `base.pitch`. This node always publishes what it measures; deciding when to trust
that value is up to the node that uses it.

## Limitations and open points

- **Camera pose:**
  - In simulation the robot has two rest postures (see "Robot posture"); on the real robot, one.
  - The angles are only reliable with the robot stopped (see "Robot posture").
  - With the camera 5 cm above the floor, from the start position **only the tube is visible**: the staircase is behind
    it and `NaN` is published. The staircase angle is available once the tube stops hiding it (going around it or with
    the robot turned).
- **Minimum distance:** on the tread, with the next riser closer than 0.10 m, the staircase is not visible (the top
  edge leaves the 41.4° vertical field and the base is confused with the tread). At 0.15 m it detects it. Below that
  the sonar has to be used.
- **Shadows:** with `floor_contrast`, the hard shadow of Gazebo's directional light, attached to the tube, can deviate
  its bearing by up to 13° (Justo's review). It has not been corrected: in the lab the light is diffuse.
  `vertical_edges` is not affected.
- **CPU:** per image, on one core of the test PC (i7-14700K): 1.35 ms with one posture and 1.79 ms with both; two nodes
  would be 2.70 ms. Breakdown: edges 0.26 ms, obstacle 1.0 ms. A Cortex-A53 core of the Pi 3B is much slower and shares
  the CPU with `camera_ros`, `ros2_control` and the locomotion. As the angles are only read with the robot stopped,
  5-10 fps are plenty: on the real robot the camera runs at 5 fps
  ([Pi resources](../docs/robot_real/recursos_pi/README.md)). Do not lower `processing.width` below 320 without
  testing with real images.
- **Tube, staircase and floor:** the tube is grey PVC, Ø 11 cm; the staircase is light beige and the floor the same
  colour (team data, 2026-12-16). The tube height is not confirmed.
  - Methods that in the synthetic tests find the tube in all positions: `vertical_edges`, `color` with the beige as
    background, and `floor_contrast` with the floor colour given. The default method is still `floor_contrast`
    measuring the floor in the image, which does not see the tube at 16 cm.
  - The HSV ranges and the floor colour (`obstacle.hsv_*`, `obstacle.floor_lab`) are **estimated**: measure them with
    real lab images.
- **Staircase the colour of the floor:** its edges are only visible through the difference in light between the riser
  and the floor. In the synthetic tests the riser has to come out 10 % darker with the defaults, or 3-6 % lowering
  `stairs.canny_high`. Check it with real images.
- **Focus:** the v1.3 comes focused from 1 m to infinity and the staircase is at 20-60 cm. Check it and turn the lens if
  needed: bad focus removes more edges than any threshold.
- **Real images:** it still has to be tuned with real images of the Lab III staircase, as the task asks. Record a
  rosbag (`calleja bag start <name> imagenes` on the real robot) with known angles (tape on the floor at 0°, ±10°,
  ±20°), distances from 0.2 to 0.6 m, the tube in 3-4 positions, with lights on and off, noting the posture on each
  take. Replay it with `ros2 bag play` and tune the thresholds only with that data.
