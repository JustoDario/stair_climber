# stair_climber_supervisor

Node **`robot_supervisor`**: watches Calleja's **overall state** and reports it in a single place. If it is running,
the Pi is on and ROS works. Every second it checks the sensors, the servos, the locomotion, the network, the health of
the Pi and ROS (nodes that disappear and errors on `/rosout`), and publishes:

| Topic | Type | What it is |
|---|---|---|
| `/diagnostics` | `diagnostic_msgs/msg/DiagnosticArray`, 1 Hz | One entry per check (`calleja/sonar`, `calleja/wifi`...), with level, message and values |
| `/robot_status` | `std_msgs/msg/String`, transient local, only on change | One-line summary: `OK`, or `ARRANCANDO: ... \| ERROR: sonar (...) \| AVISO: wifi (...)` (starting / error / warning) |

It also logs **every change** of every check (`[sonar] sin /front_distance desde hace 3.2 s`, i.e. no
`/front_distance` for 3.2 s) and of the summary. It only reads: it never sends anything to the robot. `status_leds`
([`stair_climber_leds`](../stair_climber_leds/README.md)) shows what it says with the LEDs. What a controller must
publish: [`docs/estado_robot`](../docs/estado_robot/README.md).

**On the Pi it always runs** (service `calleja-status`, from power-on; see
[`robot/README.md`](../stair_climber_bringup/robot/README.md)) with `run_dir:=/run/calleja`. Then what is mandatory
does not come from the `sonar`/`servos`/`behavior` arguments, but from the `calleja` launcher:

- robot stopped: nothing of the robot is mandatory (it shows "no requerido", not required);
- `calleja start [args]`: servos; locomotion; sonar and camera unless `sensors:=false` (camera, unless
  `camera:=false`);
- `calleja tune`, `climb`, `calib`: only the servos (the normal locomotion does not run);
- when the robot starts, the start-up grace period (`startup_timeout_s`) starts again; when it is stopped with
  `calleja stop`, it does not warn about lost nodes.

With `run_dir` it adds two checks:

| `calleja/...` | What it looks at | Level |
|---|---|---|
| `robot` | does `/sys/fs/cgroup/system.slice/calleja-robot.service` exist? (active unit), `/run/calleja/robot.args`, `/run/calleja/robot.failed` | OK `parado` (stopped) / `en marcha (modo: args)` (running); **ERROR** if it crashed (written by the `ExecStopPost` of `calleja-robot` when `calleja stop` did not stop it). Values `estado` (`parado`, `en_marcha`, `caido`), `modo` (`normal`, `tune`, `climb`, `calib`), `args` |
| `actividad` | active `calleja-build` and `calleja-bag` units | Always OK. Values `compilando` (building), `grabando` (recording) |

By hand (on a PC, or on the Pi with the service stopped):

```bash
# after robot.launch.py
ros2 launch stair_climber_supervisor robot_supervisor.launch.py                     # autonomy with the camera
ros2 launch stair_climber_supervisor robot_supervisor.launch.py behavior:=simple    # without the camera
ros2 launch stair_climber_supervisor robot_supervisor.launch.py sonar:=false        # robot.launch.py sensors:=false
ros2 launch stair_climber_supervisor robot_supervisor.launch.py servos:=false behavior:=none   # HC-SR04 only

ros2 topic echo /robot_status
ros2 topic echo /diagnostics
```

## Checks

`DiagnosticStatus` levels: **OK**, **WARN** (warning), **ERROR** and **STALE** (here: "starting, still waiting"; after
`startup_timeout_s`, 60 s, it becomes ERROR). Whatever is not required is always OK ("no requerido").

| `calleja/...` | What it looks at | ERROR / WARN when |
|---|---|---|
| `sonar` | `/front_distance` | ERROR: no messages for > 0.5 s |
| `servos` | `/joint_states` (without an active driver there is no broadcaster) | ERROR: no messages for > 1 s. If `/dev/i2c-1` does not exist either, it says so |
| `locomocion` | someone subscribed to `/cmd_vel`, and the `/stair_climber/execute_emote` action | ERROR: one of them is missing |
| `camara` | `/camera/camera_info` (arrives with every image and is small) | ERROR: no messages for > 2 s (only with `behavior:=vision`) |
| `vision` | `/vision/stairs/angle` | WARN: the vision node exists but has not published for > 1 s. If it is not launched, OK (it starts with the manager) |
| `wifi` | `/sys/class/net/wlan0/operstate`, IP, signal from `/proc/net/wireless`; `/run/calleja-ap/activa` (parameter `rescue_ap_file`) | WARN: no Wi-Fi or signal < −75 dBm. With the `Calleja-AP` rescue network up ([`docs/red_pi`](../docs/red_pi/README.md)) it is OK and `ap` = `si`. Values `ip`, `senal_dbm`, `ap` |
| `tailscale` | IPv4 of `tailscale0` | WARN: no IP (Tailscale down). Value `ip` |
| ~~`alimentacion`~~ | **Disabled** (Justo's decision, 2026-12-17): the Pi under-voltage warning also showed with the battery charged, and the Pi has the `raspberrypi_hwmon` module disabled (`install.sh`), so there is no sensor. The code (`power()`) is still there, never called | — |
| `temperatura` | `/sys/class/thermal/thermal_zone0/temp` | WARN: > 80 °C |
| `cpu` | `/proc/loadavg` | WARN: load > 4 |
| `memoria` | `MemAvailable` from `/proc/meminfo` | WARN: < 100 MB |
| `disco` | free space on `/` | WARN: < 500 MB |
| `nodos` | ROS nodes that were there and are gone | WARN for 60 s, with their names (`spawner*`, `_ros2cli*`... are ignored) |
| `errores_ros` | ERROR / FATAL messages on `/rosout` from any node | WARN for 30 s, with the last message |

All the thresholds are in [`config/robot_supervisor.yaml`](config/robot_supervisor.yaml).

**What it cannot see:** the servo battery (there is no sensor; only the Pi's own under-voltage) and why a
`ros2 launch` process ended (`launch` writes the exit code to its terminal, not to ROS). A node that dies is seen
(`nodos`) and, if it logged an error first, that too (`errores_ros`).

## Installation and tests

```bash
cd ~/calleja_ws && source /opt/ros/jazzy/setup.bash
MAKEFLAGS=-j1 colcon build --symlink-install --parallel-workers 1 --packages-select stair_climber_supervisor
colcon test --packages-select stair_climber_supervisor && colcon test-result --verbose
```

Dependencies: `rclcpp`, `diagnostic_msgs`, `rcl_interfaces`, `sensor_msgs`, `std_msgs` (all of them come with ROS 2
Jazzy). The test (`test/test_checks.cpp`) checks the levels, the summary and the parsing of the `/proc` files. Tested
on the PC (2026-12-17) with `run_dir` and fake units (folders in `units_dir`) and a robot in `dry_run`: stopped →
building → starting → ready → crashed (`kill -9`) → `calleja stop`, with the LEDs at L10 → L08 → L10 → L03 → L04 →
E2 → E6 → L10. Not yet tested on the Pi.
