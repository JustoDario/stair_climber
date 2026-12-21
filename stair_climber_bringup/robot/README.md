# `calleja`: real-robot launcher (Raspberry Pi)

The single entry point to start and stop the real robot. The robot (`robot.launch.py`) runs as a systemd service
(`calleja-robot`) and is not launched by hand with `ros2 launch`.

Why it exists (staircase trial of 2026-12-16; none of this can happen again with `calleja`):

| Failure that day | What prevents it now |
|---|---|
| Two `ros2_control` stacks at once on the same PCA9685 (397 `preempted` trajectories) | A single instance: it is a systemd service. `calleja start` with the robot already running does not launch another one, and it does not start if any robot process launched by hand is still alive (`ros2_control_node`, `kinematic_translator`, `camera_node`, `hc_sr04_node`, ...) |
| When the duplicate was stopped, the HC-SR04 went with it | `calleja stop` stops the whole process group of the service (systemd: SIGINT and, after 20 s, SIGKILL) and kills any stray robot processes; it ends by checking that none is left |
| Camera hung: `calleja_env.sh` was sourced after `libcamera_ws` and the apt libcamera shadowed it | `calleja_env.sh` always sources ROS → workspace → the Pi's libcamera (last). Before starting, `ldd` checks that `camera_ros` will load the libcamera from `libcamera_ws`; otherwise it does not start |
| Pi saturated (load 21) by recording the raw image (≈ 7 MB/s) | `calleja bag` records everything except the images (`/camera/image_raw*`, `*/debug_image`) and the `ros2_control` statistics (`/controller_manager/statistics*`, `introspection_data*`, `/dynamic_joint_states`, `*/controller_state`) (≈ 0.3 MB/s), with low CPU and disk priority, and does not start with < 2 GB free |

Also, the robot keeps running if SSH drops, and the log stays in the journal (`calleja logs`).

## Usage (on the Pi, as root)

```bash
calleja start                      # robot + gait + camera + HC-SR04; waits until everything is ready (≈ 2 min)
calleja start sensors:=false       # any robot.launch.py argument: sensors:=, camera:=, dry_run:=, ...
calleja status                     # service, robot processes (warns about duplicates or strays), LEDs, load
calleja leds [restart|log -f]      # supervisor + LEDs (calleja-status service, always on)
calleja check                      # active controllers, /front_distance and /camera publishing, duplicate nodes
calleja teleop                     # keyboard (i, ',', j, l, k; q/z more or less speed); only one at a time
calleja tune                       # gait tuning mode (gait_tuner instead of the gait, no sensors);
                                   # the GUI runs on the laptop: stair_climber_locomotion README
calleja climb                      # tune the climb phase by phase (climb_tuner instead of the gait, no sensors);
                                   # the GUI runs on the laptop: stair_climber_climb_tuner_gui README
calleja calib                      # servo post-calibration: commands in µs (pulse_mode), no gait or sensors;
                                   # the GUI runs on the laptop
calleja emote climb_178_real       # sends an emote and waits for it to end; only one at a time
calleja auto                       # autonomy (camera + sonar, climbs with climb_178_real) on top of 'calleja start'
calleja auto stop                  # stops it and leaves the robot still ('calleja stop' also stops it); it does NOT
                                   # stop a climb already started: for that, calleja stop (servos frozen in their pose)
calleja auto log -f                # autonomy log (states: also on /calleja/behavior_state)
calleja grabar evasion_1           # teleop that RECORDS your commands and the climb (e); f saves. See stair_climber_macro
calleja play [evasion_1]           # without a name: lists; with a name: replays it segment by segment
calleja play full_stairs           # demo: avoids the pipe and climbs the 11 steps (macros: stair_climber_macro)
calleja play stop                  # stops the macro, also halfway through a climb (pausa | continuar | log -f)
calleja bag start escalera_1       # records to /root/bags/escalera_1 (without the raw image)
calleja bag start escalera_1 imagenes   # the same, plus the camera as JPEG (/camera/image_raw/compressed); ≈ 19 MB/min
calleja bag stop
calleja logs -f                    # live robot log
calleja restart sensors:=false     # change arguments
calleja stop                       # stops the recording and the robot, and checks nothing is left
calleja build lsrc_mov_control     # builds in the background (or 'all'); never with the robot running
calleja build -j1 lsrc_mov_control # the same, one file at a time: if the build stalls without RAM (swap)
calleja build log -f               # build progress ('calleja build stop' to stop it)
calleja busy                       # what is using the Pi now (empty = free)
calleja ap                         # Calleja-AP rescue network NOW (drops SSH); 'calleja ap off' to go back
```

(`grabar` = record, `imagenes` = images, `pausa`/`continuar` = pause/resume.)

### Without a good network: `calleja ap` (rescue network by hand)

