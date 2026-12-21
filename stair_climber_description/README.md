# stair_climber_description

Robot description of Calleja: xacro, meshes, `ros2_control` configuration and the launch file to visualise the model
in RViz.

## Usage

```bash
# RViz + sliders to move the 6 joints (each slider is limited to the servo range, see Joints)
ros2 launch stair_climber_description robot_state_publisher.launch.py
# Arguments: use_sim_time:=false  jsp_gui:=true  rviz:=true  use_casters:=true  servo_effort:=2.40 (N m)  front_ballast_kg:=0.1  foot:=normal|large

# URDF of the real robot (PCA9685 hardware interface), e.g. to check the servo parameters
xacro robots/stair_climber.urdf.xacro hardware:=real [servo_config:=<yaml>] [calibration_mode:=true] [dry_run:=true]
```

## Contents

| File | Description |
|---------|-------------|
| `robots/stair_climber.urdf.xacro` | Entry point. Root `base_link` (REP-103: x towards the front face of the head, z up) joined by a fixed joint (yaw π) to `head_link` |
| `urdf/stair_climber_body.urdf.xacro` | Head and legs, converted from the Phobos export |
| `urdf/casters.urdf.xacro` | 2 ball casters of Ø 20 mm on the front face of the head (fixed joint + frictionless sphere), at the real robot's position (see "New head") |
| `urdf/sensors.urdf.xacro` | Raspberry Pi Camera v1.3 (`camera_link` + `camera_optical_frame`) and HC-SR04 (`ultrasonic_link`), with their Gazebo sensors |
| `robots/stair_climber.urdf.xacro` (`front_ballast_kg`) | Ballast stuck to the front wall of the head: 20 × 60 × 15 mm box at (21, 0, −24.4) mm from `base_link`. Justo will put 100 g (default, 0.1 kg); **position and size estimated**. The climb needs it |
| `urdf/ros2_control.urdf.xacro` | 6 joints with a position interface and initial pose. Argument `hardware`: `gazebo` (default, `gz_ros2_control` plugin) or `real` (`lsrc_hardware/Pca9685SystemHardware`, PCA9685 on the Raspberry Pi, with the channels, pulses and calibration from `servo_config`). With `hardware:=real`: `calibration_mode:=true` ignores offsets and directions and starts every servo at 90° (used by the bringup calibration); `dry_run:=true` does not open I2C |
| `config/servos.yaml` | **Real robot:** channel, board (0x40), pulses (500-2500 µs, **estimated**), `offset_rad` and `inverted` of each servo, plus `calibrated` and `calibration_date`. Team wiring (2026-12-16): channels 0-2 right leg, 3-5 left. Calibrated with the robot assembled on 2026-12-16. Written by the servo calibration in [`stair_climber_bringup`](../stair_climber_bringup/README.md#servo-calibration-real-robot). Protected calibration |
| `config/servo_ranges.yaml` | **Real robot:** measured range of each servo (end stops, pulse-angle line and fine tuning). If a joint is calibrated, its URDF limits (also in simulation) and its pulse mapping come from here. See [below](#measured-servo-ranges-configservo_rangesyaml). Protected calibration |
| `config/stair_climber_controllers_real.yaml` | Real-robot controllers: the same as in simulation, but `legs_controller` only reads position (the servos do not report velocity), plus `legs_position_controller` (`JointGroupPositionController`, for the calibration). At **50 Hz** (the PCA9685 sends the pulses at 50 Hz) and `/joint_states` at **25 Hz**, to save CPU on the Pi ([Pi resources](../docs/robot_real/recursos_pi/README.md)) |
| `urdf/phobos/stair_climber_phobos.urdf` | Phobos export with the same changes as the xacro (limits, angle convention, hip servo, long tibia, new head, DS3225). **No launch uses it**; it is opened in the VS Code URDF viewer (relative paths) |
| `config/stair_climber_controllers.yaml` | `joint_state_broadcaster` + `legs_controller` (`JointTrajectoryController`, 6 joints, position) at 100 Hz |
| `meshes/dae/` | Meshes exported from CAD (metres); the long tibia and the socks come from Justo's STLs (see below). `*_bar_linkage` and `*_tibia_servo_horn` are not used yet |
| `rviz/robot.rviz` | RViz configuration (RobotModel + TF, fixed frame `base_link`) |

## Measured servo ranges (`config/servo_ranges.yaml`)

Written by the post-calibration in
[`stair_climber_bringup`](../stair_climber_bringup/README.md#servo-post-calibration-real-robot). For each joint it
stores the two real end stops (`pulse_a_us`/`angle_a_rad` with low pulses and `pulse_b_us`/`angle_b_rad` with high
pulses), the angle corresponding to 1500 µs (`center_rad`, only to check linearity) and the fine adjustment
`trim_rad`. When a joint has `calibrated: true`:

- **URDF limits** (simulation and real robot): `[min(angle_a, angle_b), max(angle_a, angle_b)] − trim_rad`. The
  xacro argument `servo_ranges:=<yaml>` changes the file. **Note:** the climb emotes and the gait were tuned with the
  old limits. The KT clamps to the new ones, so after the post-calibration `climb_178` and the gait have to be
  repeated in Gazebo;
- **real robot:** the pulse is the line through the two end stops, evaluated at `q + trim_rad`. The xacro converts it to
  the `lsrc_hardware` parameters (`min/max_pulse_us`, `range_rad`, `offset_rad`, `inverted`), so no change in the
  driver is needed. Of `servos.yaml` only the channel and the board are used.

With `calibrated: false` the joint keeps the limits of this README and the `servos.yaml` mapping.

`pulse_mode:=true` (with `hardware:=real`) makes the command of each joint the pulse in µs, clamped to 300-2700 µs. It
starts at 1500 µs and, below 100, turns the output off (`release_below` parameter of `lsrc_hardware`). Used by the
post-calibration.

## Joints

Per leg (`left_` at +y, `right_` at −y):

| Joint | Motion | Left / right limits (rad) | Reference poses |
|-------|------------|-----------------------------------|---------------------|
| `*_hip_joint` | Abduction (takes the leg sideways) | [0, 2.0908] / [1.0508, π] | π/2 = leg in the sagittal plane; left 0 / right π = leg 90° outwards; left 2.0908 / right 1.0508 = 30° inwards |
| `*_femur_joint` | Femur flexion | [0, π] / [0, π] | left 0 / right π = knee vertical downwards; π/2 = knee horizontal backwards; left π / right 0 = knee vertical upwards |
| `*_tibia_joint` | Tibia flexion (servo on top + bar linkage, 1:1) | [0, 2.30472] / [0.83687, π] | left 2.30472 / right 0.83687 = tibia folded (+6° since 2026-12-07, mounting change); left 0 / right π = tibia open |

These are the model limits; on the real robot, the joints with `calibrated: true` in `servo_ranges.yaml` use the
measured ones (previous section).

**Angle convention** (the same as the locomotion framework): the value of each joint is the angle of its 180° servo
(0 = one end stop of the servo, π = the other), and the same pose on both legs satisfies `q_right = π − q_left` on the
6 joints (checked with forward kinematics on the URDF; the maximum difference at the foot is 1.3 mm, due to the CAD
asymmetry). The physical zero of each servo is set when mounting the horn so that it matches the URDF one.

The limits were defined by Justo on the model (2026-12-06/07).

The hip servo (`*_hip_servo_link`) is fixed to the head. `*_hip_joint` moves `*_hip_link` (a frame without a mesh),
from which the femur servo and the rest of the leg hang.

Provisional crawl pose in simulation (within the limits, `urdf/ros2_control.urdf.xacro`): hip π/2 / π/2, femur
1.51356 / 1.62803 (almost horizontal backwards) and tibia 1.98 / 1.16159. The head rests on the casters, the knee is
about 5 cm above the floor and the foot touches the floor about 7 cm behind the `base_link` origin (computed with FK
and checked in Gazebo).

## Changes from the Phobos export

- Mesh paths with `package://stair_climber_description/...`.
- Phobos' `base_link` is renamed `head_link`. The new `base_link` follows REP-103 (the Phobos frame faced backwards).
- `effort` = 2.40 N·m and `velocity` = 6.54 rad/s: DS3225 datasheet at 5 V (24.5 kg·cm, 0.16 s/60° without load; at
  6.8 V it gives 2.75 N·m). The 5 V value is used until the UBEC voltage is confirmed. Before, with the Parallax
  #900-00005, 0.268 N·m and 5.51 rad/s. In the Phobos export they were 0.
- `left_femur_link` had no `<inertial>`, and that is why Gazebo removed the left leg. It was computed from its mesh
  with uniform density and the mass of the right femur. The same method reproduces the COMs Phobos exported for the
  tibias.

Changes also made in `urdf/phobos/stair_climber_phobos.urdf` (2026-12-06/07), so it is no longer the raw export:

- Joint limits of the 6 joints (table above).
- Angle convention (table above). To move the zero of a joint without changing any pose, its `origin` is rotated:
  `R_new = R_old · Rz(offset)`, with `q_new = q_old − offset` (all axes are z). On the hip it is not enough to add to
  the yaw, because its `origin` has a pitch of −π/2; the new `rpy` were computed numerically and FK confirmed that
  every pose is preserved.
- Head mesh (visual and collision): the rotation about x goes from −1.56587 to −π/2 (2026-12-07). The 0.28° left over
  from the export tilted the bottom plate ≈ 0.7 mm from side to side. Without casters only the left side rested, and
  the crawl turned towards that side.
- Bottom lid of the old head (2026-12-08; the new head already includes it, see below): the mesh `Pieza_Simetrica.dae`
  (visual and collision) includes a flat plate closing the open bottom. It sits inside the head: its lower face is
  flush with the bottom edge and does not stick out (x −68.4…38.2, y −75.9…75.2, z −31.05…−29.05 mm in `base_link`;
  the 2 mm thickness is estimated and only the lower face matters). Its mass is separate in `head_lid_link` (7 g,
  measured by Justo). The centre of mass barely changes (the lid is centred at x ≈ −15 mm), but now the head rests on
  its whole base and not only on the rim.
- Fixed hip servo: new link `*_hip_servo_link` (with the mesh, mass and collision that `*_hip_link` had before)
  joined to the head by `*_hip_servo_fixed`, with the original `origin` of `*_hip_joint`.

## Long tibia and TPU sock (2026-12-09)

Justo made the tibia longer and designed a TPU "shoe" that goes over its tip like a sock. The meshes come from his
STLs (assembly frame, in mm). They are in `meshes/dae/` and there is no copy of the STLs in the repo.

| Mesh | Source STL | What it is |
|---|---|---|
| `left_/right_tibia_large.dae` | `tibialarge.stl` | Tibia 35 mm longer than the previous one |
| `left_/right_foot.dae` | `foot.stl` | Normal sock: the tip is 40 mm further than the old tibia's |
| `left_/right_foot_large.dae` | `foot2.stl` | Large sock: 10 mm more than the normal one |

- **Placement:** the STLs of the old and the long tibia share the upper part (attachment to the axis and the bar
  linkage). That section was fitted (ICP) onto the old mesh of each side of the URDF (mean error 0.8 mm), and the same
  transform is applied to the long tibia and the socks. That way the joint axis does not change and the `origin`s are
  not touched.
- **Normal sock:** its STL came placed on the old tibia. It was shifted by how much the tip is extended (34.9 mm,
  fitting both tips; mean error 0.25 mm). `foot2.stl` already came on the long tibia.
- **Choosing the sock:** with the argument `foot:=normal` (default) or `foot:=large` in the xacro and the launch files.
  The sock is the first `visual` of the tibia, because the tools take the foot tip from there.
- **Inertial** (`estimado` (estimated), still to be weighed):
  - tibia: 15.4 g, the 12 g of the old tibia scaled by volume (17.9 / 14.0 cm³);
  - solid TPU sock at 1.21 g/cm³: normal 10.8 g, large 14.0 g;
  - centre of mass and inertia computed from the meshes with uniform density.
- **IK:** the effective tibia length goes from 115.1 to 154.5 mm with the normal sock and to 164.4 mm with the large
  one. The locomotion YAML parameters are measured for `foot:=normal`.
- **Where it rests:** the real contact point (the lowest point of the sock) is 0-11 mm below the tip used by the IK,
  depending on the pose. With the old tibia it was 0-9 mm.
- **Folded pose:** with a 116 mm femur and a 154.5 mm tibia, the foot cannot get closer than ≈ 38 mm to the femur
  axis. The old folded crawl pose (foot at x = −52 with the coxa closed) is no longer reachable.
- **Phobos:** since 2026-12-13, `urdf/phobos/stair_climber_phobos.urdf` also has the long tibia, with the normal sock.

## New head, sensors, casters and DS3225 servos (2026-12-13)

Justo exported with Phobos a model with only the new head (designed by a teammate) and its parts: the head with lid
(`head_v2.dae`), the Raspberry Pi Camera v1.3 (`camera_rpi_v13.dae`), the HC-SR04 (`hc_sr04.dae`) and the caster ball
(`caster_ball.dae`).

- **Placement:** the frame of that export faces forward and has its origin on the top face, while `head_link` faces
  backwards. All origins were composed with a rotation of π about z and an offset of (12.84, 0, 21.84) mm. In x, the
  ears of the hip servos rest on the screw mounts of the head and their body on the wall (Justo checked it in the
  viewer). In z, it is the fit of the old shell over the new one (`estimado`). The leg joints do not change.
- **Masses** (Justo's export):
  - head: 320 g, with its lid and with everything inside it (Raspberry Pi, battery and electronics), without the 100 g
    front ballast (`front_ballast_kg`);
  - camera 4 g, HC-SR04 10 g, each caster 22 g;
  - head inertia from the export; those of the sensors and casters are estimated.
- **Casters:** Ø 20 mm ball at the real robot's position (the holder is not modelled). They stick out 23.7 mm in front
  of the front face and their lowest point is 16.7 mm above the base of the head. That is why they do not touch the
  floor: they roll along the riser while the head goes up. They are a fixed joint with a frictionless collision sphere
  (`mu = 0`), which is how a ball rolling in any direction is simulated.
- **Sensors in Gazebo** (the world needs the `Sensors` system, already in `stairs.sdf`):

  | Sensor | Frame | ROS 2 topic | Model |
  |---|---|---|---|
  | Camera | `camera_optical_frame` | `/camera/image_raw`, `/camera/camera_info` | 640 × 480 at 30 Hz with the full field of view. v1.3 datasheet: focal length 3.60 mm, field of view 53.50° × 41.41°, so fx = fy = 634.8 px, cx = 320, cy = 240 (explicit intrinsics). Gaussian noise σ 0.007 (estimated). No distortion (the real camera calibration is in `stair_climber_bringup/config/camera_info/`) |
  | HC-SR04 | `ultrasonic_link` | `/front_distance` (`Range`), via `stair_climber_sim_sensors` | Grid of 15 × 15 rays (`gpu_lidar`) in the 15° cone, 15 Hz, from 2 cm to 4 m (datasheet). The `hc_sr04_sim` node turns it into the same `Range` as the real driver |

  `camera_link` and `ultrasonic_link` have +x where they look. The bridge is *lazy*: Gazebo only renders the camera
  while someone subscribes. The real camera has **fixed focus from 1 m to infinity** (datasheet): at 20 cm the image
  will be blurred unless the lens is refocused, and Gazebo does not simulate blur.
- **DS3225 servos** (60 g, against the 42-45 g of the Parallax):
  - `*_hip_servo_link` and `*_femur_servo_link`: 45 → 63 g. The inertia was scaled with the mass, because the DS3225
    is almost the same size as the Parallax (`estimado`).
  - `*_femur_link`: the tibia servo is inside the femur mesh. It becomes 82.75 g: the 22.75 g of the part plus a
    DS3225 modelled as a 20 × 40 × 40.5 mm block in the servo slot of the mesh. Combined inertia `estimado`; the right
    part's is the left one mirrored.
- **Lid:** the new head includes the lid in the mesh and in the mass, so `head_lid_link` was removed.
- **Colours:** legs in red. DAE meshes carry their own colour, which is the one RViz, Gazebo and the VS Code viewer
  use, so it was changed inside the legs' `.dae` files.
- **Total model mass:** 848 g, plus 100 g of ballast.
- With the new head, the base sits 2.9 mm lower relative to the hips. The rest pose and the climb emotes go down by
  those same 2.9 mm (see the `stair_climber_locomotion` README).

## 25 cm cube check (`tools/envelope/envelope_video.py`)

It must be repeated every time a mesh (STL/DAE), a joint limit or the rest pose changes. The script builds the URDF
with xacro, places the visual meshes with FK and checks, in every frame, whether any part leaves a 250 mm cube fixed to
`base_link`. It generates a video with:
- the parts that stick out, in red;
- the bounding box and how much sticks out on each face;
- the % of frames with the whole robot inside.

```bash
cd ~/calleja_ws && source install/setup.bash        # so xacro finds the package
python3 src/stair_climber/stair_climber_description/tools/envelope/envelope_video.py <mode> output.mp4 [--np 8]
# mode: plegado | erguido | diagonal   (python3 ... -h for help)
```

- **Modes:**
  - `plegado` (folded): folded pose (`--fold h f t` to try another), rest, sweeps, gait and climb (`climb_178`).
  - `erguido` (standing): the robot standing at its maximum height, with the upright cube resting on the floor.
  - `diagonal`: the same as `erguido`, with the cube rotated vertically to maximise the frames inside.
- **Requirements:** numpy, scipy, matplotlib, pyyaml and ffmpeg. It takes ≈ 2-3 min per video with 12 processes.
- **Data sources:**
  - it reads the URDF limits;
  - it reads the IK, the rest pose and the gait from the locomotion YAML, and the climb from
    `stair_climber_emotes.yaml`;
  - it computes the standing pose: the lowest reachable foot within the limits, with the coxa closed.
- It does not check collisions between parts or with the floor.
- Videos ("Vitruvian") and current results: [`docs/envolvente/`](../docs/envolvente/README.md).

## Still to verify

- **Phobos inertias:** they seem to be expressed in another frame. On the tibia, the largest moment is about its long
  axis. They should be recomputed from CAD.
- **Masses:** weigh the assembled robot. The masses of the head, sensors and casters come from the Phobos export; those
  of the tibia servos and the ballast position are estimated.
- **Height of the head relative to the hips** (z of the new head placement): estimated.
- **UBEC voltage:** it decides the DS3225 torque (2.40 N·m at 5 V, 2.75 N·m at 6.8 V).
- **Collisions:** they use the full visual meshes. Simplify them if they cause performance or contact problems.
- **Friction of the feet** and of the protrusions on the front face. The TPU sock uses Gazebo's default friction
  (μ = 1); a TPU-on-staircase value is missing.
- **Mass of the long tibia and the socks:** estimated (see above); weigh the printed parts.
