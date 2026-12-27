# stair_climber ("Calleja")

[![CI](https://github.com/JustoDario/stair_climber/actions/workflows/ci.yml/badge.svg)](https://github.com/JustoDario/stair_climber/actions/workflows/ci.yml)

Stair-climbing robot developed for the Mechatronics course (URJC). A legged robot (no wheels), at most
25 × 25 × 25 cm, that crawls on two legs dragging its head (flat bottom), avoids an obstacle on its own, finds the
first stair riser and climbs it. Software: ROS 2 Jazzy on a Raspberry Pi 3B, six DS3225 servos driven through a
PCA9685, a camera and an HC-SR04.

## Project results

The real robot climbing a whole flight of stairs in one continuous run, no hands and no restarts (GIF at ×36;
[video at ×12](docs/stair_climbing_videos/climb_03_full_staircase_x12.mp4?raw=true), with side and top shots at the end):

<img src="docs/gifs/real_climb_03_full_staircase.gif" alt="Calleja climbing a whole flight of stairs" width="240">

Single steps, close up (GIFs at ×6; full videos in
[`docs/stair_climbing_videos/`](docs/stair_climbing_videos/README.md)):

| Stair step ([video](docs/stair_climbing_videos/climb_01_stairs.mp4?raw=true)) | Wooden step, seen from above ([video](docs/stair_climbing_videos/climb_02_wooden_step.mp4?raw=true)) |
|---|---|
| <img src="docs/gifs/real_climb_01_stairs.gif" alt="Calleja climbing a stair step" width="240"> | <img src="docs/gifs/real_climb_02_wooden_step.gif" alt="Calleja climbing a wooden step" width="400"> |

What the robot does today:

- **Climbs a 178 mm step on the real robot** with the `climb_178_real` emote, tuned phase by phase with the climb
  tuner on the Lab III staircase (2026-12-18). In simulation `climb_178` climbs the first 3 steps of that staircase in
  5 of 5 runs.
- **Climbs a whole flight of stairs on the real robot in one continuous run** (about 8 steps,
  [video ×12](docs/stair_climbing_videos/climb_03_full_staircase_x12.mp4?raw=true)).
- **Crawls under teleoperation** with a gait tuned live on the real floor (gait tuner), and replays recorded expert
  teleoperations (macros `ev1`, `full_stairs`).
- **Avoids the obstacle and climbs on its own in simulation** (`stairclimber_vision`: sonar + camera, 3 steps in 5 of 5
  runs in Gazebo). On the real robot, autonomy has not yet completed a run.
- At the final demo (2026-12-21) the robot did **not** climb the whole staircase. Every trial, including the failed
  ones, is logged in [`docs/ensayos.md`](docs/ensayos.md).

Course deliverables: [technical report](docs_entregables/informe_tecnico/technical_report.pdf) and
[self-assessment](docs_entregables/autoevaluacion/self_assessment.pdf) (Spanish versions in each `spanish/` folder).

## Project status

Everything in the first rows is **verified in simulation** (Gazebo Harmonic) with the current model: new head with 2
ball casters on the front face, camera and HC-SR04, DS3225 servos at their 5 V torque (2.40 N·m), 100 g front
ballast and friction μ = 1. Gait and climbing run in open loop; only the autonomy uses the HC-SR04. Real robot: see
the last rows.

| Part | Status |
|---|---|
| Model (`stair_climber_description`) | New head (front casters, Raspberry Pi Camera v1.3, HC-SR04, sensors simulated in Gazebo), DS3225 servos, long tibia with a TPU sock (`foot:=normal\|large`). Mass ≈ 0.95 kg with the ballast; several masses are estimates |
| Crawling with teleop (`/cmd_vel`) | Forward ≈ 9 mm/s and backward ≈ 12 mm/s, straight (< 1°); turn in place ≈ 3.8°/s. Arcs turn less than requested |
| Climbing (`climb_178`) | Climbs the first 3 steps of the Lab III staircase (179/178/178 mm) in 5 of 5 runs (starting straight, turned 5° left or 10° right). Turned 10° left it does not square up against the riser and falls. **122 s per step** (the test asks for ≤ 1 min) |
| 25 cm cube | Folded it fits (242 × 214 × 125 mm). In the gait rest pose and standing it does not (the rule only applies at rest). An emote to fold/unfold is missing |
| Sensors | Camera v1.3 (datasheet intrinsics) and HC-SR04 simulated with the same topics as on the real robot (`/camera/*`, `/front_distance`); the HC-SR04 sees the riser, not the floor. Launch for the real sensors ready (`robot_sensors.launch.py`) |
| Autonomy (avoidance, riser and climb) | Fixed scenario (grey Ø 11 cm pipe, beige staircase). `stairclimber_vision` (sonar + camera, recommended): **goes around the pipe without touching it and climbs the 3 steps in 5 of 5 runs** (pipe centred, shifted ±8 cm, robot turned 10°), ≈ 2-2.3 min to the first climb and ≈ 8.5 min in total. After the first step it only goes straight and climbs (`straight_after_first_step`). `stairclimber_simple` (sonar only): 4.5-5.5 min to the climb; with the pipe shifted it touches it. Neither meets the one-minute limit of the test yet. In simulation |
| Real robot: bring-up | `robot.launch.py` with the PCA9685 hardware interface (`lsrc_hardware`) and the servo calibration GUI. **On the assembled robot (2026-12-16):** the 6 servos calibrated, **crawling with keyboard teleop**, the **HC-SR04** (`/front_distance` at 15 Hz, measures a wall at 27.6 cm correctly) and the **camera** (`camera_ros`, `/camera/image_raw` 640 × 480). Guide: [`docs/robot_real`](docs/robot_real/README.md). Pi network: prioritised Wi-Fi and `ssh root@calleja` from any network ([`docs/red_pi`](docs/red_pi/README.md)) |
| Real robot: climbing | `climb_178_real`, tuned phase by phase with the climb tuner on the Lab III staircase (2026-12-18): **climbs the staircase** (Justo). Expert teleoperation recorded and replayed as a macro (`ev1`): `DONE(2)` with both climbs right (2026-12-19). Not completed at the final demo (2026-12-21) |
| Real robot: autonomy | Ready on the Pi (`calleja auto`, camera at 5 fps). First run at home (2026-12-19): `FAILED` while side-stepping, the sonar saw something ahead |

Trial log: [`docs/ensayos.md`](docs/ensayos.md).

### Real robot: crawling with teleop (2026-12-16)

First crawl of the assembled robot, with the servos calibrated, on the workshop floor. `robot.launch.py` and
`teleop_twist_keyboard` run on the Raspberry Pi over SSH, with the same gait parameters as in simulation. Steps to
reproduce it: [`docs/robot_real/`](docs/robot_real/README.md).

<img src="docs/gifs/robot_real_gateo.gif" alt="Calleja crawling with teleop on the real robot" width="216">

GIF at ×4 with the 4 videos back to back: backward, forward, turn right and turn left. Real-speed videos
([`docs/videos/`](docs/videos/README.md#real-robot)): [backward](docs/videos/calleja_real_gateo_1.mp4),
[forward](docs/videos/calleja_real_gateo_2.mp4), [turn right](docs/videos/calleja_real_gateo_3.mp4) and
[turn left](docs/videos/calleja_real_gateo_4.mp4).

**With the new calibration (2026-12-17):** crawling with teleop after the servo post-calibration and after tuning the
gait live with the gait tuner. GIF at ×4; real-speed video (58 s):
[download](docs/videos/calleja_real_gait_calibrado.mp4?raw=true).

<img src="docs/gifs/robot_real_gait_calibrado.gif" alt="Calleja crawling with the tuned gait on the real robot" width="320">

### Simulation: Lab III staircase and motion showcase

| Climb: `climb_178` × 3 ([video ×4](docs/videos/calleja_escalera_lab3_178mm_x4.mp4)) | Showcase: forward, backward, turns, `lift_feet` and climb ([video ×4](docs/videos/calleja_showcase_movimientos_x4.mp4)) |
|---|---|
| ![Climbing 3 steps of the Lab III staircase](docs/gifs/subida_escalera_lab3.gif) | ![Motion showcase](docs/gifs/showcase_movimientos.gif) |

GIFs at ×8; the linked videos run at ×4 with better quality ([`docs/videos/`](docs/videos/README.md)).

### Autonomy: avoid the obstacle and climb (test 2 + test 1)

Current behaviour, `stairclimber_vision` (HC-SR04 + camera), 2026-12-16: it goes around the grey Ø 11 cm pipe without
touching it, faces the staircase and climbs the 3 steps, going straight after the first one (3 steps in 5 of 5 runs in
Gazebo). Left: Gazebo; right: the camera debug image, the state and the HC-SR04
([video ×8](docs/videos/calleja_autonomia_vision_x8.mp4)). Details in
[`stair_climber_manager`](stair_climber_manager/README.md).

![stairclimber_vision: goes around the pipe and climbs 3 steps](docs/gifs/autonomia_vision.gif)

Previous version, HC-SR04 only (`stairclimber_simple`, 2026-12-13), with the sensors in RViz:
[video ×8](docs/videos/calleja_autonomia_evasion_subida_x8.mp4) and [GIF](docs/gifs/autonomia_evasion_subida.gif).

### 25 cm cube ("Vitruvius")

The robot inside the 25 cm cube while it moves every joint. Whatever sticks out is shown in red.

**Folded → rest → sweeps → gait → climb** ([video](docs/envolvente/calleja_envolvente_plegado.mp4)):

![Vitruvius: folded pose and sweeps](docs/gifs/vitruvio_plegado.gif)

**Standing, cube on the diagonal** ([video](docs/envolvente/calleja_envolvente_diagonal.mp4); also
[standing with the cube straight](docs/envolvente/calleja_envolvente_erguido.mp4)):

![Vitruvius: standing on the diagonal](docs/gifs/vitruvio_erguido_diagonal.gif)

Results and how to regenerate them: [`docs/envolvente/`](docs/envolvente/README.md).

## Contents

| Folder | Description | Status |
|---------|-------------|--------|
| [`stair_climber_description/`](stair_climber_description/README.md) | ROS 2 package: xacro, meshes, `ros2_control` and RViz visualisation | v0.1 |
| [`stair_climber_bringup/`](stair_climber_bringup/README.md) | ROS 2 package: Gazebo simulation (world with a staircase, controllers), real-robot launch (servos via PCA9685, sensors) and servo calibration GUI | v0.1 |
| [`stair_climber_locomotion/`](stair_climber_locomotion/README.md) | ROS 2 package: crawling with `legged_servo_robot_control` (configuration, emotes and leg IK) and the phase-by-phase climb tuner (`climb_tuner`, `calleja climb`) | v0.1 |
| [`stair_climber_climb_tuner_gui/`](stair_climber_climb_tuner_gui/README.md) | ROS 2 package, laptop only: Qt GUI of the climb tuner with a digital twin in RViz | v0.1 |
| [`stair_climber_sim_sensors/`](stair_climber_sim_sensors/README.md) | ROS 2 package: simulated sensors with the same topics as the real drivers (HC-SR04 → `/front_distance`) | v0.1 |
| [`stair_climber_sensors/`](stair_climber_sensors/README.md) | ROS 2 package: sensors on the Raspberry Pi (HC-SR04 → `/front_distance`, `sensor_msgs/Range`) | v0.1 |
| [`stair_climber_leds/`](stair_climber_leds/README.md) | ROS 2 package: status LEDs of the robot | v0.1 |
| [`stair_climber_supervisor/`](stair_climber_supervisor/README.md) | ROS 2 package: robot health supervisor (sensors, servos, locomotion, network, Pi health and ROS nodes) on `/diagnostics` | v0.1 |
| [`controllers/`](controllers/README.md) | ROS 2 package `stair_climber_controllers`: the stair **controller tournament** (one folder per member, common evaluator, winner selection). Rules in [`controllers/TORNEO.md`](controllers/TORNEO.md) and summary in [`docs/torneo/controller_tournament.pdf`](docs/torneo/controller_tournament.pdf) | v0.1 |
| [`stair_climber_macro/`](stair_climber_macro/README.md) | ROS 2 package: record an expert teleoperation (crawling + climbing) with `calleja grabar` and replay it segment by segment, watching the robot, with `calleja play` | v0.1 |
| [`stair_climber_manager/`](stair_climber_manager/README.md) | ROS 2 package: high-level behaviour (avoid the obstacle, find the riser and climb): `stairclimber_vision` (sonar + camera) and `stairclimber_simple` (sonar only) | v0.2 |
| [`stair_climber_vision/`](stair_climber_vision/README.md) | ROS 2 package: vision with OpenCV (task 6). Publishes the angle to the staircase normal (`/vision/stairs/angle`) and the obstacle bearing (`/vision/obstacle/angle`) | v0.1 |
| `thirdparty.repos` | Dependencies built from source: `legged_servo_robot_control` (gait and servo hardware interface) and `camera_ros` (camera driver) | — |
| `simulacion/` | Early PyBullet simulation (not a ROS package) | Legacy, replaced by Gazebo |
| [`cad/`](cad/README.md) | CAD of the printed parts: head, lid and camera cover (STEP, **STL to print**, drawings with dimensions and screws) and legs (STL), with the print settings | — |
| [`docs_entregables/`](docs_entregables/informe_tecnico/README.md) | Course deliverables: [technical report](docs_entregables/informe_tecnico/technical_report.pdf) and [self-assessment](docs_entregables/autoevaluacion/self_assessment.pdf) (LaTeX sources and PDFs; Spanish originals in `spanish/`) | — |
| `docs/` | Contribution log, trial log and report material | — |
| [`docs/stair_climbing_videos/`](docs/stair_climbing_videos/README.md) | **Videos of the real robot climbing** | — |
| [`docs/bom.md`](docs/bom.md) | Bill of materials (BOM): what the robot carries, what for and where it was bought | — |
| [`docs/envolvente/`](docs/envolvente/README.md) | Videos of the 25 cm cube check and how to regenerate them | — |
| [`docs/robot_real/`](docs/robot_real/README.md) | **Real robot step by step:** build on the Pi, calibrate the servos (with GUI screenshots), start and teleoperate | — |
| [`docs/cableado/`](docs/cableado/README.md) | Electrical assembly: power and signal diagrams, Raspberry Pi 3B pins and PCA9685 channels | — |
| [`docs/red_pi/`](docs/red_pi/README.md) | Raspberry Pi network: prioritised Wi-Fi (workshop, hotspot, eduroam), SSH from any network with Tailscale (`ssh root@calleja`) and setup scripts | — |
| [`docs/videos/`](docs/videos/README.md) | Simulation and early real-robot videos (GIFs in `docs/gifs/`) | — |
| [`docs/contexto/calleja_context.pdf`](docs/contexto/calleja_context.pdf) | Project context PDF (locomotion and climbing, with figures) and its generator | v1.3 |
| [`tasks.pdf`](tasks.pdf) | Team task sheet (its generator is in `docs/tareas/`) | v1.1 |
| `spanish/`, `*/spanish/` | Original Spanish editions of every PDF (the English ones are the main ones) | — |

## Installation

### On the PC (simulation and development)

Requirements: Ubuntu 24.04, [ROS 2 Jazzy](https://docs.ros.org/en/jazzy/Installation.html) and Gazebo Harmonic
(installed with `ros-jazzy-ros-gz`).

```bash
mkdir -p ~/calleja_ws/src && cd ~/calleja_ws/src
git clone git@github.com:JustoDario/stair_climber.git
vcs import < stair_climber/thirdparty.repos   # sudo apt install python3-vcstool
cd ~/calleja_ws
rosdep update
rosdep install --from-paths src --ignore-src -y
colcon build --symlink-install
source install/setup.bash
```

If `rosdep` or `apt` say `Unable to locate package ros-jazzy-...`, the ROS 2 apt repository is disabled (it happens
after upgrading Ubuntu). Add it again as in the
[ROS 2 installation](https://docs.ros.org/en/jazzy/Installation/Ubuntu-Install-Debs.html). To build on the PC without
it, `camera_ros` also works with Ubuntu's libcamera: `sudo apt install libcamera-dev`.

### On the Raspberry Pi (real robot)

The Raspberry Pi 3B runs Ubuntu 24.04 and ROS 2 Jazzy, like the PC. The steps, in order:

**0. Network and SSH.** The Pi joins Wi-Fi on its own (RoboTech workshop, hotspot or eduroam) and you log in from the
laptop with `ssh root@calleja` even on different networks (Tailscale). How to log in, how to give another laptop
access, maintenance and tests: **[`docs/red_pi/`](docs/red_pi/README.md)**.

**1. Workspace.** The same as on the PC, but without Gazebo or RViz, which the Raspberry Pi does not need:

```bash
mkdir -p ~/calleja_ws/src && cd ~/calleja_ws/src
git clone https://github.com/JustoDario/stair_climber.git
vcs import < stair_climber/thirdparty.repos
cd ~/calleja_ws
rosdep update
rosdep install --from-paths src --ignore-src -y \
  --skip-keys "gz_ros2_control ros_gz_bridge ros_gz_sim rviz2 joint_state_publisher_gui"
# 1 GB of RAM: build one package at a time so it does not run out of memory (slow)
MAKEFLAGS=-j1 colcon build --symlink-install --parallel-workers 1
source install/setup.bash
```

If the build stops with `Killed` or `c++: fatal error: Killed signal`, it ran out of memory. Add 2 GB of swap once and
build again:

```bash
sudo fallocate -l 2G /swapfile && sudo chmod 600 /swapfile && sudo mkswap /swapfile && sudo swapon /swapfile
echo '/swapfile none swap sw 0 0' | sudo tee -a /etc/fstab
```

**1b. libcamera for the camera.** The `libcamera` from the `ros-jazzy-libcamera` package (0.8.0) does not work on the
Pi: the signature of its IPA module `ipa_rpi_vc4.so` is not valid (probably because the package is stripped after
signing), so libcamera runs it isolated in another process, and that process crashes when capture starts (`A list of
V4L2 controls requires a ControlInfoMap`, `Call timeout!`): `camera_ros` starts but publishes no images. libcamera
0.8.0 is built on the Pi, with only the Pi 3 parts, in a separate workspace, with
[`stair_climber_bringup/tools/build_libcamera_pi.sh`](stair_climber_bringup/tools/build_libcamera_pi.sh) (installs the
build dependencies, downloads, builds and installs into `~/libcamera_ws`; ≈ 50 min with `-j2` on the Pi 3B, measured on
2026-12-16; it can be re-run without rebuilding what is already built):

```bash
~/calleja_ws/src/stair_climber/stair_climber_bringup/tools/build_libcamera_pi.sh
```

The script checks that the IPAs are signed (`IPA modules signed with` in the meson configuration). Before launching
the robot, after `/opt/ros/jazzy/setup.bash` and the workspace: `source ~/libcamera_ws/setup.bash`. It is the same
version, so `camera_ros` (from `thirdparty.repos` or the `ros-jazzy-camera-ros` package) does not need rebuilding.
Check: `LIBCAMERA_LOG_LEVELS=IPAManager:0 ros2 run camera_ros camera_node` says `signature is valid`. The camera is
detected at boot (`camera_auto_detect=1` in `/boot/firmware/config.txt`); plug the cable in with the Pi off.

**2. Permissions** (log out and back in afterwards):

- **I2C (PCA9685):** `sudo usermod -aG i2c $USER`. Check that `/dev/i2c-1` exists (`ls /dev/i2c-1`). If it does not,
  add `dtparam=i2c_arm=on` to `/boot/firmware/config.txt` and reboot. `i2cdetect -y 1` (package `i2c-tools`) must show
  the PCA9685 at `40`.
- **GPIO (HC-SR04 and LEDs):** see "Permissions" in [`stair_climber_sensors`](stair_climber_sensors/README.md).
- **Real time (optional):** without this permission, `ros2_control` warns that it cannot use real-time priority and
  works anyway, with less determinism. To grant it, following the `ros2_control` documentation:
  `sudo addgroup realtime && sudo usermod -aG realtime $USER`, and in `/etc/security/limits.conf`:
  `@realtime soft rtprio 99`, `@realtime hard rtprio 99`, `@realtime soft memlock 102400` and
  `@realtime hard memlock 102400`.

**3. Wiring.** Visual step-by-step guide (power, Raspberry Pi pins, servos on the PCA9685, sensor, button and LEDs, and
the checklist before plugging in the battery): **[`docs/cableado/`](docs/cableado/README.md)**.

[![Raspberry Pi 3B pins](docs/cableado/gpio_rpi3b.png)](docs/cableado/README.md)

Summary:

- **Servos:** to the PCA9685, on the channels in
  [`stair_climber_description/config/servos.yaml`](stair_climber_description/config/servos.yaml):
  - channels 0-2: right hip, femur and tibia;
  - channels 3-5: the left ones (team assembly, 2026-12-16).

  The pulse range is provisional. If you plug the servos in a different order, change `channel` in the YAML before
  calibrating. The DS3225 are powered from the UBEC, never straight from the 2S battery.
- **HC-SR04:** see "Wiring" in [`stair_climber_sensors`](stair_climber_sensors/README.md). Echo goes through a voltage
  divider.
- **Camera:** ribbon cable to the CSI connector.

**4. Calibrate and mount the servos (after wiring, before the first start).** Guide with a screenshot of every screen:
**[`docs/robot_real/`](docs/robot_real/README.md#4-calibrate-the-servos)**. Put the robot on a stand with the legs in
the air:

```bash
ros2 launch stair_climber_bringup servo_calibration.launch.py
```

The GUI sets every servo to 90° and goes servo by servo:

1. mount the horn as in the picture;
2. check the direction of rotation;
3. adjust the offset;
4. check the travel.

[![Calibration step 1: mount the horn](docs/robot_real/img/calibracion_01_montaje.png)](docs/robot_real/README.md#4-calibrate-the-servos)

At the end it saves the offsets and directions to `servos.yaml`: commit it, because it is the calibration of **this**
robot.

- **Display:** the Raspberry Pi runs Ubuntu Server, with no desktop. Connect from the laptop with `ssh -X root@calleja`
  ([Pi network](docs/red_pi/README.md)) and run the same command there: the window opens on the laptop and the YAML
  is saved on the Pi. The Pi needs `sudo apt install xauth` once. If X11 over SSH does not work, launch the robot on
  the Pi (`gui:=false`) and the GUI on the laptop (`robot:=false`).
- **Without the Raspberry Pi:** with an Arduino Mega 2560 connected to the laptop over USB, using
  `servo_calibration_arduino.launch.py`. See the
  [PDF of the Mega setup](docs/cableado/arduino_mega_calibration.pdf).
- Detailed steps in [`stair_climber_bringup`](stair_climber_bringup/README.md#servo-calibration-real-robot).
- Repeat the calibration if you remove a horn or change a servo.

**5. Start the robot and teleoperate:** see "Usage → 5. Real robot" and [`docs/robot_real/`](docs/robot_real/README.md).
To check all of this on the PC without hardware, use `dry_run:=true` in both launch files.

## Usage

```bash
# Show the model in RViz and move the joints with sliders
ros2 launch stair_climber_description robot_state_publisher.launch.py
```

### 1. Launch the simulation (Gazebo with GUI + robot + controllers + gait)

```bash
# Terminal 1 (takes ≈ 30 s)
ros2 launch stair_climber_bringup simulation.launch.py
```

- The defaults are the calibrated values: `servo_effort:=2.40` (DS3225 torque at 5 V, in N·m) and
  `front_ballast_kg:=0.1` (100 g of ballast on the front wall of the head; the climb needs it).
- By default the robot spawns with its front (the casters) 20 cm from the measured Lab III staircase, with
  178-179 mm risers (emote `climb_178`). At `y = 2.0` there is a test staircase with 150 mm risers (emote
  `climb_150`).
- Sensors (the same topics as on the real robot; see [`stair_climber_sim_sensors`](stair_climber_sim_sensors/README.md)):
  the camera publishes on `/camera/image_raw` and `/camera/camera_info`, and the HC-SR04 on `/front_distance`
  (`sensor_msgs/Range`). `sensors:=false` does not launch the simulated ultrasonic node.
- `foot:=normal` (default) or `foot:=large`: TPU sock of the long tibia. Gait and climb are calibrated with the normal
  one.
- Other arguments:
  - `gui:=false`: no window;
  - `x:= y:= yaw:=`: initial pose;
  - `locomotion:=false`: Gazebo and controllers only.

  Full list in the [`stair_climber_bringup`](stair_climber_bringup/README.md) README.

### 2. Teleoperate with the keyboard

```bash
# Terminal 2 (with the workspace sourced)
ros2 run teleop_twist_keyboard teleop_twist_keyboard
```

| Key | Motion (simulation, 2026-12-13, new head and DS3225) |
|---|---|
| `i` | Forward, straight (≈ 9 mm/s, 0.7° drift in 20 s) |
| `,` | Backward, straight (≈ 12 mm/s, < 1° drift in 18 s) |
| `j` / `l` | Turn in place left / right (≈ 3.8°/s) |
| `u` / `o` | Forward along an arc (turns ≈ 3 times less than requested) |
| `k` or release | Stop (back to rest 0.6 s after the last key) |

- `q`/`z` do not change the speed: the gait uses the parameters of the locomotion YAML.
- Without a keyboard: `ros2 topic pub -r 10 /cmd_vel geometry_msgs/msg/Twist "{linear: {x: 0.05}}"`.

### 3. Try the stair climb live (emote `climb_178`)

```bash
# Terminal 1: robot (casters) ≈ 14 cm from the Lab III staircase (178-179 mm)
ros2 launch stair_climber_bringup simulation.launch.py x:=0.30

# Terminal 2: one step per goal (≈ 122 s each); the loop climbs the first 3 steps
for i in 1 2 3; do
  ros2 action send_goal --feedback /stair_climber/execute_emote lsrc_interfaces/action/ExecuteEmote "{emote_name: climb_178}"
done
```

For the 150 mm test staircase: `x:=0.30 y:=2.0` in the launch and `climb_150` as the emote.

- The emote walks up to the riser on its own, squares up against it and climbs. It starts well from up to ≈ 250 mm
  from the riser, straight or turned up to 10° to the right; turned to the left, only up to ≈ 5° (the casters roll
  along the riser and do not always square it). If you bring the robot closer with the keyboard, leave it straight.
- While an emote runs, the keyboard has no effect.
- Phases, results and limitations: [`stair_climber_locomotion`](stair_climber_locomotion/README.md) README.
- **Real robot:** `climb_178` does not climb on the real robot (2026-12-17). The climb is tuned phase by phase with the
  climb tuner (`calleja climb` + [`stair_climber_climb_tuner_gui`](stair_climber_climb_tuner_gui/README.md)) and saved
  as the `climb_178_real` emote.

### 4. Autonomy: avoid the obstacle and climb

Two behaviours: `stairclimber_vision` (sonar + camera, recommended) and `stairclimber_simple` (sonar only).

```bash
# Terminal 1: Lab III staircase, robot 20 cm from the riser, grey 11 x 50 cm pipe in front, and the behaviour
ros2 launch stair_climber_bringup autonomy_simulation.launch.py behavior:=vision   # or behavior:=simple (default)

# Terminal 2 (optional): behaviour state, what the camera sees, and sensors in RViz
ros2 topic echo /calleja/behavior_state            # manager state (vision or simple)
ros2 run rqt_image_view rqt_image_view /vision/debug_image
rviz2 -d $(ros2 pkg prefix stair_climber_bringup)/share/stair_climber_bringup/rviz/sensors.rviz --ros-args -p use_sim_time:=true
```

- Side to go around: `avoid_side:=right|left` (and `auto` with `vision`, the default: the side opposite to where the
  pipe is shifted).
- Pipe size and position: `obstacle_diameter:=` `obstacle_height:=` `obstacle_x:=` `obstacle_y:=`; robot pose:
  `x:=` `y:=` `yaw:=`.
- States and parameters in [`stair_climber_manager`](stair_climber_manager/README.md).

#### Autonomy with the camera (`stairclimber_vision`)

![stairclimber_vision: goes around the pipe and climbs 3 steps](docs/gifs/autonomia_vision.gif)

[Full video (×8)](docs/videos/calleja_autonomia_vision_x8.mp4), current version (2026-12-16): left, Gazebo; right,
what the robot camera sees with the detections and the behaviour state. Grey Ø 11 cm pipe centred and a beige
staircase (the real colours). It goes around the pipe without touching it, sends the first climb ≈ 130 s after
starting and climbs the 3 steps (`DONE` ≈ 510 s after starting).

Besides the HC-SR04, it uses the angles that [`stair_climber_vision`](stair_climber_vision/README.md) extracts from the
camera: the pipe bearing (to decide which side to go around and how far) and the staircase angle (to face it).
Compared with `stairclimber_simple` in Gazebo (2026-12-16, time to the first climb):

| Case | `stairclimber_simple` | `stairclimber_vision` |
|---|---|---|
| Pipe centred | 325 s to the climb | 127 s |
| Pipe 8 cm to one side | Touches it and stops (tested with the pipe on the left) | 120-137 s, without touching it, on the free side (tested on both sides) |
| Robot turned 10° | 261 s | 138 s |

- **Improvement:** ≈ 2-2.5 times faster, it knows where the pipe is and reaches the riser with its heading corrected.
- **Progress on 2026-12-16:**
  - Erik's new vision (PRs #5-#7): a single node that measures with both robot poses, without the false obstacle at
    the foot of the riser, with the real pipe and colours in the simulation.
  - **Simplification after the first step** (`straight_after_first_step`, default): the hard decisions (going around
    the pipe and facing the staircase) are only taken on the floor. After that it is enough to go straight and send
    `climb_178`, which pushes the head against the riser and squares the robot on its own. Turning on the tread
    (≈ 29 cm) was what made it fall. Result, one at a time: **3 steps in 5 of 5** (before, 4 of 5).
  - Before each climb the gait stops for 1 s, and a `climb_178` that ends in < 30 s does not count as a step: this
    avoids a false `DONE` seen in Gazebo.
- **Not solved:** the one-minute limit of the test (the gait runs at ≈ 1 cm/s). Without an IMU, the node does not know
  whether the robot has fallen.
- In Gazebo the robot rests in two poses (nose up/down) that change the camera angles: the vision node measures each
  image with both and the behaviour chooses. Details in [`stair_climber_manager`](stair_climber_manager/README.md) and
  trials in [`docs/ensayos.md`](docs/ensayos.md).

### 5. Real robot: calibrate, start and teleoperate

Full guide: **[`docs/robot_real/`](docs/robot_real/README.md)**. On the Pi everything is launched with the `calleja`
command ([`stair_climber_bringup/robot/`](stair_climber_bringup/robot/README.md)); first of all, `calleja busy` (several
people use the Pi). To log in to the Pi: [`docs/red_pi/ACCESO.md`](docs/red_pi/ACCESO.md).

There are three calibrations, in this order. All three are saved in the repo and the Pi reads them without rebuilding:

| Calibration | What it corrects | Where it is saved | When to repeat it |
|---|---|---|---|
| 1. Assembly | Zero and direction of each servo | `stair_climber_description/config/servos.yaml` | When mounting or removing a horn |
| 2. Post-calibration (ranges + fine tuning) | Real travel of each servo, and both feet reaching the same point | `stair_climber_description/config/servo_ranges.yaml` | After assembly, or if one leg does not go down like the other |
| 3. Gait | How it crawls on the real floor (slipping, speed, heading) | `stair_climber_locomotion/config/stair_climber_gait_real.yaml` | When changing floors or after 1-2 |

The GUIs run on the laptop (with RViz, which the Pi cannot run). On the laptop, before each one:

```bash
cd ~/calleja_ws && source install/setup.bash
unset ROS_LOCALHOST_ONLY; export ROS_DOMAIN_ID=42 ROS_STATIC_PEERS=<Tailscale IP of the Pi>
```

**1. Assembly** (robot on a stand, legs in the air): `ssh -X root@calleja` and
`ros2 launch stair_climber_bringup servo_calibration.launch.py` (with `calleja stop` first). Details and screenshots in
[`docs/robot_real/`](docs/robot_real/README.md).

**2. Post-calibration** ([details](stair_climber_bringup/README.md#servo-post-calibration-real-robot)):

```bash
calleja calib                                                                     # on the Pi
ros2 launch stair_climber_bringup servo_post_calibration.launch.py robot:=false   # on the laptop
```

- *Tab 1, ranges* (robot on a stand): for each servo, lower the pulse with the µs buttons to its real end stop (or
  until it buzzes), move the RViz twin (semi-transparent) until its leg looks like the real one, and the same towards
  the other end stop. The GUI checks the centre. Those end stops become the URDF limits, also in simulation.
  **Space = STOP** (all at 1500 µs); RELEASE leaves the servos without torque.

  ![Post-calibration: ranges servo by servo and digital twin in RViz](docs/robot_real/img/gui_rangos.png)

- *Tab 2, fine tuning* (head resting on a table): each pose takes both feet to the same point with the IK. If one
  foot touches first or ends up different, correct the right servo with ±0.2° / ±1° and check the other poses. When
  done, "Save fine tuning".

  ![Post-calibration: fine tuning with both feet at the same point](docs/robot_real/img/gui_pies.png)

  (Screenshots with `fake:=true`: the grey robot is a fake robot with made-up errors, to try the GUI without the robot.)

- The GUI saves to the laptop's repo. Copy it to the Pi:
  `scp stair_climber_description/config/servo_ranges.yaml root@calleja:/root/calleja_ws/src/stair_climber/stair_climber_description/config/`

**3. Gait** ([details](stair_climber_locomotion/README.md#tuning-the-gait-on-the-real-robot-gait-tuner)), with the
robot on the floor where it will work:

```bash
calleja stop; calleja tune                                                        # on the Pi
ros2 launch stair_climber_locomotion gait_tuner_gui.launch.py robot_ip:=<Tailscale IP of the Pi>   # on the laptop
```

![Gait tuner: the robot repeats the motion and every change is applied on the next step](docs/robot_real/img/gui_gait.png)

How to tune it:

1. Press `1` (Forward): the robot crawls non-stop. **Space** stops it; if the GUI closes or the network drops, it
   stops on its own within 1 s.
2. **If the feet slip**, lower the pose (*Feet: height (z)* more negative: more load on the feet) or shorten the
   *Step length*.
3. **To go faster**, raise the *Frequency* little by little (max 2 Hz). If the robot advances less with more frequency,
   the feet slip or the servos cannot keep up: go back. Robot warnings show up at the bottom.
4. **If it drifts**, increase the *Step scale* of the leg that falls short (+ = longer steps).
5. *Step height*: just enough for the foot not to drag during the swing.
6. Repeat with `2`, `3` and `4` (backward and turns): each motion has its own parameters.
7. **Save (Ctrl+S)**: the Pi writes it to its repo and the GUI to the laptop's. Commit the laptop's copy.

Result with the 2026-12-17 calibration (GIF at ×4; [video](docs/videos/calleja_real_gait_calibrado.mp4?raw=true)):

<img src="docs/gifs/robot_real_gait_calibrado.gif" alt="Crawling with the tuned gait" width="320">

**Start and teleoperate** (two SSH terminals on the Pi):

```bash
calleja start sensors:=false     # terminal 1: servos + controllers + gait (without sensors: starts faster)
calleja teleop                   # terminal 2: i forward, , backward, j/l turn, k stop, q/z speed
calleja emote climb_178_real     # terminal 2, after leaving teleop: climb one step (robot facing the riser)
calleja stop                     # when done
```

On start, the servos jump **at once** to the crawling pose: robot on the floor and held. If teleop stops sending
commands for 0.6 s (for example, the SSH session drops), the robot stops.

**Recorded expert teleoperation (macros):** `calleja grabar <name>` records a teleoperation (crawling + emotes) and
`calleja play <name>` replays it segment by segment, with `calleja play stop` as the brake. See
[`stair_climber_macro`](stair_climber_macro/README.md).

Autonomy with the camera on the real robot runs with `real_robot:=true` (rest pose of the real robot: body flat on
the floor, camera 3° down; see [the camera calibration](stair_climber_bringup/tools/calibracion_camara/README.md)).
The autonomy turning and forward speeds are still the ones measured in simulation: they must be measured again on the
real robot (see [`stair_climber_manager`](stair_climber_manager/README.md)).

### 6. Check the 25 cm cube (when a mesh or a limit changes)

```bash
cd ~/calleja_ws && source install/setup.bash
python3 src/stair_climber/stair_climber_description/tools/envelope/envelope_video.py diagonal envolvente_diagonal.mp4
```

It renders a video with the robot inside the cube. Parts that stick out are shown in red, together with how much they
stick out and the % of frames inside. Modes and current results in [`docs/envolvente/`](docs/envolvente/README.md).

## Contributing

**Controller tournament (17-20 Dec 2026):** each member developed their own climbing or autonomy controller in
`controllers/<person>/`, evaluated with `controllers/torneo/evaluar.py`. Rules, contract, metrics and schedule in
[`controllers/TORNEO.md`](controllers/TORNEO.md).

Read [CONTRIBUTING.md](CONTRIBUTING.md) before your first PR: branch flow, mandatory documentation in the READMEs, use of
AI agents and the CI that runs on every PR.

If you use an AI agent (Claude Code or another), the full project context is in [CLAUDE.md](CLAUDE.md): goals,
hardware, current state and known model issues.