Where eduroam does not reach well (e.g. the Lab III staircase), it is better not to wait for the Pi to bring up its
network by itself:

1. Over SSH, on any network: `calleja ap`. It says what to do, and after 4 s the Pi leaves its current network and
   brings up `Calleja-AP` (10.42.0.1). **The SSH connection drops**; the robot, if running, carries on as before (no
   need to relaunch it).
2. Laptop to the `Calleja-AP` network (it appears in ≈ 10 s; the key is kept with the others, outside the repo) and
   `ssh root@10.42.0.1`. GUIs with `robot_ip:=10.42.0.1`. Blue LED in **heartbeat** (L20/L21 in
   [`stair_climber_leds`](../../stair_climber_leds/README.md)).
3. To go back: `calleja ap off` (also drops SSH) and in ≈ 1 min `ssh root@calleja` over the usual network. If nobody
   joins `Calleja-AP` within 10 min, the Pi goes back to its networks by itself.

While the laptop is on `Calleja-AP` it has no internet. `calleja status` says which network the Pi is on (`red:`).
Details, automatic mode and trials: [`docs/red_pi`](../../docs/red_pi/README.md).

### Several people or agents on the Pi

Rules in [`reglas_pi.md`](reglas_pi.md), which `install.sh` installs as `/root/CLAUDE.md`. Summary: before launching
anything, `calleja status`; the robot, builds and servo calibration exclude each other. The launcher enforces it:

- `calleja start`/`tune` does not start while a build is running;
- `calleja build` does not build with the robot running, with the calibration GUI open, with another `colcon` or with
  another build (it is the `calleja-build` service: a single one, in the background, with low priority,
  `MAKEFLAGS=-j2`, `--symlink-install` and without tests: tests are run on the PC and in CI). Workspace dependencies
  that are not built on the Pi (e.g. `stair_climber_sim_sensors`) are ignored instead of failing the build.

