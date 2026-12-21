# stair_climber_macro

Record an expert teleoperation (crawling + climbing) and replay it later, **segment by segment and watching the
robot**: a "big emote" that is not sent all at once. Meant for test 2: the obstacle is placed, Justo drives the robot
by hand to the staircase and climbs it, and on demo day it is replayed.

| Node | What it does |
|---|---|
| `macro_teleop` | Keyboard teleop (in a terminal) that sends `/cmd_vel` and the climb, and records them as a macro |
| `macro_player` | Replays a macro: each segment with its `cmd_vel` and its duration, and the emotes waiting for their result |

On the real robot they are used through the `calleja` launcher (`stair_climber_bringup/robot/`), not with `ros2 run`
by hand.

## Contents

1. [Usage on the real robot](#usage-on-the-real-robot)
2. [Saved macros](#saved-macros-macros)
3. [Macro format](#macro-format)
4. [Extracting a macro from a rosbag](#extracting-a-macro-from-a-rosbag-toolsbag_a_macropy)
5. [What `macro_player` watches](#what-macro_player-watches)
6. [Parameters](#parameters)
7. [In simulation](#in-simulation)
8. [Trials](#trials)
9. [Limitations](#limitations)
10. [Dependencies](#dependencies)

## Usage on the real robot

```bash
calleja start                       # normal robot (gait + camera + sonar)
calleja grabar evasion_1            # recording teleop (and a rosbag macro_evasion_1_HHMM with the camera as JPEG)
#   i forward | , backward | j / l turn | k or space stop
#   q / z  speed ±10 %  |  e climb climb_178_real (confirm with s)  |  x cancel the running emote
#   f finish and save (Ctrl+C also saves; if SSH drops, it is saved up to the last segment)
calleja play                        # lists the macros
calleja play evasion_1              # replay it (≈ 10 s to start)
calleja play evasion_1 paso_a_paso:=true   # step by step: each segment waits for 'calleja play continuar'
calleja play evasion_1 desde:=5     # start at segment 5 (e.g. after stopping halfway)
calleja play pausa | continuar      # pause / resume during a crawling segment (an emote cannot be paused)
calleja play stop                   # STOP: also halfway through a climb (the robot stays still)
calleja play log -f
```

For the demo (macros in the table below, robot on the `ev1` start mark, facing the pipe):

```bash
calleja play full_stairs            # avoids the pipe and climbs the 11 steps with climb_178_real (≈ 17.5 min)
calleja play full_stairs_rapido     # the same with the fast climb (≈ 12.3 min, not tested yet)
calleja play full_stairs desde:=23  # resume at the 3rd climb (climbs at segments 15, 19, 23, …, 55)
```

- Macros are saved in `stair_climber_macro/macros/<name>.yaml` (on the Pi, inside the repo) and **are never
  overwritten**: an existing name is rejected. The good ones are committed to the repo (`CODEOWNERS`: Justo reviews
  them).
- The robot starts the replay where and how it was when recording: **same start position and heading**. The replay
  is by time, as is (Justo's decision, 2026-12-18): it does not correct if the robot goes faster or slower that day.
- `calleja stop` also stops the macro. Recording or replaying excludes `calleja auto`, `teleop` and `emote`.

## Saved macros (`macros/`)

| Macro | What it does | Origin |
|---|---|---|
| `ev1` | Avoids the pipe and climbs 2 steps of the Lab III staircase (19 segments, 287 s) | Justo's teleop on the real staircase (rosbag `ev1`, 2026-12-18), converted with `tools/bag_a_macro.py` |
| `full_stairs` | `ev1` + 9 more climbs: avoids the pipe and climbs the 11 steps of flight 1 (55 segments, ≈ 17.5 min) | `ev1` repeating the block between its 1st and 2nd climb (pause 0.66 s, forward 3.08 s, pause, `climb_178_real`); the ≈ 22 s pauses before each climb (what `calleja emote` took to start while recording) are cut to 1 s |
| `full_stairs_rapido` | Same as `full_stairs` with `climb_178_real_rapido` (56.4 s per climb, ≈ 12.3 min) | Fast climb: `stair_climber_locomotion` README |
| `evasion_1_casa`, `evasion_2_casa` | `calleja grabar` tests at home (3 segments) | `calleja grabar`, 2026-12-19 |

Climbs 3-11 of `full_stairs*` were not recorded: they repeat the 2nd climb of `ev1`. You can start at any step with
`desde:=N` (climbs at segments 15, 19, 23, …, 55).

## Macro format

```yaml
nombre: evasion_1
grabada: '2026-12-18 18:40:12'
tramos:
  - {tipo: avanzar, duracion_s: 3.10, vx: 0.500, wz: 0.000, sonar_ini: 0.352, sonar_fin: 0.220}
  - {tipo: girar_der, duracion_s: 1.25, vx: 0.000, wz: -1.000, sonar_ini: 0.220, sonar_fin: 0.640}
  - {tipo: pausa, duracion_s: 1.20, vx: 0.000, wz: 0.000, sonar_ini: 0.640, sonar_fin: 0.638}
  - {tipo: emote, nombre: climb_178_real, duracion_s: 85.30, resultado: ok}
```

- The keys are in Spanish (`nombre` = name, `grabada` = recorded, `tramos` = segments, `duracion_s` = duration).
- `tipo` (type): `avanzar` (forward), `retroceder` (backward), `girar_izq` (turn left), `girar_der` (turn right),
  `pausa` (pause) — the `cmd_vel` `vx`, `wz` during `duracion_s` — or `emote`. `sonar_ini`/`sonar_fin` (m) are
  informative (to compare with what the robot measures when replaying).
- It can be edited by hand: change durations or speeds, delete segments or add an emote. An emote that ended
  `cancelado` (cancelled) or `fallo` (failed) when recording makes `play` refuse until it is edited.
- The time before the first key and the pause after the last motion are not recorded.
- Default speed: the gait reference (0.5 m/s, 1.0 rad/s, factor 1 of `speed.*` in `stair_climber_locomotion`), the same
  as `teleop_twist_keyboard`.

## Extracting a macro from a rosbag (`tools/bag_a_macro.py`)

For a teleoperation done with `calleja teleop` + `calleja emote` and recorded with `calleja bag` (without
`calleja grabar`):

```bash
source /opt/ros/jazzy/setup.bash
python3 stair_climber_macro/tools/bag_a_macro.py ~/Escritorio/calleja_rosbags/ev1 ev1 ev1.yaml
```

- `/cmd_vel`: consecutive equal messages less than 0.6 s apart form a segment (from the first to the last); the time
  between segments, a pause. In `ev1` there were no gaps over 0.6 s inside the segments (the robot did not stop).
- Emotes: from the `foot_trajectory_generator` `/rosout` ("Playing emote" … "Emote finished"). `/cmd_vel` received
  during an emote is discarded (the FTG ignores it too).
- An existing file is not overwritten.

## What `macro_player` watches

| Situation | What it does |
|---|---|
| At start-up: no `/front_distance`, `/joint_states` or emote server for `start_wait_s` (60 s) | `FAILED` |
| While crawling: `/front_distance` (> 0.5 s) or `/joint_states` (> 1 s) is lost | Stops the robot and freezes the segment clock; if it does not come back within `sensor_wait_s` (5 s), `FAILED` |
| Emote rejected or ending badly | `FAILED` |
| Emote that ends in less than 80 % of the recorded time (`min_emote_fraction`) | `FAILED` (it was not done in full) |
| Emote not finished after 1.5 × the recorded time + 20 s | Cancels it and `FAILED` |
| `parar` (stop), SIGINT (`calleja play stop`, `calleja stop`) | `cmd_vel` 0 and cancels the running emote: the robot stays still where it is |

State on `/calleja/behavior_state` (the LEDs read it): `MACRO: tramo 3/12 ...` (segment 3/12), `PAUSED: ...`,
`DONE(n): ...` (n = emotes done), `FAILED: ...`, `STOPPED: ...`. When it ends, the node exits by itself after 2 s.

## Parameters

| Node | Parameter | Default | What it is |
|---|---|---|---|
| both | `file` | (mandatory) | Path of the macro YAML |
| both | `cmd_vel`, `range_topic`, `emote_action` | `/cmd_vel`, `/front_distance`, `/stair_climber/execute_emote` | Robot interfaces |
| `macro_teleop` | `name` | the file name | Macro name |
| `macro_teleop` | `linear`, `angular` | 0.5 m/s, 1.0 rad/s | Initial speed (q/z change it) |
| `macro_teleop` | `climb_emote` | `climb_178_real` | Emote of the e key |
| `macro_player` | `start_segment`, `step_mode` | 1, false | `desde:=` and `paso_a_paso:=` of `calleja play` |
| `macro_player` | `sensor_timeout_s`, `joints_timeout_s`, `sensor_wait_s`, `start_wait_s` | 0.5, 1.0, 5, 60 s | Watching (table above) |
| `macro_player` | `min_emote_fraction`, `emote_timeout_margin_s` | 0.8, 20 s | Emote checks |
| `macro_player` | `command_topic`, `command_file` | `/calleja/macro/command`, empty | Commands `pausa`, `continuar`, `parar` (pause, resume, stop; `calleja` uses the file `/run/calleja/play.cmd`: ≈ 0.1 s, against ≈ 15 s for `ros2 topic pub` on the Pi) |
| `macro_player` | `state_topic`, `joint_states_topic` | `/calleja/behavior_state`, `/joint_states` | |

## In simulation

```bash
ros2 launch stair_climber_bringup simulation.launch.py
# in a terminal (the teleop needs a keyboard):
ros2 run stair_climber_macro macro_teleop --ros-args -p file:=/tmp/prueba.yaml
ros2 run stair_climber_macro macro_player --ros-args -p file:=/tmp/prueba.yaml -p use_sim_time:=true
ros2 topic pub --once /calleja/macro/command std_msgs/msg/String "{data: parar}"
```

## Trials

Also in [`docs/ensayos.md`](../docs/ensayos.md).

### Gazebo, 2026-12-18 (with the emote cancellation of `lsrc_mov_control`)

| Trial | Result |
|---|---|
| Recording with the keyboard (in a pty): forward, turn, stop, `lift_feet`, backward, `f` | 6 segments saved; crawling keys during the emote are ignored; the final pause is not recorded |
| Replaying that macro, measuring `/cmd_vel` | Segments of 3.1 / 2.05 / 2.0 s against 3.05 / 2.05 / 2.05 recorded; pauses + emote 14.8 s against 14.6; `DONE(1)` and it exits by itself |
| Same with `use_sim_time:=true` | Same (before the fix, the initial wait was counted from time 0 and failed) |
| `pausa` for 3 s halfway through a 4 s backward segment, then `continuar` | 1.7 + 2.35 = 4.05 s backward, 3.0 s stopped |
| `parar` 6 s into `climb_178_real` | `STOPPED`; the KT cuts the climb at 6.3 s and the robot stays still |

### On the Pi, `dry_run:=true` (no I2C or servos), night of 2026-12-18

| Trial | Result |
|---|---|
| `calleja grabar` with keys (pty): forward, turn, stop, `e` + `s` (whole `climb_178_real`), turn, `f` | 6 segments; climb `ok` in 85.0 s; real sonar (≈ 0.95 m) in each segment; 18 MB rosbag with images |
| `calleja play` of that macro | `DONE(1)` |
| `calleja play stop` 12 s into the climb | `STOPPED`; the KT cuts the step at 13.2 of 84.6 s and the FTG stays still; the command takes 1.2 s |
| `calleja grabar` with the climb cancelled with `x` | It is left as `resultado: cancelado` (12.05 s); `macro_player` refuses to replay it (tested on the PC) |
| Build on the Pi | `stair_climber_macro` 7 min 45 s (`-j1`); `lsrc_mov_control` 22 min (`calleja build -j1`; with `-j2` it ran out of RAM) |

### Real robot, 2026-12-19 (at Justo's home, floor different from Lab III)

| Trial | Result |
|---|---|
| `calleja grabar` × 2 (`evasion_1_casa`, `evasion_2_casa`) | Recorded, with rosbags with images (40 and 25 MB) |
| `calleja play ev1` (macro extracted from the Lab III rosbag) | `DONE(2)`: 19 segments with the recorded durations (e.g. 5.80 s against 5.78, 20.90 against 20.88) and both climbs finished well; no sonar or `/joint_states` losses. Justo: "it is very good". What the robot did on the home floor is not comparable with Lab III |
| `dry_run:=true`: `calleja play full_stairs_rapido desde:=51` and `full_stairs desde:=51` | Both `DONE(2)`; fast climb 56.8 s (61.5 s per step with the forward segment), normal 85 s (89.9 s). Without servos: it says nothing about whether it climbs |

## Limitations

- **By time, without feedback** (Justo's decision, 2026-12-18): it repeats the commands, not the displacements. The
  motion also depends on the gait and the floor: a macro recorded at Lab III drifts on another floor, and if the gait
  is recalibrated it no longer does the same. The error accumulates segment by segment: same start mark and short
  macros.
- **Repeated climbs that were not recorded:** in `full_stairs*`, if a step ends up different (robot turned or further
  from the riser), the following climbs do not correct it; it only stops if a climb ends badly or too early.
- **Time per step:** with `climb_178_real` it is ≈ 90 s per step (the rubric asks for ≤ 1 min); with
  `climb_178_real_rapido`, ≈ 61 s, not tested with the robot.
- **Stopping halfway through a climb** needs `lsrc_mov_control` with emote cancellation (PR #2 of
  `legged_servo_robot_control`, 2026-12-18); without it, the climb goes on to the end.

## Dependencies

`rclcpp`, `rclcpp_action`, `geometry_msgs`, `sensor_msgs`, `std_msgs`, `lsrc_interfaces` (`ExecuteEmote` action),
`yaml-cpp`. Tests: `colcon test --packages-select stair_climber_macro` (macro reading and writing).
