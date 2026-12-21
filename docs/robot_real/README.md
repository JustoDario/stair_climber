# Real robot: from the Raspberry Pi powered on to crawling with the keyboard

<img src="../gifs/robot_real_gateo.gif" alt="Calleja crawling with teleop on the real robot" width="216">

First crawl of the assembled robot (2026-12-16, GIF at ×4: backward, forward, turn right and left; videos in
[`docs/videos/`](../videos/README.md#real-robot)).

Step-by-step guide to bring up Calleja with the real servos. The steps go **in order**: until the servos are
calibrated, the robot must not start with the locomotion.

| Step | What | Where it is explained |
|---|---|---|
| 0 | Network and SSH (`ssh root@calleja`) | [`docs/red_pi/`](../red_pi/README.md) |
| 1 | Workspace built on the Pi | [Below](#1-workspace-on-the-pi) |
| 2 | Permissions (I2C, GPIO) | [Root README, "On the Raspberry Pi"](../../README.md#on-the-raspberry-pi-real-robot) |
| 3 | Wiring (power, PCA9685, sensors) | [`docs/cableado/`](../cableado/README.md) |
| 4 | **Calibrate the servos** (once, and every time a horn is removed) | [Below](#4-calibrate-the-servos) |
| 5 | Install the `calleja` launcher (once) and start the robot | [Below](#5-start-the-robot) |
| 6 | Teleoperate with the keyboard | [Below](#6-teleoperate-with-the-keyboard) |
| 7 | Sensors: HC-SR04 and camera | [Below](#7-sensors) |

> **Safety.** On start-up, the driver sends every servo **at once** to its initial pose (90° during calibration, the
> crawling pose with the full robot), without a ramp. Before launching anything: robot on a stand with the legs in the
> air (calibration) or on the floor held by hand (first start), and your hand close to the battery switch.

## 1. Workspace on the Pi

Full installation in the [root README](../../README.md#on-the-raspberry-pi-real-robot). With 1 GB of RAM the Pi builds
very slowly and, if everything is built at once, runs out of memory. For the real robot without vision these packages
are enough (measured on 2026-12-16 on the Pi 3B: `lsrc_interfaces` 8 min, `lsrc_hardware` 2 min,
`stair_climber_bringup` 3 min; `lsrc_mov_control` is the heaviest):

```bash
cd ~/calleja_ws && source /opt/ros/jazzy/setup.bash
MAKEFLAGS=-j1 colcon build --symlink-install --parallel-workers 1 \
  --packages-select lsrc_interfaces lsrc_hardware lsrc_mov_control \
                    stair_climber_description stair_climber_locomotion stair_climber_bringup \
  --packages-ignore stair_climber_sim_sensors stair_climber_vision stair_climber_manager
```

- `--packages-ignore` is needed because `stair_climber_bringup` declares the simulation and autonomy packages as
  dependencies, and colcon refuses to build it if they are not built.
- For the calibration, `lsrc_interfaces lsrc_hardware stair_climber_description stair_climber_bringup` is enough.
- If the build fails with `failed to create symbolic link ... Is a directory`, there are leftovers from a build without
  `--symlink-install`: delete `build/<package>` and `install/<package>` and build again.
- System dependencies (if `rosdep` is not used): `sudo apt install qtbase5-dev i2c-tools libi2c-dev
  ros-jazzy-ros2-control ros-jazzy-ros2-controllers ros-jazzy-xacro ros-jazzy-teleop-twist-keyboard`.

**Updating the repo on the Pi.** If the repo is private, the Pi cannot `git pull` without credentials. You can push
from the laptop over SSH, without leaving any key on the Pi (on the Pi, once:
`git -C ~/calleja_ws/src/stair_climber config receive.denyCurrentBranch updateInstead`):

```bash
# On the laptop, from the repo
git push root@calleja:/root/calleja_ws/src/stair_climber main
```

## 4. Calibrate the servos

It comes **after the wiring**: the GUI moves each servo through the PCA9685 channel given in
[`servos.yaml`](../../stair_climber_description/config/servos.yaml). If the servos are plugged in a different order,
first change each joint's `channel` in the YAML. Current wiring (2026-12-16): **channels 0-2 right leg (hip, femur,
tibia), 3-5 left leg**.

The Pi has no desktop: the window opens on the laptop through X11 over SSH and everything else runs on the Pi:

```bash
# On the laptop
ssh -X root@calleja
# Now on the Pi
source ~/calleja_ws/install/setup.bash
ros2 launch stair_climber_bringup servo_calibration.launch.py
```

Other ways (GUI on the laptop over ROS 2, or with an Arduino Mega instead of the Pi): see
[`stair_climber_bringup`](../../stair_climber_bringup/README.md#servo-calibration-real-robot).

### The sequence, screen by screen

GUI screenshots (2026-12-16; taken on the PC with `dry_run:=true`, the window is the same as on the Pi).

**Start.** At the top, in green, **● Conectado al robot** (connected to the robot): the GUI is talking to the servo
driver. If it shows in red, the robot is not launched. When it opens, every servo goes to 90°. The red **PARAR**
(stop) button freezes the motion at any moment.

![Calibration start](img/calibracion_00_bienvenida.png)

**1/4 Mounting.** The title says which servo it is and on which channel. The servo is at 90°: the horn is mounted so
that the orange part looks like the picture (left, the robot in perspective; right, looking along the axis). If the
spline teeth do not let you place it exactly, leave it as close as possible.

![Step 1: mounting the horn](img/calibracion_01_montaje.png)

**2/4 Direction of rotation.** The servo goes slowly from 90° to a larger angle and comes back fast, in a loop. If it
turns like the blue arrow, **Sí** (yes); if it turns the other way, **No** (the servo is marked as `inverted`).

![Step 2: direction of rotation](img/calibracion_02_sentido.png)

**3/4 Fine adjustment.** With the ±0.5° and ±2° buttons, correct it until the part looks exactly like the picture.
That correction is the servo's `offset_rad`. If it goes over 10°, it is better to move the horn by one tooth.

![Step 3: fine offset adjustment](img/calibracion_03_ajuste_fino.png)

**4/4 Travel.** With the calibration applied, the joint goes slowly to its URDF minimum and maximum limits and back to
90°. Check that it reaches both positions in the picture without hitting anything; if it is going to hit something,
**PARAR** and **Repetir este servo** (repeat this servo).

![Step 4: travel between limits](img/calibracion_04_recorrido.png)

Steps 1-4 are repeated for the 6 servos.

**Summary and save.** Table with the channel, direction and offset of each servo (example values in the screenshot).
**Guardar en el YAML** (save to the YAML) writes `offset_rad`, `inverted`, `calibrated: true` and the date to the Pi's
`servos.yaml`.

![Calibration summary](img/calibracion_05_resumen.png)

After saving: copy the YAML to the laptop and commit it, because it is the calibration of **this** robot.

```bash
# On the laptop, from the repo
scp root@calleja:/root/calleja_ws/src/stair_climber/stair_climber_description/config/servos.yaml \
    stair_climber_description/config/servos.yaml
```

## 5. Start the robot

With the calibration saved, in an SSH terminal on the Pi, **always with the `calleja` launcher** (installed with
[`stair_climber_bringup/robot/install.sh`](../../stair_climber_bringup/robot/README.md)), never with `ros2 launch` by
hand. It prevents the failures of the staircase trial on 2026-12-16: two `ros2_control` stacks at once, the camera hung
because it loaded the apt libcamera, and the Pi saturated by the rosbag.

```bash
ssh root@calleja
calleja start                  # with camera and HC-SR04; without sensors: calleja start sensors:=false
calleja status                 # at any time
calleja stop                   # when done
```

It launches `robot_state_publisher`, `ros2_control` with the PCA9685 (`lsrc_hardware`), `joint_state_broadcaster`,
`legs_controller` and the locomotion (`lsrc_mov_control` with the `stair_climber_locomotion` configuration).

- `sensors:=false` starts neither the camera nor the HC-SR04: that way the gait can be tested even if the sensors are
  not ready yet. With the sensors you need the libcamera built on the Pi with
  [`build_libcamera_pi.sh`](../../stair_climber_bringup/tools/build_libcamera_pi.sh) (step 1b of the
  [main README](../../README.md#on-the-raspberry-pi-real-robot); with the ROS one the camera gives no images):
  `calleja` loads it last and checks with `ldd` that it is the one the camera will use. The image is rotated 180° in
  the sensor (`camera_orientation`), because the camera is mounted upside down.
- To check the launch on a PC without servos: `dry_run:=true`.
- When the driver activates, the log (`calleja logs`) says `Activated: 6 servos on 1 board(s)` and both spawners end
  with `Configured and activated`.

## 6. Teleoperate with the keyboard

**Option A, recommended: the keyboard on the Pi too.** A second SSH terminal:

```bash
ssh root@calleja
calleja teleop
```

With the focus on that terminal: `i` forward, `,` backward, `j`/`l` turn in place, `k` stop. The gait only does those 4
motions (`movements_enabled` in `stair_climber_locomotion.yaml`). If it stops receiving commands for 0.6 s
(`twist_timeout_s`), it stops: if SSH drops, the robot stops by itself. That way the network is not part of the
control loop.

**Option B: the keyboard (or the autonomy) on the laptop, over ROS 2.** The laptop and the Pi have to see each other
over DDS: same `ROS_DOMAIN_ID`, no `ROS_LOCALHOST_ONLY=1` and `ROS_AUTOMATIC_DISCOVERY_RANGE=SUBNET`. On the workshop
network **multicast discovery does not work** between the Pi (SSID `Robotech`, 2.4 GHz) and a laptop on
`Robotech_5G` (checked on 2026-12-16): each one has to be given the other's IP with `ROS_STATIC_PEERS`. With the
Tailscale IPs (`tailscale ip -4` on each machine) it works on any network:

```bash
# On the Pi and on the laptop, before launching anything (in every terminal)
unset ROS_LOCALHOST_ONLY
export ROS_DOMAIN_ID=42 ROS_AUTOMATIC_DISCOVERY_RANGE=SUBNET
export ROS_STATIC_PEERS=<Tailscale IP of the other machine>
# Check: on one machine
ros2 topic pub -r 2 /calleja_ping std_msgs/msg/String "{data: hola}"
# on the other
ros2 topic echo --once /calleja_ping
```

With that network, the locomotion can also run on the laptop (if the Pi does not have it built):
`robot.launch.py sensors:=false locomotion:=false` on the Pi and
`ros2 launch stair_climber_locomotion stair_climber_locomotion.launch.py` on the laptop. The trajectories go with stamp
0, so the controller runs them as soon as it receives them and a clock difference has no effect.

## 7. Sensors

With the robot running (`robot.launch.py` without `sensors:=false`) both start. To test them separately, on the Pi:

```bash
# HC-SR04: raw (without ROS) and with the node
ros2 run stair_climber_sensors hc_sr04_probe
ros2 launch stair_climber_sensors hc_sr04.launch.py
ros2 run stair_climber_sensors range_stats.py 50      # mean and deviation of 50 readings

# Camera: camera_ros (apt) with the libcamera v0.8 built on the Pi (rpi/vc4, signed IPAs)
source /root/libcamera_ws/setup.bash                  # after /opt/ros/jazzy/setup.bash
cam -l                                                # must list 'ov5647'
ros2 launch stair_climber_bringup robot_sensors.launch.py ultrasonic:=false
ros2 topic hz /camera/image_raw
```

- The Pi's libcamera is in `/root/libcamera_ws` (v0.8.0), built with
  [`build_libcamera_pi.sh`](../../stair_climber_bringup/tools/build_libcamera_pi.sh). Its `setup.bash` only adds its
  `lib` to `LD_LIBRARY_PATH`; it must be sourced **also before `robot.launch.py`** if it is launched with the camera.
- `camera_ros` warns that there is no `format` and picks `XRGB8888` (it publishes `bgra8`); `cv_bridge` converts it to
  `bgr8` in `stair_climber_vision`, so there is no need to change it.
- Calibration: [`stair_climber_bringup/tools/calibracion_camara`](../../stair_climber_bringup/tools/calibracion_camara/README.md)
  (intrinsics with a board on a tablet, and rest pose of the robot). With the calibrated file, `camera_node`
  publishes its intrinsics and distortion on `/camera/camera_info`, without a name warning (checked with `camera_node`
  and `camera_info_url` on the Pi, 2026-12-16).
- Vision on the real robot is launched with `real_robot:=true`: measured pose instead of the Gazebo one.
- In the 2026-12-16 test a servo cable was in front of the lens: it must be moved aside for vision.

## Status (2026-12-16)

| | Status |
|---|---|
| PCA9685 on `/dev/i2c-1`, address 0x40 | **Verified** with `i2cdetect -y 1` on the Pi |
| Driver + controllers on the Pi | **Verified**: 6 servos activated, `legs_position_controller` active |
| Calibration of the 6 servos | **Done** with the robot assembled (see [`docs/ensayos.md`](../ensayos.md)) |
| ROS 2 discovery laptop ↔ Pi | Multicast **fails** in the workshop; `ROS_STATIC_PEERS` over Tailscale **works** |
| Crawling with the real servos (keyboard teleop on the Pi) | **Works** (tested by Justo: "it runs perfectly"). Same parameters as in Gazebo. [Videos](../videos/README.md#real-robot) |
| HC-SR04 (`hc_sr04.launch.py`) | **Works**: `/front_distance` at 15.0 Hz; wall at 27.6 cm measured with 0.01 cm deviation (50 readings), distance confirmed by Justo |
| Camera v1.3 (`robot_sensors.launch.py ultrasonic:=false`) | **Works**: `/camera/image_raw` 640 × 480 `bgra8` in `camera_optical_frame`, correct image, upright with `camera_orientation` 180 (default). Needs the libcamera built on the Pi ([below](#7-sensors)) |
| Camera calibration (intrinsics) | **Done** (2026-12-16): RMS 0.17 px, in `config/camera_info/rpi_camera_v13.yaml`. [Guide](../../stair_climber_bringup/tools/calibracion_camara/README.md) |
| Rest pose for vision | **Measured** (2026-12-16): a single pose, body flat on the floor; `base_link` at 3.4 cm (CAD) and camera 3° down (`real_robot:=true`). Vision still has to be tested with the real staircase |
| 500-2500 µs pulses for 180° | `estimado` (estimated): still to be checked with the real servo |
