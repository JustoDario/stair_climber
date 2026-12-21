# Raspberry Pi of the Calleja robot: rules before running ANYTHING

`install.sh` installs it as `/root/CLAUDE.md` (source in the repo: `stair_climber_bringup/robot/reglas_pi.md`). The
rules are for people and for AI agents (Claude, Codex...). Several people can work on the Pi at once over SSH, and it
is a Pi 3B with 1 GB of RAM: two heavy jobs at once saturate it, and two programs commanding the PCA9685 make the
servos fail (it happened on the staircase on 2026-12-16).

## 1. Look before you launch

```bash
calleja status     # robot, recording, build, robot processes and load
calleja busy       # summary of what is using the Pi ("la Pi está libre" = the Pi is free, if nothing)
```

Every `ssh root@calleja ...` prints `=== calleja: la Pi está OCUPADA ===` (the Pi is BUSY) on stderr with what is
running. **If you see it, do not launch anything that clashes with it**: wait, or ask the person who launched it (they
appear in the warning). So that others know who you are: `export CALLEJA_WHO="<name> (<task>)"` before
`calleja start|tune|climb|build`.

## 2. What can run at the same time

| Running | Allowed | NOT allowed |
|---|---|---|
| Robot (`calleja start` / `tune` / `climb`) | `calleja teleop`, `emote`, `bag`, `check`, `auto`, `grabar`, `play` (only with `calleja start`; they exclude each other and `teleop`), reading topics | building, calibrating servos, another `ros2 launch`, another robot |
| Build (`calleja build`) | reading files, `git`, editing | starting the robot, calibrating, another build |
| Servo calibration (`servo_calibration`) | reading files | starting the robot, building, another calibration |
| Nothing | anything, through the commands below | |

## 3. How each thing is done

- **Robot:** only `calleja start [args]`, `calleja tune`, `calleja climb`, `calleja stop` (a systemd service: one
  instance). Never `ros2 launch stair_climber_bringup robot.launch.py` by hand.
- **Build:** only `calleja build <package>...` (or `all`). It runs in the background, one at a time, with low priority
  and `MAKEFLAGS=-j2`. Progress: `calleja build log -f`. Never `colcon build` by hand. `lsrc_mov_control` takes
  ≈ 20 min.
- **Calibrate servos:** `calleja stop` first; a single GUI; close it when done. The post-calibration (µs) is
  `calleja calib` (it counts as the robot running: it goes through the service).
- **Stop something:** `calleja stop`, `calleja build stop`, `calleja bag stop`. Never `pkill -f` or `killall` on
  processes you did not launch.
- **Record:** `calleja bag start|stop` (without the raw image, which saturates the Pi).
- **Protected calibrations** (climb `climb_178_real`, real gait, servos): do not press Save in `calleja climb`/`tune`
  and do not edit those files unless you are deliberately recalibrating. `calleja status` warns if they changed.
- **Rescue network:** `calleja ap` / `calleja ap off` change the Pi's network and **drop every SSH connection** (other
  people's too). Only with permission from whoever is using the Pi. If `calleja status` says `red: Calleja-AP`, log in
  with `ssh root@10.42.0.1` from that network.

## 4. When you finish

Leave the Pi as you found it: stop what you launched and check with `calleja status` that nothing of yours is still
alive. Whatever you change on the Pi (packages, network configuration, files outside the repo) is written down in the
repo (`docs/robot_real/`, `docs/red_pi/`, `/root/calleja_ws/README.md`).