Every `ssh root@calleja ...`, also without a terminal (an agent's commands), prints a warning on stderr if the Pi is
busy: robot, recording, build, calibration, teleop, emote, `ros2_control_node` or `colcon` launched by hand, and
load ≥ 3. It is done by `calleja busy --banner` at the start of root's `.bashrc`. With `export CALLEJA_WHO="<name>"`
before `calleja start|tune|build`, the warning says who launched it (otherwise, the SSH IP).

- `calleja start` without changes in the arguments, with the robot already running, does nothing (exits with 0). With
  other arguments, it refuses: use `calleja restart`.
- The service **does not start at Pi power-on**: always with `calleja start`.
- The Pi under-voltage is neither shown nor warned about (2026-12-17; `install.sh` also removes its messages from the
  kernel log). To see it: `vcgencmd get_throttled` (0x0 = fine).
- In SSH terminals, `.bashrc` sources the same environment (domain 42, `ROS_STATIC_PEERS`, libcamera last), so
  `ros2 topic ...` sees the robot without doing anything else.

Sequence for a staircase trial:

```bash
calleja start && calleja bag start escalera_$(date +%H%M)
calleja teleop                     # up to the riser; leave with Ctrl+C
calleja emote climb_178_real       # climb calibrated on the real robot (2026-12-18)
calleja stop
```

First autonomy test (robot charged, Pi freshly powered on, at the Lab III staircase):

```bash
calleja status                     # nobody else using the Pi; no calibration AVISO (warning)
calleja start && calleja bag start auto_$(date +%H%M)
# First measure the speeds with the new gait (stair_climber_bringup/tools/medir_gateo/README.md) and put them in
# stair_climber_manager/config/stairclimber_vision.yaml (+ calleja build stair_climber_manager with the robot stopped)
calleja auto                       # robot on the floor, 0.5-1 m from the staircase, facing it
calleja auto log -f                # Ctrl+C only stops watching the log
calleja auto stop                  # at any moment: brakes the robot
calleja stop
```

The autonomy (`stairclimber_vision.launch.py real_robot:=true`) uses the camera poses measured on the real robot and
the `climb_178_real` climb. **Brake:** while walking, `calleja auto stop` (≈ 2.5 s; the gait stops 0.6 s after the last
`/cmd_vel`). During a climb, `calleja auto stop` also cuts it and the robot stays still where it is (emote cancellation
in `lsrc_mov_control`, 2026-12-18; tested on the Pi with `dry_run`, without servos). If something does not respond,
`calleja stop` (≈ 3 s) stops everything. When `ros2_control` stops, the PCA9685 keeps the last pulse: the servos stay
still in their pose, they do not go limp. It stops by itself if the robot stops or crashes (`BindsTo`). Do not open
RViz or the GUI during the test: they load the Pi.

## Files

| File | What it is | Where it ends up on the Pi |
|---|---|---|
| `calleja` | The launcher (bash) | `/usr/local/lib/calleja/calleja`, linked from `/usr/local/bin/calleja` |
| `calleja_env.sh` | ROS environment in the right order | `/usr/local/lib/calleja/calleja_env.sh`; `/root/calleja_env.sh` is a link to it |
| `calleja-robot.service` | Robot service (`calleja _run` → `ros2 launch stair_climber_bringup robot.launch.py`) | `/etc/systemd/system/` |
| `calleja-status.service` | Supervisor + LEDs, enabled: starts with the Pi (`calleja _status` → `calleja_status.launch.py`) | `/etc/systemd/system/` |
| `calleja.env.example` | Local configuration: paths, `ROS_DOMAIN_ID`, laptop IPs (`CALLEJA_PEERS`), bag folder | `/etc/calleja.env` (not committed) |
| `reglas_pi.md` | Rules before running anything on the Pi (people and agents) | `/root/CLAUDE.md` |
| `install.sh` | Installer; can be repeated | — |

## Install or update

The scripts are not built: `install.sh` has to be run again every time they change. From the Pi, with the repo
updated:

```bash
calleja stop
~/calleja_ws/src/stair_climber/stair_climber_bringup/robot/install.sh
```

Or from the laptop, without touching the Pi's repo:

```bash
scp -r stair_climber_bringup/robot root@calleja:/root/calleja_robot_install
ssh root@calleja 'calleja stop; /root/calleja_robot_install/install.sh'
```

The first time, `install.sh` does the following:

- creates `/etc/calleja.env` and takes the `ROS_STATIC_PEERS` IP from the old `calleja_env.sh`;
- moves the old scripts in `/root` (`calleja_env.sh`, `calleja_robot.sh`, `calleja_teleop.sh`) to
  `/root/scripts_antiguos/`;
- adds the environment sourcing at the end of root's `.bashrc` and, at the start, the busy-Pi warning.

## Trials (2026-12-17, on the Pi, with `dry_run:=true`: no I2C, servos not moving)

| Test | Result |
|---|---|
| A stray process called `kinematic_translator` and `calleja start` | It does not start and lists the process; `calleja stop` kills it and ends with no robot processes |
| `calleja start dry_run:=true` | Active in ≈ 2 min. `check`: controllers active, `/front_distance` and `/camera` OK. Camera with libcamera v0.8.0 from `libcamera_ws` |
| `calleja start` again (same args), with other args, and `systemctl start calleja-robot` | None of them launches a second stack (1 `ros2_control_node`) |
| Two `calleja emote lift_feet` at once | The second refuses; the first ends in `SUCCEEDED` |
| `calleja bag start` 30 s | Starts after ≈ 20 s; 24 MB, with `/front_distance`, `/joint_states`, `/tf` and `/camera/camera_info`, without `/camera/image_raw`. A second `bag start` refuses |
| `calleja stop` | 3.5 s; no robot process alive |

2026-12-17, with the real Pi: during a `calleja build`, the warning shows in an `ssh root@calleja <command>` without a
terminal, and `calleja start dry_run:=true` and a second `calleja build` refuse.

Not tested yet: with the servos (without `dry_run`) and `calleja teleop` (it needs an interactive terminal).

## Supervisor and LEDs always on (`calleja-status`)

`install.sh` installs and **enables** the `calleja-status` service: on every Pi power-on it starts `robot_supervisor`
and `status_leds` ([`calleja_status.launch.py`](../launch/calleja_status.launch.py)), even if the robot is not running,
and restarts them if they crash (also if they are not built yet: it retries every 10 s). It does not depend on
`calleja-robot`, so if the robot crashes the LEDs show it. Its processes do not count as "robot processes"
(`calleja stop` does not stop them).

The supervisor knows what has to be running from the `calleja` files in `/run/calleja/`:

| File | Written by | What for |
|---|---|---|
| `robot.args` | `calleja start|tune|climb|calib` | What is required: sensors, camera, locomotion (see the supervisor README) |
| `robot.stopping` | `calleja stop`, while it stops | Deliberate stop: not a crash |
| `robot.failed` | `ExecStopPost` of `calleja-robot` (`calleja _stopped`) if `calleja stop` did not stop it | Robot crashed: LEDs E6. The next `calleja stop` or `start` deletes it |
| `build.what` | `calleja build` | What is being built (LEDs L08) |

Whether the unit is active it sees directly in `/sys/fs/cgroup/system.slice/` (without calling `systemctl`).

```bash
calleja leds             # service state
calleja leds log -f      # log: every LED change with its code ([L10] robot parado...) and the supervisor's
calleja leds restart     # restart it (e.g. after building stair_climber_supervisor or stair_climber_leds)
```

What each LED combination means: [`stair_climber_leds`](../../stair_climber_leds/README.md).
