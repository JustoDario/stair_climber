# stair_climber_bringup

Launch files, Gazebo worlds and configuration to run Calleja in simulation (Gazebo Harmonic + `gz_ros2_control`) and
on the real robot (Raspberry Pi + PCA9685), plus the servo calibration GUIs.

## Usage

```bash
# Everything: Gazebo + robot + controllers + crawl locomotion (stair_climber_locomotion).
# The defaults are the calibrated values (servo_effort 2.40 N m, front_ballast_kg 0.1)
ros2 launch stair_climber_bringup simulation.launch.py
# Lab III stairs (default, 178-179 mm risers): emote climb_178 with x:=0.30. foot:=normal|large picks the TPU sock.
# Test stairs (3 x 150 mm, y = 2 m) for the climb emote climb_150: x:=0.30 y:=2.0
#   (see the root README, "Try the stair climb live")
# Useful arguments: gui:=false (headless)  rviz:=true  world:=stairs  x:=0.242 y:=0.0 z:=0.06 yaw:=0.0
# use_casters:=true (ball casters on the front face of the head; false only to compare)
# servo_effort:=2.40 (N m, DS3225 datasheet at 5 V). Use e.g. 5.0 to study a motion without torque saturation
# front_ballast_kg:=0.1 (100 g against the front wall of the head, Justo; the climb needs it)
# locomotion:=false (only Gazebo and the controllers, e.g. to send trajectories by hand)
# sensors:=false (do not start the simulated HC-SR04 node, stair_climber_sim_sensors)

# Test 2 + test 1 (autonomy): Lab III stairs + grey tube of 11 x 50 cm in front of the robot + the behaviour of
# stair_climber_manager: behavior:=simple (stairclimber_simple, sonar only, default) or behavior:=vision
# (stairclimber_vision + stair_vision_node). Args: obstacle_diameter:= obstacle_height:= obstacle_x:= obstacle_y:=
# obstacle_static:=false (0.5 kg tube that moves if touched) avoid_side:=right|left|auto manager:=false gui:=false
ros2 launch stair_climber_bringup autonomy_simulation.launch.py behavior:=vision

# Real robot (Raspberry Pi): ros2_control with the PCA9685 servos + controllers + crawl + sensors.
# dry_run:=true (no I2C, to test on a PC)  locomotion:=false  sensors:=false  servo_config:=<yaml>
# The crawl uses the real-robot gait (stair_climber_locomotion/config/stair_climber_gait_real.yaml).
# gait_tuning:=true: gait_tuner instead of the crawl, to tune that gait live (on the Pi: `calleja tune`;
# GUI on the laptop: see "Tuning the gait on the real robot" in the stair_climber_locomotion README)
# On the Pi, always through the calleja launcher (robot/README.md), not by hand
ros2 launch stair_climber_bringup robot.launch.py

# Servo calibration of the real robot (GUI). See "Servo calibration (real robot)"
ros2 launch stair_climber_bringup servo_calibration.launch.py

# Real robot sensors (camera_ros + HC-SR04 driver, same topics as the simulation)
ros2 launch stair_climber_bringup robot_sensors.launch.py

# Drive the crawl with the keyboard
ros2 run teleop_twist_keyboard teleop_twist_keyboard

# Or in two terminals
ros2 launch stair_climber_bringup robot_gazebo.launch.py
ros2 launch stair_climber_bringup robot_controllers.launch.py
```

Moving the legs by hand (with `locomotion:=false`; example: a "push" from the initial pose by opening the tibias, 2 s):

```bash
ros2 action send_goal /legs_controller/follow_joint_trajectory control_msgs/action/FollowJointTrajectory \
"{trajectory: {joint_names: [left_hip_joint, left_femur_joint, left_tibia_joint, right_hip_joint, right_femur_joint, right_tibia_joint],
  points: [{positions: [1.5708, 1.51356, 1.5, 1.5708, 1.62803, 1.64159], time_from_start: {sec: 2}}]}}"
```

## Contents

