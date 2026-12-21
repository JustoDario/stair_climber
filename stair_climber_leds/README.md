# stair_climber_leds

Calleja's **status LEDs** on the Raspberry Pi 3B: green, red and blue tell what the robot is doing and, above all,
what is failing, to debug without a screen. The **`status_leds`** node only **shows**:

- what **`robot_supervisor`** checks ([`stair_climber_supervisor`](../stair_climber_supervisor/README.md)), through
  `/diagnostics`;
- what the **controller** is doing, through `/calleja/behavior_state` (contract in
  [`docs/estado_robot`](../docs/estado_robot/README.md); it also reads `/stairclimber_vision/state` and
  `/stairclimber_simple/state`).

It has its own GPIO driver (`libgpiod` v1) and never sends anything to the robot.

| File | What it is |
|---|---|
| `src/status_leds_node.cpp` | Node: reads the topics every 0.25 s and updates the LEDs every 20 ms |
| `include/stair_climber_leds/status_leds_logic.hpp` | Which combination applies in each case, and the patterns (no ROS, with a test) |
| `src/led_output.cpp` | One LED on one GPIO line (off when created and when the node closes) |
| `config/status_leds.yaml` | Pins, timings and controller topics |
| `test/test_status_leds_logic.cpp` | gtest of the logic (runs in CI, does not need the Pi) |

## Wiring and usage

330 Ω on each LED, − legs to GND (pin 39): **green GPIO27 (pin 13)**, **red GPIO22 (pin 15)**, **blue GPIO5
(pin 29)** (the original wiring diagram calls it yellow, but the mounted LED is blue; Juan, 2026-12-17).

**On the Pi it is not launched by hand:** the `calleja-status` service (installed by
`stair_climber_bringup/robot/install.sh`) starts `robot_supervisor` and `status_leds` on every Pi power-on, with or
without the robot, and restarts them if they crash. `calleja leds` tells their state, `calleja leds log -f` shows the
log (every LED change, with its code) and `calleja leds restart` restarts them. See
[`robot/README.md`](../stair_climber_bringup/robot/README.md).

By hand (on a PC, or on the Pi with the service stopped):

```bash
ros2 launch stair_climber_supervisor robot_supervisor.launch.py
ros2 launch stair_climber_leds status_leds.launch.py
```

Do not launch it together with `hc_sr04.launch.py leds:=true` (from `stair_climber_sensors`): both use GPIO22/27 and
the second one to start fails ("cannot request output line"). Every change is logged with its code
(`[L04] listo, ...`).

- **Green:** all good / running. **Red:** something stops the robot or needs a look (never when everything is fine).
  **Blue:** extra information (network, activity, steps, failure reason).

## Patterns

| Pattern | What it looks like |
|---|---|
| steady | on all the time |
| slow | 1 Hz (0.5 s / 0.5 s) |
| fast | 4 Hz (0.125 s / 0.125 s) |
| alternating | like slow, but on while the green is off |
| N× | N blinks of 0.25 s and a 1.5 s pause, in a loop (they can be counted) |
| heartbeat | two short flashes (0.1 s) in a row and a pause, every 1.5 s, like a heartbeat. Blue only, for the rescue network only |
| warning k | k red flashes of 0.1 s at the start of each 2 s period, on top of whatever is showing |

If several things happen at once, the first one wins: error (E) → controller state (D) → start-up → rest (B).
Warnings (F) add to any of them.

## A. Power-on

| # | Green | Red | Blue | Meaning |
|---|---|---|---|---|
| L01 | — | — | — | The node is not running (it turns the LEDs off when it closes). Is the Pi on? (board LED) |
| L02 | G → R → B, 0.3 s each, two rounds | | | LED test. If one does not light up: that LED, its resistor or its pin |
| L03 | — | — | slow | Starting: the supervisor says it is "waiting" (STALE) for something, or `/diagnostics` has not arrived yet |

## B0. Robot stopped (only with the `calleja-status` service)

With the robot stopped (`calleja stop`, or not started since the Pi was powered on) the green is off and the blue
shows the network, as in B. If all three LEDs are off, not even the service is running (see L01).

| # | Green | Red | Blue | Meaning | Source |
|---|---|---|---|---|---|
| L10 | — | — | steady | Robot stopped, Pi **connected**: `ssh root@calleja` | `calleja/robot` = stopped, Wi-Fi + Tailscale |
| L11 | — | — | slow | Robot stopped, Wi-Fi without Tailscale: only from the same network | `calleja/tailscale` without `ip` |
| L12 | — | — | fast | Robot stopped, **no connection** (no Wi-Fi): SSH is not possible | `calleja/wifi` without `ip` |
| L08 | fast | — | fast | **Pi busy: building** (`calleja build`). The robot does not start until it finishes | `calleja/actividad` |
| L20 | — | — | **heartbeat** | Robot stopped, Pi on its **`Calleja-AP` rescue network**: join that network with the laptop and `ssh root@10.42.0.1` | `calleja/wifi` with `ap` = `si` |

