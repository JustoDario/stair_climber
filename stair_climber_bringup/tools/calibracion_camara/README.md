# Real-robot camera calibration

Two measurements with a chessboard and the camera mounted on the robot:

1. **Intrinsics and distortion** → [`config/camera_info/rpi_camera_v13.yaml`](../../config/camera_info/rpi_camera_v13.yaml),
   which `camera_ros` publishes on `/camera/camera_info`.
2. **Rest pose** (height of `base_link` above the floor and tilt) →
   [`stair_climber_vision/config/vision_robot_real.yaml`](../../../stair_climber_vision/config/vision_robot_real.yaml),
   which vision loads with `real_robot:=true`.

Done on 2026-12-16 with the `calleja` Pi. Results and trials in [`docs/ensayos.md`](../../../docs/ensayos.md#real-robot).

## How it works

The Pi 3B takes ~20 s to look for the board in one image, so only the camera runs on the Pi and the detection runs on
the laptop:

```
Pi:        run_stream.sh → camera_node (640 × 480, rotated 180°, 10 fps) → stream_frames.py → JPEG on stdout
               │ ssh (Tailscale)
Laptop:    calib_live.py / postura_live.py → find the board, save images / compute the pose
```

| File | Where | What it does |
|---|---|---|
| `tablero_9x7_pantalla.png` | Tablet | 9 × 7 square board (8 × 6 corners) to show full screen |
| `tablero_9x7_25mm_A4.pdf` | Printed | The same board on A4, 25 mm squares (print at 100 %) |
| `run_stream.sh`, `stream_frames.py` | Pi | Camera + one JPEG every 0.4 s on stdout (4-byte length + JPEG) |
| `calib_live.py` | Laptop | Guided capture for the intrinsics (window with the missing zones, distance and tilt) |
| `calibrar.py` | Laptop | `calibrateCamera` → `intrinsecos.npz` and `rpi_camera_v13.yaml` |
| `postura_live.py` | Laptop | `solvePnP` with the intrinsics → `base.height`, `base.pitch`, `base.roll` |
| `postura.sh` | Pi | Starts the robot at rest (`robot.launch.py sensors:=false`), crawls a few seconds, sends an emote or stops it |

## Requirements

- **Pi:** the workspace in `~/calleja_ws` with this repo, the built libcamera
  ([`build_libcamera_pi.sh`](../build_libcamera_pi.sh), step 1b of the [main README](../../../README.md)) and the
  camera free: no `robot_sensors.launch.py` and no `robot.launch.py` with sensors.
- **Laptop:** Python 3 with OpenCV (`python3-opencv`) and NumPy, and passwordless SSH to the Pi
  ([`docs/red_pi`](../../../docs/red_pi/README.md)). By default it connects to `root@calleja`. If the name does not
  resolve (Pi shared over Tailscale from another account), use the IP:

  ```bash
  export CALLEJA_SSH=root@100.78.83.15
  ```

  `CALLEJA_TOOLS` changes the folder of these scripts on the Pi; by default,
  `~/calleja_ws/src/stair_climber/stair_climber_bringup/tools/calibracion_camara`.
- The laptop scripts write to the folder they are launched from: use a folder outside the repo.

```bash
mkdir -p ~/calibracion_camara && cd ~/calibracion_camara
T=~/calleja_ws/src/stair_climber/stair_climber_bringup/tools/calibracion_camara   # the repo on the laptop
```

## 1. Intrinsics

1. Open `tablero_9x7_pantalla.png` on a tablet full screen with high brightness, or print the PDF and stick it on
   something flat. The square size does not matter for the intrinsics.
2. With the robot still, start the capture and move the tablet in front of the camera, at 20-60 cm:

   ```bash
   python3 $T/calib_live.py intrinsecos 40
   ```

   The window says what is missing: uncovered image zones (3 × 3 grid), distances (far, medium, near) and images with
   the board tilted. It only saves an image if it is sharp and different from the ones already saved. It ends by
   itself (`LISTO`, done) once it has 40 images with everything covered; `q` or Esc to quit earlier.

   ![Calibration image](img/calibracion_ejemplo.jpg)

3. Compute the calibration:

   ```bash
   python3 $T/calibrar.py intrinsecos
   ```

   It removes the images with an error > 3 times the median, recalibrates and writes `intrinsecos.npz` and
   `rpi_camera_v13.yaml`. Copy the yaml to `stair_climber_bringup/config/camera_info/`, with a comment at the top with
   the date and the result.
4. Check on the Pi that `/camera/camera_info` carries the new values (after building `stair_climber_bringup`):

   ```bash
   ros2 topic echo --once /camera/camera_info
   ```

**Result (2026-12-16):** 47 images, 2 discarded, **RMS 0.17 px** with 45. fx 621.3, fy 621.2, cx 330.2, cy 249.4
(deviation: 1.1 px on fx and fy, 0.5 px on cx and cy), D = [0.265, −0.803, −0.0001, 0.0012, 0.434]. Horizontal FoV
54.5°, vertical 42.3°. The datasheet nominal values were 634.8 / 320 / 240 without distortion: the optical centre is
10 px to the right and 9 px lower, and at the image edge the distortion moves the angle by 0.6°.

## 2. Rest pose

Vision needs the height of `base_link` and the tilt of the robot at rest (`base.height`, `base.pitch`): with them it
goes from pixels to angles. In Gazebo the robot rests in one of two poses (12.5° nose down or 11.3° nose up); here the
real robot's pose is measured.

### Setup

**A board lying on the floor does not work:** the camera is ~3-5 cm above the floor and sees it edge-on. It is stood
up:

```
                                   ┌─── step
          ~70 cm                   │
  robot ◄────────────────► tablet ▌│      tablet in landscape, leaning on the riser,
  [cam]                           ▌│      screen towards the robot
  ════════════════════════════════▀┘═══   h = floor → bottom edge of the squares
```

1. Tablet in landscape, standing against the riser of the first step, screen towards the robot, high brightness and
   the board full screen. Disable the screen auto-off and check with a level that it is **vertical** (each degree of
   tilt is one degree of error in the robot tilt).
2. Measure **h**: from the floor to the bottom edge of the squares (without the white margin or the frame).
3. Robot on the floor at ~70 cm, facing it. Closer, it does not see the top row of the board.

### Measurement

1. Start the robot at rest, so that the servos really hold the pose (on the Pi, or over SSH):

   ```bash
   ssh $CALLEJA_SSH '~/calleja_ws/src/stair_climber/stair_climber_bringup/tools/calibracion_camara/postura.sh arrancar'
   ```

2. Start the measurement with the square side and **h** (with `v`, vertical board), in mm. On the tablet used in the
   test, the square measured 21.5 mm and h 25 mm:

   ```bash
   python3 $T/postura_live.py 21.5 v25 postura
   ```

   It needs `intrinsecos.npz` in the folder. It only counts the images with the robot still, averages the last 20 and
   separates the poses by the sign of the tilt (`morro abajo` (nose down) → `base.*`, `morro arriba` (nose up) →
   `alt_posture.*`). Every time the robot stops in a new pose it prints it in the terminal. `q` or Esc (or Ctrl-C with
   `NO_GUI=1`, no window) ends it and saves `postura.txt` with the values ready for the yaml.
3. Try the motions after which the robot comes to rest, waiting ~15 s still after each one:

   ```bash
   P='~/calleja_ws/src/stair_climber/stair_climber_bringup/tools/calibracion_camara/postura.sh'   # ~ of the Pi
   ssh $CALLEJA_SSH "$P avanzar 1"       # crawl forward 1 s (counted from the first /cmd_vel message)
   ssh $CALLEJA_SSH "$P retroceder 3"    # backward 3 s
   ssh $CALLEJA_SSH "$P emote"           # lift_feet: lifts the feet 30 mm and lowers them
   ssh $CALLEJA_SSH "$P parar"           # at the end: the servos stop holding
   ```

   While crawling, the robot turns a little: if the board leaves the image, move it back.
4. Copy the values to `stair_climber_vision/config/vision_robot_real.yaml`. If the body ends up flat on the floor, the
   camera height should come out at ~52 mm (CAD): it serves to check that the tablet was vertical.

With the board lying down (`python3 $T/postura_live.py <square> <tablet thickness>`) the script also works, for
higher cameras.

**Result (2026-12-16):** the real robot has **a single pose**: the body flat, resting on the floor (seen by eye after
starting, crawling 1-5 s forward and backward, and `lift_feet`). Gazebo's nose-up pose does not appear.

- **Height:** with the head on the floor, from the CAD: the bottom of the head is at −33.9 mm in `base_link`, so
  `base.height` = 0.034 m and the camera sits at 52.4 mm.
- **Tilt:** the best measurement gave the camera at 50.5 mm (2 mm from the CAD) and **3.0° nose down** →
  `base.pitch` 0.052. With the body flat, those 3° are the camera tilt (mounting or head); for vision it is the same.
- The other measurements gave the camera at 33-41 mm and 1.6-2.3°. That is what comes out if the tablet leans ~1.5°
  backwards (see below), so they are not used.

**Uncertainty:** the computation assumes the board is vertical. If it leans 1° backwards, the measured tilt comes out
~1° more nose up and the height ~12 mm lower (at 0.69 m). To repeat the measurement, check with a level (the phone's)
that the tablet is vertical, and compare the camera height with the 52.4 mm of the CAD: if it does not match, the
tablet is tilted.

## Conventions

- Camera in `base_link` (CAD, `sensors.urdf.xacro`): x 39.3 mm, z 18.5 mm, no rotation. The optical frame is the
  standard one (z forward, x right, y down).
- `base.pitch` > 0 = nose down; rotation `Ry(pitch) · Rx(roll)`, the same as `stair_climber_vision`. Verified with
  synthetic poses (projection of a board with known height, pitch, roll and yaw): they are recovered exactly.