| File | Description |
|---------|-------------|
| `launch/simulation.launch.py` | Includes `robot_gazebo`, `robot_controllers` and (if `locomotion:=true`, the default) the crawl from `stair_climber_locomotion`. The spawners wait (up to 60 s) for the `controller_manager` |
| `launch/autonomy_simulation.launch.py` | Test 2 scenario: includes `simulation.launch.py` with the robot 20 cm from the first riser, creates the obstacle (grey tube of `obstacle_diameter` × `obstacle_height`, by default 0.11 × 0.50 m: team's diameter (2026-12-16), estimated height; centred at x = 0.40) and launches the behaviour from [`stair_climber_manager`](../stair_climber_manager/README.md): `behavior:=simple` (`stairclimber_simple`, the default) or `behavior:=vision` (`stairclimber_vision` with the vision nodes) |
| `rviz/sensors.rviz` | RViz with the model, the HC-SR04 cone (`/front_distance`) and the camera image: `rviz2 -d $(ros2 pkg prefix stair_climber_bringup)/share/stair_climber_bringup/rviz/sensors.rviz --ros-args -p use_sim_time:=true` |
| `launch/robot_gazebo.launch.py` | Gazebo (server and optional GUI), `robot_state_publisher`, robot spawn, bridge and optional RViz |
| `launch/robot_controllers.launch.py` | Spawners for `joint_state_broadcaster` and `legs_controller` |
| `config/stair_climber_bridge.yaml` | Gazebo → ROS bridge: `/clock`, the camera (`/camera/image_raw`, `/camera/camera_info`) and the HC-SR04 ray grid (`/ultrasonic/sim_points`, internal: used by `hc_sr04_sim`). The sensors are *lazy*: Gazebo only renders the camera if someone subscribes |
| `launch/robot.launch.py` | **Real robot:** `robot_state_publisher` with `hardware:=real`, `ros2_control_node` with `lsrc_hardware/Pca9685SystemHardware`, `joint_state_broadcaster` + `legs_controller` (or `controller:=legs_position_controller`), the crawl (`locomotion:=`) and the sensors (`sensors:=`). Arguments: `dry_run:=` `servo_config:=` `calibration_mode:=` |
| `launch/servo_calibration.launch.py` | **Real robot:** `robot.launch.py` in calibration mode (no offsets, every servo at 90°, `legs_position_controller`) + the `servo_calibration` GUI. Arguments: `dry_run:=` `servo_config:=`, and `robot:=false` / `gui:=false` to run the GUI and the robot on different computers |
| `launch/servo_calibration_arduino.launch.py` | **Without the Raspberry Pi:** only the GUI, which sends the pulses over USB serial to an Arduino Mega running `calleja_pca9685_slave`. Arguments: `port:=` (default `/dev/ttyUSB0`) and `servo_config:=` |
| `arduino/calleja_pca9685_slave/` | Sketch for the Arduino Mega 2560: serial slave that drives the PCA9685 over I2C exactly like `lsrc_hardware` |
| `src/servo_calibration.cpp` | Calibration GUI (C++, Qt5): mounting, direction of rotation, offset and travel of each servo; writes `offset_rad` and `inverted` to `servo_config` |
| `calibration/images/` | GUI images (URDF renders) and `poses.yaml` (angles of each image, the ones the GUI sends). Regenerated with `tools/render_calibration_images.py` when a mesh, an origin or a limit changes |
| `launch/robot_sensors.launch.py` | **Real robot:** camera driver (`camera_ros`, 640 × 480, sensor mode `1296:972` for the full field of view, `frame_id` `camera_optical_frame`) and HC-SR04 driver (`stair_climber_sensors`). Same topics as the simulation. The camera is mounted upside down in the head: `camera_orientation:=180` (default) rotates the image in the sensor itself, without spending CPU. Camera at 5 fps (`FrameDurationLimits`). Arguments: `camera:=` `ultrasonic:=` `camera_info_url:=` `camera_orientation:=` (0, 90, 180 or 270). Needs `camera_ros` and `stair_climber_sensors` on the Raspberry Pi |
| `launch/servo_post_calibration.launch.py` | **Real robot:** servo post-calibration (real ranges → URDF limits, and fine tuning with both feet at the same point). GUI and twin on the laptop; `fake:=true` to try it without the robot. See [below](#servo-post-calibration-real-robot) |
| `launch/calleja_status.launch.py` | **Real robot:** `robot_supervisor` + `status_leds`, always on. Launched by the `calleja-status` service at Pi power-on, not by hand. See [`robot/`](robot/README.md#supervisor-and-leds-always-on-calleja-status) |
| `robot/` | **On the Raspberry Pi:** the `calleja` launcher (`start`, `stop`, `status`, `check`, `teleop`, `emote`, `bag`, `auto`, `grabar`, `play`...). It is the only way to start the real robot: systemd service `calleja-robot` with a single instance, environment with the Pi's libcamera last and checked with `ldd`, rosbag without the raw image. Installed with `robot/install.sh`. See [`robot/README.md`](robot/README.md) |
| `tools/build_libcamera_pi.sh` | **On the Raspberry Pi:** installs the dependencies and builds libcamera 0.8.0 with only `rpi/vc4` and signed IPAs, into `~/libcamera_ws`. Without it `camera_ros` publishes no images (the IPA of `ros-jazzy-libcamera` has a broken signature and crashes). Then: `source ~/libcamera_ws/setup.bash` after the ROS one. ≈ 50 min on the Pi 3B. See step 1b of the [main README](../README.md#on-the-raspberry-pi-real-robot) |
| `tools/medir_gateo/` | **On the Raspberry Pi:** measures with the HC-SR04 the crawling speeds (and the turn rate) used by the autonomy. See its [README](tools/medir_gateo/README.md) |
| `tools/recursos_pi/` | **On the Raspberry Pi:** `medir.py` (CPU, RAM, temperature and processes while something runs) and `optimizar_pi.sh` (turns off the services the robot does not use; `--revert` undoes it). See its [README](tools/recursos_pi/README.md) and the [resources report](../docs/robot_real/recursos_pi/README.md) |
| `config/camera_info/rpi_camera_v13.yaml` | **Real** calibration of the robot camera (2026-12-16, RMS 0.17 px): intrinsics and `plumb_bob` distortion. Gazebo still uses the datasheet nominal values |
| `tools/calibracion_camara/` | **Real robot:** camera calibration (intrinsics) and measurement of the rest pose with a board on a tablet; the Pi sends the images and the laptop processes them. Guide: [`tools/calibracion_camara`](tools/calibracion_camara/README.md) |
| `worlds/stairs.sdf` | Floor, Lab III staircase (flight 1, measured: 11 steps, first riser at x = 0.5 m) and 150 mm test staircase (3 steps, centred at y = 2 m). Physics at 1 ms. `Sensors` system (ogre2) for the camera and the HC-SR04 |

## Servo calibration (real robot)

It is used to mount the horns and so that the low level knows the direction and offset of each servo. That way, the
angle of each joint on the real robot is the same as in the URDF and in simulation.

The Raspberry Pi runs **Ubuntu Server, without a desktop** (with 1 GB of RAM the desktop one does not fit). The GUI does
not need a desktop on the Pi: it is enough for its window to show on another computer. There are two ways.

**A) Recommended: everything on the Pi, the window on the laptop over SSH (X11 forwarding).** It only needs SSH, the
YAML is saved directly on the Pi and it does not depend on ROS 2 discovery over the network:

```bash
# On the laptop (Ubuntu; on Windows, MobaXterm does the same)
ssh -X <user>@<pi-ip>
# Now on the Pi
source ~/calleja_ws/install/setup.bash
ros2 launch stair_climber_bringup servo_calibration.launch.py
```

Requirements on the Pi, only once: `sudo apt install xauth`, and `X11Forwarding yes` in `/etc/ssh/sshd_config`. Ubuntu
ships it like that by default; if it is changed, restart with `sudo systemctl restart ssh`. The Qt libraries are
installed by `rosdep`; no desktop needs installing. To check: with `ssh -X`, `echo $DISPLAY` must show something like
`localhost:10.0`.

**B) Alternative: the robot on the Pi and the GUI on the laptop, over ROS 2.** For when X11 over SSH does not work or is
slow. The laptop must have the workspace built (the GUI is in the same package):

```bash
# On the Pi (normal SSH)
ros2 launch stair_climber_bringup servo_calibration.launch.py gui:=false
# On the laptop
ros2 launch stair_climber_bringup servo_calibration.launch.py robot:=false
```

- Both must be on the same network, with the same `ROS_DOMAIN_ID` and without `ROS_LOCALHOST_ONLY=1`.
- University networks (eduroam) often block ROS 2 discovery: in that case, use a phone hotspot.
- At the top of the GUI you see **● Conectado al robot** (connected) in green or **● SIN CONEXIÓN** (no connection)
  in red.
- **The YAML is saved on the laptop.** For the Pi to use it, commit and push on the laptop and `git pull` on the Pi, or
  copy it with `scp`.

If the GUI is launched without a display (for example, over SSH without `-X`), it closes with a message explaining
these two options. The hardware keeps running.

To try the GUI on a PC without servos: `dry_run:=true servo_config:=/tmp/servos.yaml`.

**C) Without the Raspberry Pi: with an Arduino Mega 2560 connected to the laptop over USB.** It is used to mount and
calibrate the servos even if the Pi is not at hand. It does not use ROS on the robot side:

```
laptop (GUI) --USB serial--> Arduino Mega (calleja_pca9685_slave) --I2C--> PCA9685 --> servos
```

1. **Flash the Mega, once.** Open `arduino/calleja_pca9685_slave/calleja_pca9685_slave.ino` with the Arduino IDE
   (`./arduino-ide_<version>.AppImage --no-sandbox`), pick the board "Arduino Mega or Mega 2560" and the port
   (`/dev/ttyUSB0` on CH340 clones, `/dev/ttyACM0` on the originals), and press Upload. It needs no libraries: only
   `Wire.h`.
2. **Wire it:** 5V→VCC, GND→GND, pin 20→SDA and pin 21→SCL of the PCA9685. The servos on channels 0-5, and their power
   through the V+/GND terminal block from the UBEC or a 5-6 V supply, never from the Mega. PDF with the diagram, the
   channels and the step by step: [`docs/cableado/arduino_mega_calibration.pdf`](../docs/cableado/arduino_mega_calibration.pdf).
3. **Launch the GUI** (close the IDE serial monitor first):

   ```bash
   ros2 launch stair_climber_bringup servo_calibration_arduino.launch.py port:=/dev/ttyUSB0
   ```

   At the top, **Arduino ... y PCA9685 conectadas** (connected) shows in green. If it shows in red, the message says
   what to check: the port, the sketch or the I2C. Opening the port resets the Mega; about 2 s later, every servo goes
   to 90°.

**Serial protocol** (115200 baud, one command per line):

- `P` → `OK <1|0>` (1 = the PCA9685 answers);
- `S <channel> <µs>` sets the pulse of a channel (0 = output off);
- `X` turns every output off.

On start-up, the Mega writes `READY calleja_pca9685_slave 1 <1|0>` and leaves every output off: no servo moves until
the GUI sends something.

**The calibration is valid later on the Raspberry Pi:**

- the sketch configures the PCA9685 and converts µs to counts exactly like `lsrc_hardware`;
- the GUI converts angles to µs with the YAML's `min/max_pulse_us` and `range_rad`, like `lsrc_hardware` in
  calibration mode.

With the same PCA9685 board and the same servos, the pulses are identical. **The YAML is saved on the laptop:** commit
it.

**Before starting:**

- Prepare the Raspberry Pi (I2C permissions, wiring): see "Installation → On the Raspberry Pi" in the root README.
- Put the robot on a stand, with the legs in the air. The servos move by themselves.

On start-up, every servo goes to 90°. The GUI walks through the 6 servos in order (hip, femur and tibia, left and then
right) and shows the PCA9685 channel of each. Each servo goes through 4 steps:

1. **Mounting.** With the servo at 90°, mount the horn so the orange part looks like the picture.
2. **Direction of rotation.** The servo turns slowly from 90° to 115° (on the hips, 114.8°, to stay within their
   limits) and comes back fast to 90°, in a loop. Say whether it turns like the blue arrow or the other way. If it turns
   the other way, the servo is marked as `inverted`.
3. **Fine adjustment.** With the ±0.5° / ±2° buttons, leave the part exactly at 90°. The correction is the
   `offset_rad`. If it goes over 10°, better move the horn by one tooth.
4. **Travel.** With the calibration applied, the joint goes slowly to its URDF limits, exactly (no margin; with
   `--limit-margin-deg` when regenerating the images a margin can be left), and back to 90°. Check that it reaches both
   positions in the picture without hitting anything.

GUI details:

- The red **PARAR** (stop) button freezes every servo at its current position at any moment.
- At the end, **Guardar** (save) writes `offset_rad` and `inverted` to the YAML. By default it is
  `stair_climber_description/config/servos.yaml`; with `--symlink-install`, the source one, which is the one to commit.
- It keeps a copy of the previous file as `.bak`.
- Skipped servos keep their values. `calibrated` only becomes `true` if all 6 are calibrated.

![Calibration step 2: direction of rotation of the left femur](calibration/images/left_femur_joint_dir.png)

The images are generated from the URDF meshes with the FK:

- with every other joint at 90°;
- in orange, what the joint moves;
- view along its axis: from behind the robot for the hips, from the side of the leg for the femur and tibia.

If the model changes, regenerate them:

```bash
python3 src/stair_climber/stair_climber_bringup/tools/render_calibration_images.py   # workspace sourced
```

**Verified facts (2026-12-14, PC, `dry_run:=true`, virtual display):**

- The full flow works and the commands reach the hardware interface:
  - **normal hip** with a +3.5° correction: travels 0.148-2.065 rad (5°-115° + 3.5°);
  - **inverted femur** with +2°: at 90° it sends 1.536 rad, and travels 3.019-0.052 rad;
  - the already calibrated hips stay at their 90°;
  - PARAR freezes the position;
  - the YAML is written with the right values.
- Split mode (`gui:=false` and `robot:=false`, in two different launches on the same PC): the GUI shows SIN CONEXIÓN
  until the robot starts, then Conectado, and the sweep reaches the hardware (hip 1.571 → 2.003 rad). Without
  `DISPLAY`, the GUI exits with the help message. **Not tested:** `ssh -X` to a real Raspberry Pi and split mode between
  two computers.
- Arduino mode (2026-12-15, with an Arduino simulated in a pseudo-terminal that answers like the sketch):
  - nothing is sent until the Mega's `READY`; after that, the 6 channels at 1500 µs (90°);
  - the left hip sweep goes from 1500 to 1775 µs (90° → 114.8°) on channel 0;
  - the indicator turns green with `OK 1`; when the Arduino is disconnected it shows "NO SE PUEDE ABRIR" (cannot open)
    in red.
- The sketch builds for the Mega 2560 with `arduino-cli` 1.2.0 and `arduino:avr` 1.8.7: 8366 bytes of flash (3 %) and
  456 bytes of RAM (5 %).
- **Not tested** with the real Mega and PCA9685.
- `robot.launch.py dry_run:=true`: the controllers activate and `/cmd_vel` moves the joints with the crawl.

**Pending:**

- confirm the DS3225 pulse range (500-2500 µs, estimated) and the channel wiring;
- `ros2_control_node` warns that it cannot use real-time priority. On the Raspberry Pi the user needs `rtprio`
  permissions, following the `ros2_control` documentation.

(The calibration with the real servos was done on 2026-12-16 with the assembled robot: see
[`docs/robot_real`](../docs/robot_real/README.md).)

## Servo post-calibration (real robot)

It is done **after** the mounting calibration (previous section) and corrects two things seen when crawling with the
real robot (2026-12-17): the right leg does not go down as far as the left one, even though the controller sends them
to the same point, and the servos do not travel the theoretical 180° of 500-2500 µs. It has two phases, in this order
(decided by Justo):

1. **Ranges, servo by servo.** Every servo at 1500 µs (90°). For each one:
   - the pulse is lowered little by little (−50/−10/−2 µs) to the real end stop, or until it stops buzzing if it hits
     something (end A);
   - the digital twin (URDF in RViz) is moved until its leg matches the robot's;
   - the same raising the pulse (end B);
   - the centre is checked: the servo goes back to 1500 µs and the twin goes where the measured line says. If they do
     not match, the servo is not linear and the GUI says by how much it deviates.

   The line through the two ends replaces the assumption 500-2500 µs = 180°, and the ends become the **URDF limits**,
   on the real robot and also in simulation: the twin moves like the robot.
2. **Feet (fine tuning), once the 6 ranges are done.** Head resting on a flat table. The GUI takes both legs to the same
   foot position, with the `stair_climber_locomotion` IK and the right one mirrored. There are several poses, in
   `calibration/fine_poses.yaml`: crawl, feet forward, back, open, and legs down with the robot in the air. Both feet
   must touch the table at the same time and end up the same. If not, it is corrected with the adjustment (`trim`) of
   the right servo, in steps of 0.2° or 1°, and checked on the other poses.

Everything is saved in `stair_climber_description/config/servo_ranges.yaml` (see the
[description README](../stair_climber_description/README.md#measured-servo-ranges-configservo_rangesyaml)).

**Safety:**

- In `pulse_mode` the command of each joint is the pulse in µs. `lsrc_hardware` clamps it to **300-2700 µs** (hard
  limit: neither the GUI nor any other node can exceed it).
- The GUI moves the servos with a 200 µs/s ramp (about 18°/s) and does not make them jump.
- **PARADA** (stop; red button or space bar) sends every servo to 1500 µs at once. **SOLTAR** (release) turns off the
  output of all of them: the servo stops pushing, in case it gets stuck against an end stop. **Reanudar** (resume)
  takes them back to 1500 µs.
- The GUI publishes at 20 Hz through `pulse_watchdog`, which runs on the robot. If 1 s passes without pulses (GUI closed
  or Wi-Fi down), it sends every servo to 1500 µs.
- Robot on a stand with the legs in the air for phase 1, and your hand close to PARADA.

```bash
# On the Raspberry Pi: the robot in pulse_mode (legs_position_controller + pulse_watchdog)
calleja calib
# On the laptop (same ROS_DOMAIN_ID and ROS_STATIC_PEERS = IP of the Pi): GUI + twin + RViz
ros2 launch stair_climber_bringup servo_post_calibration.launch.py robot:=false
# When done: copy the result to the Pi and go back to the normal robot
scp stair_climber_description/config/servo_ranges.yaml \
    root@calleja:/root/calleja_ws/src/stair_climber/stair_climber_description/config/
ssh root@calleja 'calleja restart'
```

The GUI writes to the `servo_ranges.yaml` of the laptop's workspace: the repo one, with `--symlink-install`. Commit it,
because it is the calibration of this robot.

**Without the robot (test on this PC):**

```bash
ros2 launch stair_climber_bringup servo_post_calibration.launch.py fake:=true
```

Hardware in `dry_run` plus a **fake robot** (`fake_servo_robot`, grey in RViz, under the semi-transparent twin), with
made-up errors on each servo (`calibration/fake_robot_truth.yaml`: scale from 90 to 105 % and offsets of a few degrees)
and end stops it cannot pass. The GUI does not know those errors. With `fake:=true` it saves to
`/tmp/calleja_servo_ranges_fake.yaml`, never to the repo one.

| File | What it is |
|---|---|
| `src/servo_post_calibration.cpp` | GUI (C++, Qt5) |
| `src/pulse_watchdog.cpp` | Robot node between the GUI (`/servo_post_calibration/pulses`) and `/legs_position_controller/commands`; launched by `robot.launch.py pulse_mode:=true` |
| `src/fake_servo_robot.cpp` | Fake robot for the tests (`/fake_robot/joint_states`) |
| `include/stair_climber_bringup/servo_range.hpp` | Computations (line, trim, ramp) and reading/writing of `servo_ranges.yaml`; tests in `test/servo_range_test.cpp` |
| `launch/servo_post_calibration.launch.py` | `robot:=` `gui:=` `fake:=` `dry_run:=` `servo_ranges:=` `servo_config:=` |
| `calibration/fine_poses.yaml` | Fine-tuning poses (offsets from each leg's standby) |
| `rviz/servo_post_calibration.rviz` | Twin (`/twin/robot_description`, frames `twin/...`) and fake robot |

**Trials (2026-12-17, on this PC with `fake:=true`, GUI driven with clicks on a virtual display):**

| Test | Result |
|---|---|
| Phase 1, left tibia (truth: 10.22 µs/°, end stops 5.0° and 129.0°) | A 566 µs = 5.5°, B 1828 µs = 128.9°: 10.23 µs/°, centre error 0.0°. Saved in the `/tmp` file; the repo one untouched |
| Phase 2 with exact ranges except +3° on the right femur (simulated eye error) | Crawl pose: real − twin = −3.00° on the right femur and < 0.05° on the others. With trim +3°: 0.00°. Still 0.00° on "feet open" |
| Killing the GUI (`kill -9`) | After 1 s the watchdog sends the 6 servos to 1500 µs |
| Space / SOLTAR / Reanudar | 1500 µs at once / 0 (output off) / 1500 µs |
| `servo_range_test` (gtest, 7 tests) | Recovers the line with normal and inverted servos, trim, ramp, YAML round trip following the `--symlink-install` link |
| xacro with a test `servo_ranges.yaml` | The `lsrc_hardware` parameters give the same pulse as the line (also inverted) over the whole range; URDF limits = ends − trim; `check_urdf` and `gz sdf` OK |

The post-calibration was then done on the real robot (2026-12-17; `servo_ranges.yaml` is one of the protected
calibrations, see the `stair_climber_locomotion` README).

## Topics and interfaces

- `/joint_states` (`joint_state_broadcaster`).
- `/legs_controller/follow_joint_trajectory` (action) and `/legs_controller/joint_trajectory` (topic).
- `/clock` (Gazebo).
- Sensors, the same in simulation and on the real robot: `/camera/image_raw` and `/camera/camera_info`
  (`camera_optical_frame`) and `/front_distance` (`sensor_msgs/Range`, `ultrasonic_link`). In simulation they are
  published by Gazebo + `stair_climber_sim_sensors` (`sensors:=false` not to launch its node); on the robot, by
  `robot_sensors.launch.py`.
- With the locomotion: `/cmd_vel` and `/stair_climber/execute_emote` (see the `stair_climber_locomotion` README).

## Verified state

With the new head (2026-12-13, headless): the controllers activate, the robot rests the base of the head on the floor
(the casters do not touch) and gait and climb work with the defaults (see the `stair_climber_locomotion` README). The
generated SDF has both sensors and both caster spheres with `mu = 0`.

Earlier test (headless, 2026-12-07, with the servo angle convention):

- The controllers become `active` a few seconds after launching.
- The 6 position interfaces are claimed by `legs_controller`.
- The robot spawns in the crawl pose (hip π/2 / π/2, femur 1.51356 / 1.62803, tibia 1.98 / 1.16159), resting on the
  casters (base at z = 0.046 m) and stable. (Since 2026-12-07 the simulation starts without casters by default: the
  base of the head rests on the floor, base at z ≈ 0.037 m with 9° nose down in the crawl pose.) `/joint_states`
  matches those values.
- The example trajectory (tibias from 1.98 / 1.16159 to 1.5 / 1.64159 rad) completes successfully and the robot moves
  forward ≈ 5.7 cm (x from 0.257 to 0.314 m). At the end of the push the base has a pitch of ≈ 0.34 rad (the back of
  the head lifts).

## World data

- **Test staircase (`test_stairs_150`, it does not exist in the lab):** 3 steps of 150 mm, same tread and chamfer as
  the Lab III one, 0.8 m wide, centred at y = 2 m with the first riser at x = 0.5 m. It is used to test the climb with
  heights the robot can reach. To start in front of it, with the front face 5 mm from the riser:
  `ros2 launch stair_climber_bringup simulation.launch.py x:=0.457 y:=2.0`.
- **Staircase (measured by the team, Lab III, flight 1):** 11 steps; riser 179 mm for the first and 178 mm for the
  rest (measured mean; measured range 177-181 mm); tread 298.2 mm from riser to riser (mean), with a 10 mm 45° chamfer
  on the edge, so the flat part measures ≈ 288 mm; width 1.95 m. Depth of the final landing: 1 m (estimated, not
  measured). Light beige, and the floor the same colour (team data, 2026-12-16; the model's shade is estimated).
- **Test 2 obstacle:** grey PVC tube of Ø 11 cm (team data); it is created by `autonomy_simulation.launch.py`.
- **Initial pose:** front face of the head about 20 cm from the riser (x = 0.262 m, computed from the head's bounding
  box).
- **Gait:** the crawl is in `stair_climber_locomotion` (see its README).