## B. Rest (robot running, no controller)

| # | Green | Red | Blue | Meaning | Source |
|---|---|---|---|---|---|
| L04 | steady | — | steady | Ready and **connected**: `ssh root@calleja` | `calleja/wifi` and `calleja/tailscale` with `ip` |
| L05 | steady | — | slow | Ready, Wi-Fi without Tailscale: only from the same network | `calleja/tailscale` without `ip` |
| L06 | steady | — | fast | Ready, **no Wi-Fi** (the robot works anyway) | `calleja/wifi` without `ip` |
| L07 | slow | — | fast | Manual motion (teleop) without a controller | `/cmd_vel` ≠ 0 in the last second |
| L21 | steady | — | **heartbeat** | Ready, Pi on its **`Calleja-AP` rescue network** (`ssh root@10.42.0.1`, GUIs with `robot_ip:=10.42.0.1`) | `calleja/wifi` with `ap` = `si` |

## D. Controller running

| # | Green | Red | Blue | State (`"STATE: reason"`) |
|---|---|---|---|---|
| L13 | fast | — | — | `WAIT_START` |
| L14 | slow | — | — | Any other: forward, backward (`APPROACH`, `BACKOFF`, `SIDESTEP`...) |
| L15 | slow | — | alternating | Turning: name with `TURN`, `ALIGN` or `LOOK`, starting with `FACE`, or `CORRECT` |
| L16 | slow | — | steady | `MEASURE` |
| L17 | fast | — | steady | Starts with `CLIMB` (`CLIMB`, `CLIMB_WAIT`) |
| L09 | — | slow | — | `STOPPED` (stopped by the user) |
| L18 | steady | — | N× | `DONE` / `DONE(n)`: N = steps climbed |
| L19 | — | steady | N× | `FAILED` / `FAILED(n)`: N = reason |

| N (L19) | Reason |
|---|---|
| 1 | Obstacle: cannot find it or cannot back away |
| 2 | Side blocked |
| 3 | Cannot get around the pipe |
| 4 | Riser: does not reach it or does not see it |
| 5 | Climb (emote) |
| 6 | Tread |
| 7 | Other / no code |
| 8-9 | Free for new controllers |

Without `(n)`, the number comes from the text of `stairclimber_vision` / `stairclimber_simple` (`failed_code()`).

## E. Errors (red N×, green and blue off)

| N | What fails | Source | What to check |
|---|---|---|---|
| 1 | HC-SR04 | `calleja/sonar` in ERROR | `hc_sr04_probe`, ECHO divider, 5 V on pin 2 |
| 2 | Servos / PCA9685 | `calleja/servos` in ERROR | `i2cdetect -y 1` → `40`; UBEC at 5 V |
| 3 | Locomotion | `calleja/locomocion` in ERROR | `ros2 action list`, `ros2 node list` |
| 4 | Camera (before the controller starts) | `calleja/camara` in ERROR | `cam -l` → `ov5647` |
| 5 | **The supervisor is not running** | `/diagnostics` without messages for > 3 s (after a 10 s grace period) | `calleja leds log` (`calleja-status` service) |
| 6 | **The robot crashed**: `calleja-robot` ended without a `calleja stop` | `calleja/robot` in ERROR | `calleja logs`; `calleja stop` clears the warning |

The details of each error are in `ros2 topic echo /robot_status`.

## F. Warnings (they stop nothing)

| k | Warning | Source |
|---|---|---|
| 1 | Under-voltage on the Pi. **Disabled** (Justo, 2026-12-17: it showed with the battery charged); left free | `calleja/alimentacion` (disabled in the supervisor) |
| 2 | CPU > 80 °C | `calleja/temperatura` |
| 3 | Controller running without the camera (it carries on with the sonar only) | `calleja/camara` not OK |
| 4 | Another supervisor warning: dead node, error on `/rosout`, CPU, memory, disk, vision | `ros2 topic echo /robot_status` |

## To do

- **Start/stop button (GPIO17)**: countdown, stop, diagnostic mode, safe shutdown. Controllers can already publish
  `STOPPED` (L09).
- Not tested on the Pi (2026-12-17): only the logic, with the test.

## Installation and tests

```bash
cd ~/calleja_ws && source /opt/ros/jazzy/setup.bash
MAKEFLAGS=-j1 colcon build --symlink-install --parallel-workers 1 --packages-select stair_climber_leds
colcon test --packages-select stair_climber_leds && colcon test-result --verbose
```

Dependencies: `rclcpp`, `diagnostic_msgs`, `std_msgs`, `geometry_msgs`, `libgpiod-dev` (v1), `pkg-config` (already
installed on the Pi for `stair_climber_sensors`).
