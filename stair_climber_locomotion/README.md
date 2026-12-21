# stair_climber_locomotion

Calleja's crawl (F0) with [legged_servo_robot_control](https://github.com/JustoDario/legged_servo_robot_control)
(`lsrc`): the robot configuration for the framework, its emotes and the **leg IK** as a plugin.

```
/cmd_vel ──► foot_trajectory_generator ──► kinematic_translator ──► /legs_controller (JointTrajectoryController)
             (lsrc: gait CPG, emotes)       (lsrc + StairClimberLegIK)
```

The package was created with `ros2 run lsrc_mov_control create_robot_package stair_climber --configuration biped`.

## Usage

```bash
# Simulation + controllers + crawl (locomotion:=false not to launch the crawl). The launch defaults
# (servo_effort 2.40 N m of the DS3225, front_ballast_kg 0.1) are the ones the YAML was tuned with
ros2 launch stair_climber_bringup simulation.launch.py

# Keyboard teleoperation (keys: see the table below)
ros2 run teleop_twist_keyboard teleop_twist_keyboard

# Test emote: lift both feet 30 mm and put them down
ros2 action send_goal /stair_climber/execute_emote lsrc_interfaces/action/ExecuteEmote "{emote_name: lift_feet}"

# Climbing one step of the Lab III staircase (178-179 mm, see "Climb"): casters ≈ 14 cm from the riser
ros2 launch stair_climber_bringup simulation.launch.py x:=0.30
ros2 action send_goal --feedback /stair_climber/execute_emote lsrc_interfaces/action/ExecuteEmote "{emote_name: climb_178}"
# The same on the 150 mm test staircase (y = 2 m): x:=0.30 y:=2.0 ... and emote climb_150

# On the real robot it is launched by stair_climber_bringup robot.launch.py (locomotion:=false not to), with gait:=real
# Only the locomotion (with the simulation or the robot already running)
ros2 launch stair_climber_locomotion stair_climber_locomotion.launch.py use_sim_time:=true
```

## Adjustable speed

The speed requested on `/cmd_vel` changes the gait **frequency**. The lsrc FTG does it with `speed.*` from
`config/stair_climber_locomotion.yaml`. Step length and posture do not change, so the feet keep landing where they were
tuned.

- At 0.5 m/s (turns: 1 rad/s), the gait runs exactly as tuned (factor 1). It is the speed `teleop_twist_keyboard`
  starts with: **`q`/`z` raise or lower the speed by 10 %** (`w`/`x` only the linear one, `e`/`c` the turning one).
- Limits (estimated, 2026-12-17): factor between 0.5 and 2.5, never more than 2 Hz.
- Gradual change: on start-up it begins at 0.6 at most and goes up 0.6 per second; speed changes while walking take
  effect on the next step.
- Safety brake: the KT stretches any step that would turn a servo faster than 90 % of its URDF velocity (DS3225 at
  5 V: 6.54 rad/s) and warns with `Step slowed down`.

Gazebo trial (2026-12-17, simulation gait, forward, measured over the last 12 s of 22 s):

| `linear.x` (m/s) | Factor | Frequency | Forward speed | Heading |
|---|---|---|---|---|
| 0.25 | 0.5 | 0.35 Hz | 7.1 mm/s | −0.5° |
| 0.5 | 1.0 | 0.7 Hz | 11.6 mm/s | +0.9° |
| 1.0 | 2.0 | 1.4 Hz | 18.7 mm/s | +4.6° |
| 1.25 | 2.5 | 1.75 Hz | 19.0 mm/s | +9.2° |

In Gazebo, beyond 1.4 Hz almost no speed is gained and the robot turns more. On the real robot it has to be measured
(see [`medir_gateo`](../stair_climber_bringup/tools/medir_gateo/README.md)).

## Tuning the gait on the real robot (gait tuner)

The gait in `config/stair_climber_locomotion.yaml` was tuned in Gazebo. On the lab floor the feet slip and the crawl
is slow. The **gait tuner** (from lsrc, based on COCO's `cpg_params_tester`) keeps the robot doing a motion while you
change its gait from a GUI on the laptop. Each change applies on the next step, so you see it on the real floor. On
save, the gait goes to `config/stair_climber_gait_real.yaml`, which only the real robot loads (`robot.launch.py`,
`gait:=real`). The simulation keeps the gait from the main YAML.

```bash
# 1. On the Pi (ssh root@calleja): robot in tuning mode. gait_tuner + KT instead of the locomotion, no sensors
calleja tune
# 2. On the laptop (repo built, with lsrc_gait_tuner_gui): the GUI
ros2 launch stair_climber_locomotion gait_tuner_gui.launch.py robot_ip:=<Tailscale IP of the Pi>
# 3. Tune it (see below), press Save, and go back to the normal robot with the new gait
calleja stop && calleja start
```

![Gait tuner GUI](doc/gait_tuner_gui.png)

- **Motion:** buttons `1`-`4` (Forward, Backward, Turn left, Turn right) start it and the robot repeats it
  continuously. **Space** stops it. If the GUI closes or the network drops, the robot stops by itself within 1 s.
- **Parameters** of the motion on screen (keys or `−`/`+`, Shift = x5):
  - duty factor, frequency, step length and height, opening during the swing;
  - posture: feet forward/back (x), apart (|y|) and height (z). Lowering z loads the feet more, so they push harder
    and slip less;
  - step scale per leg, to correct the heading.
- The robot rejects out-of-range values (in red). Example: frequency above 2 Hz.
- **Save (Ctrl+S):** the Pi writes `config/stair_climber_gait_real.yaml` in its repo and the GUI writes the same file in
  the laptop's repo, ready to commit.
- **Robot warnings:** feet the IK cannot reach, steps slowed down by the servo speed...
- Without the GUI: `ros2 topic pub -r 5 /stair_climber/gait_tuner/command std_msgs/msg/String "{data: forward}"` and
  `ros2 param set /stair_climber/gait_tuner movement.forward.frequency_hz 1.0` (see the lsrc_mov_control README).

The GUI needs to see the Pi over DDS. The launch sets, for the GUI only, `ROS_DOMAIN_ID=42`, subnet discovery and
`ROS_STATIC_PEERS=<robot_ip>`. The Pi has to know the laptop's IP (`CALLEJA_PEERS` in `/etc/calleja.env`).

Tested in Gazebo (2026-12-17): the robot walks with the tuner as with the FTG (+152 mm in 16 s). Changes apply while
walking (0.7 → 1.4 Hz: from 12.4 to 14.2 mm/s), out-of-range values are rejected and they are saved on the robot. The
GUI was tested with keys on a virtual display. Killing the GUI while walking, the robot stops within 1 s. The real-robot
gait was then tuned with it (`stair_climber_gait_real.yaml`, recalibrated with the weights on 2026-12-18).

## Tuning the climb on the real robot (climb tuner)

On the real robot `climb_178` does not climb even the first step (2026-12-17). Phase 1 (approach) runs long, and in
phase 2 the head separates from the wall and the robot falls backwards. Also, when tucking the legs the tibia does not
fold as much as in simulation and pushes against the riser. The **climb tuner** splits the climb into phases. Each
phase has a few physical parameters and starts from the pose the previous one ends in. That way a phase can be
adjusted, repeated until it works and then you move on to the next. With the defaults, the climb is **exactly
`climb_178`** (checked point by point by the `test_climb_recipe` test).

```bash
# 1. On the Pi (ssh root@calleja): robot in climb tuning mode. climb_tuner + KT instead of the locomotion
calleja climb
# 2. On the laptop (repo built, with stair_climber_climb_tuner_gui): GUI (rviz:=true adds the twin in RViz,
#    but on the real robot it loads the Pi: better without it)
ros2 launch stair_climber_climb_tuner_gui climb_tuner_gui.launch.py robot_ip:=<Tailscale IP of the Pi>
# 3. Tune phase by phase (stair_climber_climb_tuner_gui README), press Save and go back to the normal robot
calleja stop && calleja start && calleja emote climb_178_real
```

Phases and parameters (mm relative to the coxa axis, like the emotes; `apertura` (opening) = dy over the closed hip;
both legs do the same). The parameter names are the YAML keys, in Spanish:

| Phase | What it does | Parameters |
|---|---|---|
| 1. Approach | Walking cycles up to the riser; the last ones square the head against it | `ciclos` (cycles, 16), cycle positions, times (`t_empuje` = push speed) |
| 2a. Move the feet forward | Each foot lifts, moves forward with the hip open and lands | `x` (12), `apertura` (80), `z_aire`, `z_apoyo`, times |
| 2b. Push closing the hip | The feet push down while the hip closes | lists `aperturas`, `z`, `tiempos` (one point per element), `x` (−50) |
| 2c. Full push | The legs extend: the head rises above the tread | `z_fondo` (−239), **`deriva_x`** (x drift, 0; negative = the feet move back and push the body forward, against the wall), `duracion` (7.31) |
| 3. Advance and lower the head | Feet back (the body moves forward) and the head comes down flat on the tread | `x_avance`, `z_avance`, `s_por_mm`, `x_bajo`, `z_bajo`, `t_bajar`, `t_espera` |
| 4. Re-step and push | Each foot moves forward; then both push backwards | **`empujes`** (pushes, 3), **`s_por_mm`** (0.08 s/mm = push speed), `x_repisar`, `x_empuje`, `x_fin`, z heights, times |
| 5. Tuck the legs | The body lowers; each leg goes over the edge and lands on top | `z_cuerpo`, `apertura_subir`, `z_aire`, `x_colocar`, `apertura_colocar`, `z_apoyo`, times |
| 6. Final cycles | Walking on the tread and back to standby | like phase 1 (`ciclos` = 4) |

Also, `comun.*` (common: standby, foot y reference and `dt`) and `editados.<fase>` (keyframes edited by hand in the
GUI, in groups of 8: index, t, x/opening/z left and right).

- **How the robot moves:** the climb tuner replaces the FTG (like the gait tuner): the KT asks it for steps of ≤ 1 s,
  so STOP acts in less than 1 s and the KT watchdog does not cut the long phases. The KT does the IK, clamps to the
  URDF limits and slows down the segments that would exceed the servo speed.
- **Before moving:** every point of the phase is checked with the IK and with the `/robot_description` limits (those of
  the calibrated `servo_ranges.yaml`). If a point cannot be reached or goes over a limit, the phase is not run and the
  message says which and when. A phase only runs if the feet are in its start pose (±2 mm); otherwise «Ir al inicio»
  (go to start) takes them there slowly (20 mm/s, cosine).
- **Global speed:** `velocidad` (0.2-1.0) stretches the times of every phase only when running; the saved recipe does
  not change.
- **Save:** the Pi writes `config/climb_178_real.yaml` (the recipe: loaded when `calleja climb` starts and tuned
  further) and the emote **`climb_178_real`** at the end of `config/stair_climber_emotes.yaml` (block marked with
  `# [climb_tuner]`; the other emotes are not touched). The GUI writes the same files in the laptop's repo. The
  simulation does not change: `climb_178` stays the same.
- **Attempt notes:** «Salió bien» (it worked) / «Falló» (it failed) + text are appended on the Pi to
  `config/climb_178_real_intentos.yaml` with the parameters of the last phase run. Move them to
  [`docs/ensayos.md`](../docs/ensayos.md) when done.
- Without the GUI: `ros2 topic pub --once /stair_climber/climb_tuner/command std_msgs/msg/String "{data: 'ejecutar 0'}"`
  (`ir_inicio K`, `ejecutar K`, `ejecutar_desde K [pausa]`, `continuar`, `parar`: go to start, run, run from, resume,
  stop) and `ros2 param set /stair_climber/climb_tuner fase.empuje_fondo.deriva_x -20.0`.
- In Gazebo: `ros2 launch stair_climber_locomotion climb_tuner.launch.py recipe:=sim use_sim_time:=true` with
  `simulation.launch.py locomotion:=false`, and the GUI with `domain_id:=<the simulation's> recipe:=sim`.

Tested in Gazebo (2026-12-17): the 8 phases run one by one climb the first step (base z from 0.048 to 0.22 m). A phase
launched without being at its start is rejected, and the saved emote is identical to `climb_178` (1222 points). The GUI
was tested on a virtual display: it reads the robot's parameters, changes them (also `deriva_x` and a keyframe,
symmetric), runs phases and shows the margin to the limits. On the real robot, the climb was then tuned with it on the
Lab III staircase (2026-12-18, `climb_178_real`).

### Fast climb `climb_178_real_rapido` (2026-12-19)

Copy of `climb_178_real` with the times divided by 1.5 (84.6 → 56.4 s, to get closer to ≤ 1 min per step): same foot
positions, not tuned separately. It is generated by `tools/acelerar_emote.py` in its own block of the emotes YAML
(`# [acelerar_emote] ...`), so `climb_178_real` does not change and the climb tuner does not delete it on save. If
`climb_178_real` is recalibrated, it has to be generated again:

```bash
python3 stair_climber_locomotion/tools/acelerar_emote.py stair_climber_locomotion/config/stair_climber_emotes.yaml \
  climb_178_real climb_178_real_rapido 1.5
```

[H] Faster may slip or fall backwards: the climb was tuned almost statically (2 s pushes, 1 s waits). The KT slows down
the steps that exceed 90 % of the servo speed, so it may last somewhat more than 56.4 s.

## Protected real-robot calibrations

The real-robot climb was tuned on the Lab III staircase on **2026-12-18** (Justo: it climbs the staircase with
`climb_178_real`). These calibrations **are not overwritten by accident**:

| Calibration | File |
|---|---|
| Climb recipe | `config/climb_178_real.yaml` |
| Climb emote | `climb_178_real` in `config/stair_climber_emotes.yaml` (the other emotes do not count) |
| Real-robot gait | `config/stair_climber_gait_real.yaml` (recalibrated with the weights on 2026-12-18) |
| Servos | `stair_climber_description/config/servos.yaml` and `servo_ranges.yaml` |

- **CI fails** if any of them changes and does not match its fingerprint in `config/calibracion_protegida.yaml`
  (SHA-256 of the content; comments, such as the save date, do not count). Checked by
  [`tools/calibracion_protegida.py`](tools/calibracion_protegida.py). On the Pi, `calleja status` warns if one does
  not match.
- **CODEOWNERS:** changes to those files request Justo's review.
- **Good version marked with a tag:** `calibracion-real-2026-12-18`. To restore a file:
  `git checkout calibracion-real-2026-12-18 -- stair_climber_locomotion/config/climb_178_real.yaml`.

**Recalibrating** (e.g. the gait with the weights) is normal and not blocked: the tuner saves as always; after testing
it on the robot, in the same commit:

```bash
python3 stair_climber_locomotion/tools/calibracion_protegida.py --actualizar "gait real recalibrado con los pesos"
```

AI agents: do not touch these files or update the fingerprints unless Justo asks.

## Topics and interfaces

The nodes run in the `/stair_climber` namespace (argument `robot_name`).

| Interface | Type |
|---|---|
| `/cmd_vel` (sub) | `geometry_msgs/Twist`: forward, backward, forward in an arc and turn in place. Other motions are ignored. |
| `/stair_climber/execute_emote` (action) | `lsrc_interfaces/ExecuteEmote` |
| `/stair_climber/shutdown` (srv) | `std_srvs/Trigger`: goes back to standby and stops moving |
| `/stair_climber/gait_tuner/command`, `/state`, `/save` | Only in tuning mode (gait tuner, see above) |
| `/stair_climber/climb_tuner/command`, `/state`, `/nota`, `/guardar` | Only in climb tuning mode (climb tuner, see above) |
| `/legs_controller/follow_joint_trajectory` (action client) | Trajectories of the 6 joints |
| `/robot_description` (sub) | Joint limits (from the URDF) |

## Files

| File | Contents |
|---|---|
| `config/stair_climber_locomotion.yaml` | Legs, joints, origin of each leg (hip axis), standby pose, IK and gait parameters (simulation), speed (`speed.*`) and gait tuner (`tuner.*`) |
| `config/stair_climber_gait_real.yaml` | Real-robot gait: loaded on top of the previous one in `robot.launch.py`. Written by the gait tuner on save. Tuned with the weights on 2026-12-18; protected (see above) |
| `launch/stair_climber_locomotion.launch.py` | FTG + KT (`gait:=sim` by default, `gait:=real` on the real robot) |
| `launch/gait_tuner.launch.py` | gait_tuner + KT, for tuning (`calleja tune`; `gait:=sim use_sim_time:=true` to try it in Gazebo) |
| `launch/gait_tuner_gui.launch.py` | Gait tuner GUI on the laptop (`robot_ip:=`) |
| `launch/climb_tuner.launch.py` | climb_tuner + KT, to tune the climb (`calleja climb`; `recipe:=sim use_sim_time:=true` in Gazebo) |
| `config/climb_178_real.yaml` | Real-robot climb recipe (written by the climb tuner on save; if it does not exist, it starts from `climb_178`). Tuned on 2026-12-18; protected |
| `config/calibracion_protegida.yaml`, `tools/calibracion_protegida.py` | Fingerprints of the real-robot calibrations and their check (CI) |
| `tools/acelerar_emote.py` | Generates a faster copy of an emote (e.g. `climb_178_real_rapido`) |
| `src/climb_recipe.cpp`, `include/.../climb_recipe.hpp` | The climb split into phases with their parameters (`climb_recipe` library, also used by the GUI) |
| `src/climb_tuner.cpp` | `climb_tuner` node |
| `test/test_climb_recipe.cpp` | The default recipe reproduces `climb_178` point by point; writing of the recipe and the emote |
| `config/stair_climber_emotes.yaml` | Emotes (foot trajectories): `lift_feet`, the simulation climbs (`climb_178`, `climb_150`) and the real-robot ones (`climb_178_real`, `climb_178_real_rapido`) |
| `src/stair_climber_leg_ik.cpp` | Analytical leg IK (hip + femur + tibia) |

## Leg IK

- **Hip:** rotates the leg plane about the x axis until the foot lies in that plane (at `lateral_offset_mm` from the hip
  axis, with the foot below).
- **Femur and tibia:** planar 2-link chain from the femur axis (`femur_pivot_mm`) to the tibia tip. The knee-up
  solution is chosen (`knee_sign`).
- It returns the angles in the URDF convention (servo angle in [0, π]; π/2 = leg in the sagittal plane). The KT clamps
  them to the URDF limits.
- The parameters (`ik.left.*`, `ik.right.*`) were measured on the URDF with forward kinematics (2026-12-07; the tibia,
  again on 2026-12-09 for the long tibia with the normal sock: `tibia_length_mm` 115.1 → 154.5, `lateral_offset_mm`
  37.6 → 36.2, `tibia_zero_rad` +0.014 rad). The "foot" is the vertex of the sock mesh furthest from the tibia axis.
  Left and right differ slightly because of the CAD. **Check [verified]:** on 4000 random poses within the limits,
  FK(IK(p)) = p with a maximum error of 0.003 mm. In Gazebo, standby gives the crawl pose with an error < 1e-4 rad.
- **If the tibia mesh, the sock (`foot:=large`) or the CAD changes, these parameters must be measured again.** With the
  large sock they would be `tibia_length_mm` 164.5 / 164.3, `lateral_offset_mm` 36.1 / −36.9 and `tibia_zero_rad`
  0.71589 / −2.42775 (left / right), but neither the gait nor the climb has been tested with it.
- **Dead zone:** with a 116 mm femur and a 154.5 mm tibia, the foot cannot get closer than ≈ 38 mm to the femur axis
  (e.g. x = −52 with the coxa closed and the foot at floor height, the old folded crawl pose).

## Crawl gait (estimated: tuned in simulation on 2026-12-08)

Since 2026-12-07 the robot has **no casters under the head** (those of the new head, from 2026-12-13, are on the front
face and do not touch the floor): the bottom plate of the head rests on the floor (z = −41.9 mm relative to the hip
axis). It also carries a **100 g front ballast** (`front_ballast_kg:=0.1`), which the climb needs (see "Climb"). The
tests in this section were done like that and with `servo_effort:=5.0`.

- Both legs push at the same time (`gait_phases: [0, 0]`), with **symmetric trajectories**: there is no per-leg trim
  (`leg_step_scale`). A trim tuned in simulation compensates the mass distribution of the model, which will not be the
  real robot's.
- **Principle:** the stance only uses the part of the stride in front of the centre of mass, with the foot from
  x = +15 to x = −10 mm relative to the hip axis. That way the feet carry the weight (the head almost lifts) and push
  without slipping.
  - With long strides (foot down to x = −95), at the end of the stance the head carries almost all the weight and its
    friction brakes. Progress then depends on slipping, and any asymmetry of the model turns into turning.
  - To put the foot at x = +15 the femur needs the coxa open: the feet go 80 mm further out (y = ±117.6 mm).
- **Standby = walking pose** (`leg.<name>.standby_mm`: x = 2.5, coxa open, z = −45.4; it was −42.5 until the new head,
  whose base sits 2.9 mm lower relative to the hips). With a standby different from the walking pose, the first step
  drags the feet along the floor and the robot turns ≈ 12° when starting.
- **Results in Gazebo** (`cmd_vel` vx = 0.05 m/s, floor μ = 1, 100 g ballast, same trajectories on both legs):

| Stance (foot x) | Parameters (forward) | Progress | Turn |
|---|---|---|---|
| +5 → −95 mm (coxa open the whole cycle) | duty 0.75, 0.6 Hz, step 100, height 35 | +146 mm/12 s | +50° |
| +5 → −95 mm, the coxa opens only in the swing (`step_out_mm: 80`) | same | +143 mm/12 s | +88° (no ballast) |
| Previous gait: −22 → −82 mm (coxa closed) | duty 0.9, 0.8 Hz, step 60, height 12 | +25 mm/12 s | +16° |
| **+15 → −10 mm (chosen), standby = walking pose** | duty 0.4, 0.7 Hz, step 25, height 27 | **+161 mm/16 s** | **+1.1°** (lateral 0.2 mm) |
| same, standby with the coxa closed | same | +84 mm/12 s | −11° (all in the first step) |
| +15 → −10 mm with emote cycles (no `cmd_vel`) | 2 s per cycle | ≈ 23 mm per cycle | +2.2° in 8 cycles |

### Backward and turn in place (2026-12-08, with the bottom lid of the head)

Same principle as forward: short stance around the standby (in front of the centre of mass) and a 27 mm swing. The
previous parameters (duty 0.75, 0.8 Hz, step 40, height 20) were those of the old crawl pose.

| Motion (`cmd_vel`) | Parameters | Result |
|---|---|---|
| Forward (vx = 0.05), with lid | duty 0.4, 0.7 Hz, step 25, height 27 | +323 mm/30 s, −2.0°, lateral 3.6 mm |
| Backward (vx = −0.05), previous parameters | duty 0.75, 0.8 Hz, step 40, height 20 | −189 mm/16 s, +6.4°, lateral 10.6 mm |
| Backward, variants tried | duty 0.4-0.75, step 25-35, height 27 | −142 to −212 mm/16 s, turn ≤ 0.7°, lateral ≤ 2.3 mm |
| Backward, step 45 | duty 0.5, 0.7 Hz, step 45, height 27 | −568 mm/30 s, but +3.3° and 17 mm lateral |
| **Backward (chosen)** | duty 0.4, 0.7 Hz, step 35, height 27 | **−449 mm/30 s, +0.4° to +0.9°, lateral 4-4.5 mm** |
| Turn left (wz = 0.5), previous parameters | duty 0.75, 0.8 Hz, step 40, height 20 | +54° in 16 s |
| **Turn (chosen)**, left / right | duty 0.5, 0.7 Hz, step 35, height 27 | **+80 to +87° / −79° in 20 s** |

- **Turns:** the robot always turns about the same point, about 20 mm in front of `base_link` (≈ 18 mm behind the
  front face). That is why `base_link` shifts 15-25 mm in a 90° turn: it is a turn in place, not drift.
- **Forward in an arc** (vx and wz at once, the framework's `v + ω × r` arc): it turns ≈ 3 times less than requested.
  With wz/vx = 3 m⁻¹ (requested radius 333 mm) the radius is ≈ 1 m (+10.6° in 186 mm; −11.2° in 192 mm to the right).
  Fixing it needs a change in the framework (arc gain), not in these parameters.
- **Pending:** test the sensitivity to a different centre of mass (no ballast or ballast moved).

### With the long tibia and the normal sock (2026-12-09)

With the same gait parameters and the same standby (only the IK changes), in Gazebo, on flat floor:

| Motion | Result | With the old tibia |
|---|---|---|
| Forward (vx = 0.05), 16 s | +138 mm, yaw 1.9° | +161 mm, 1.1° |
| Backward (vx = −0.05), 28 s | −416 mm, yaw 0.9° | −449 mm/30 s, 0.4° |
| Turn in place (wz = ±0.5), 20 s | +77° / −75° (≈ 3.8°/s) | 4-4.5°/s |
| Forward in an arc (vx = 0.05, wz = 0.15), 20 s | +166 mm, yaw 12° | Turns ≈ 3 times less than requested |

### With the new head and the DS3225 servos (2026-12-13)

New head (front casters that do not touch the floor, camera, HC-SR04), DS3225 at 2.40 N·m, 848 g + 100 g of ballast.
Only the standby changes (z = −45.4, the base of the head sits 2.9 mm lower); the gait parameters are the same. In
Gazebo, on flat floor:

| Motion | Result | With the previous head and 5 N·m |
|---|---|---|
| Forward (vx = 0.05), 20 s | +184 mm, yaw 0.7°, lateral 4.7 mm | +138 mm/16 s, 1.9° |
| Backward (vx = −0.05), 18 s | −222 mm, yaw 0.0° | −416 mm/28 s, 0.9° |
| Turn in place (wz = ±0.5), 16 s | +62° / −60° (≈ 3.8°/s) | ≈ 3.8°/s |

When moving forward, the head pitches up to 12° nose up on each push (the legs are heavier than before) and lands flat
again.

## Climb (emotes `climb_178` and `climb_150`, estimated: tuned in simulation on 2026-12-13)

With the new head, the DS3225 at 2.40 N·m and the 100 g ballast, the robot climbs the first 3 steps of the **measured
Lab III staircase** (179/178/178 mm) with `climb_178` × 3, and the 150 mm test staircase with `climb_150` × 3. Changes
from the 2026-12-09 version (the phases are the same, see `config/stair_climber_emotes.yaml`):

- **The casters roll along the riser.** It is no longer the face of the head that slides with friction along the wall.
  The wall only pushes horizontally and does not hold the head, so the centre of mass has to be further in front of
  the feet. With the previous lift (feet at x = −18) the robot falls backwards; with **x = −35 too**. With **x = −50**
  it climbs.
- **Longer advance on the tread** before re-placing the legs (`x_adv` −75 → −90, `x_low` −100 → −115). With the
  previous advance the base only passed the edge by 9 mm. When lifting the first foot, the robot pitched backwards and
  tipped over in 2 of 5 tests.
- **All heights 2.9 mm deeper** (the base of the head sits lower relative to the hips), without exceeding the leg's
  reach.
- **`climb_150`:** the push stays 28 mm above the maximum reach. If it reaches the maximum, the head rises 45 mm above
  the tread, 17° nose down, and its front lands before advancing: it falls backwards when re-placing. With 20 mm it
  also falls; with 28 and 34 mm it climbs.

```bash
# Lab III staircase (first 3 steps): casters ≈ 14 cm from the riser
ros2 launch stair_climber_bringup simulation.launch.py x:=0.30
for i in 1 2 3; do
  ros2 action send_goal --feedback /stair_climber/execute_emote lsrc_interfaces/action/ExecuteEmote "{emote_name: climb_178}"
done
```

Videos: [3-step climb](../docs/videos/calleja_escalera_lab3_178mm_x4.mp4) and
[motion showcase](../docs/videos/calleja_showcase_movimientos_x4.mp4) (x4, see [`docs/videos/`](../docs/videos/README.md)).

Results (2.40 N·m, 100 g ballast, μ = 1; positive initial yaw = robot turned to the left):

| Test | Result |
|---|---|
| Lift with x = −18 and x = −35 | Falls backwards while climbing (pitch down to −37°) |
| `climb_178` × 1 with x = −50, previous advance | Climbs; 164 mm into the tread, yaw 12° |
| `climb_178` × 3 with x = −50, previous advance, at 0° / −10° | Climbs the 3 / tips over when re-placing on step 1 |
| **`climb_178` × 3 (chosen)**, starting at 0° (test, 2 video recordings), −10° and +5° (showcase) | **Climbs the 3 steps in 5 of 5**; ends on the third with yaw ≈ 12° |
| `climb_178` starting at +10° (6 tests, different variants) | Squares against the riser in 1 of 6. In the others, the casters roll along the wall, the robot slides sideways and turns more (from 10° to ≈ 19°), and falls backwards while climbing |
| `climb_150` × 3 (push 28 mm above the maximum) | Climbs the 3 steps of the test staircase |

- **Alignment:** before, the friction of the face of the head against the riser squared the robot from 10-28°. Now the
  balls roll without friction and alignment depends on how the feet push: it works turned to the right (−10°) and up
  to +5° to the left, but not at +10°. **[Hypothesis]** The model is somewhat asymmetric (different left/right CAD and
  IK). For the demo it is better to start straight, or for the autonomy (camera/HC-SR04) to square the robot before
  climbing.
- **Duration:** 122 s per step, more than the minute test 1 asks for.
- Not tested with the new head: the large sock, μ 0.4, other ballast, 2.75 N·m (DS3225 at 6.8 V).

### History: climb with the long tibia and the previous head (2026-12-09)

With the long tibia and the normal sock (2026-12-09), the robot climbs the **measured Lab III staircase** (risers of
179/178/178 mm) with `climb_178`. `climb_150` is the same emote for the 150 mm test staircase. Both are generated with
the same phases as the previous emote (see below and `config/stair_climber_emotes.yaml`), with two changes:

- **Lift with the feet at x = −18** (before x = 0). The long leg is heavier (estimated) and lands ≈ 3 mm further back.
  With x = −8, the robot rises nose up and tips over backwards. With x = −14 and x = −18 it climbs.
- **Without the folded crawl pose:** with the long tibia it is not reachable (see "Dead zone"). Before pushing, each
  foot goes directly from the walking pose to x = +12 with the coxa open.
- **Depths:** the heights with the feet on the lower floor go down by 178 − 150 = 28 mm (re-step at z = −218, push at
  z = −224). The foot reaches z ≈ −239 (before ≈ −216), so in the lift the head rises ≈ 25 mm more.

Results with the long tibia and the normal sock (5 N·m servos, 100 g ballast, μ = 1):

| Test | Result |
|---|---|
| Previous emote (`climb_150` of the old tibia) | Does not start: it has points out of reach of the new IK |
| 1 step of 179 mm with the feet at x = −8 in the lift | Tips over backwards while climbing (pitch down to −34°) |
| 1 step of 179 mm with x = −14 / x = −18 | Climbs; ends 171 / 182 mm into the tread, yaw 17° / 12° |
| `climb_178` × 3 (x = −18), starting at 0° and at +10° | Climbs the 3 steps in both tests; ends on the third step with yaw 17° |
| `climb_178` × 3, video recording and showcase (starting at 0° and at ≈ 8°) | Climbs the 3 in both |
| `climb_150` × 1 (x = −18), test staircase | Climbs; 169 mm into the tread, yaw 18° |

Not tested with the long tibia: the large sock (`foot:=large`), μ 0.4, other ballast and the full 150 mm staircase.
Each step takes 124 s, more than the minute test 1 asks for.

### History: 150 mm climb with the old tibia (2026-12-08)

Tuned with the head **with the bottom lid** (smooth bottom, see the `stair_climber_description` README).

It climbs **one** 150 mm step (`test_stairs_150` in `stairs.sdf`). It is open loop, without sensors, and both legs
always do the same.
- **Start and end:** it starts and ends in the walking pose.
- **Whole staircase:** it is sent once per step. Before climbing, the emote itself walks up to the riser and squares
  against it. It works starting up to ≈ 250 mm from the riser and up to ≈ 30° skewed.
- **Duration:** 131 s per step.

The phases are commented in `config/stair_climber_emotes.yaml`:

1. **Approach and alignment (Justo's idea):**
   - 16 walking cycles;
   - when the head touches the riser, the remaining cycles only push it against it and straighten it;
   - that way every climb starts from the same pose.
2. **Lift:**
   - each leg moves forward with the coxa open (foot at x = +12 mm);
   - with the feet at x = 0, both push down closing the coxa;
   - the head rises against the riser until it is above the tread.
3. **Advance:** the front enters the tread; the head comes down flat on the tread with the feet on the lower floor.
4. **Three re-step + push cycles:**
   - each foot moves forward in turn to x = −15 mm (z = −190);
   - both push to x = −100 mm with the feet 6 mm deeper (z = −196). That way the back of the head lifts from the edge
     and only its front drags on the tread.
5. **Legs up:**
   - the body lowers onto the tread;
   - each leg goes up onto the tread with the coxa open, in the stance-start pose of the gait (x = +15);
   - 4 walking cycles bring the robot onto the tread.

```bash
# Whole test staircase (3 steps): robot in front of the staircase, 100 g ballast
ros2 launch stair_climber_bringup simulation.launch.py x:=0.30 y:=2.0 servo_effort:=5.0 front_ballast_kg:=0.1
for i in 1 2 3; do
  ros2 action send_goal /stair_climber/execute_emote lsrc_interfaces/action/ExecuteEmote "{emote_name: climb_150}"
done
```

Results (5 N·m servos, i.e. no torque limit):

| Test | Result |
|---|---|
| Alignment only (4 cycles), starting at 0°, +10° and −15° | Final yaw 0.6-0.8°, front corners ≤ 2 mm from the riser |
| 12-cycle approach against the riser | Stays square, without climbing the wall |
| 1 step, staircase μ 1.0, from +10° and −15° (previous version with final drag) | Climbs fully |
| 1 step, staircase μ 0.4, from −15° at ≈ 120 mm | Squares (0.6°), climbs and walks on the tread (yaw 13°) |
| 3 steps in a row, μ 1.0, starting at +10° (final version, twice: log and video) | Climbs the 3; squares again at each riser (0.6°); ends 133-150 mm onto the landing, yaw 9-10° |
| 1 step, final version | Left foot on the tread with a 33 mm margin; yaw 8° at the end |
| Ballast 0 or 50 g, μ 1.0 | Falls backwards (in the lift or in the re-step) |
| **With lid**, previous version (push at z = −190), 1 step from +10° and 0° | Falls: the turn goes up to 16-40° and it only enters 35-60 mm into the tread |
| **With lid**, push at z = −196 / −200 / −204, 1 step from 0° | Ends 170 / 163 / 161 mm into the tread, yaw 11-12° |
| **With lid**, 3 steps (z = −196 from +10° and 0°; z = −200 from +10°) | Climbs the 3 in all three tests; squares at each riser (0.0-0.2°); ends 159-162 mm onto the landing, yaw 14-15° |
| **With lid**, 3 steps with the repo emote, from +10° (video) | Climbs the 3; 131 mm onto the landing, yaw 12.7° |

The rows without "with lid" are from the version with the open bottom of the head (before the afternoon of
2026-12-08). Still to repeat with the lid: μ 0.4 and ballast of 0 or 50 g.

- **Key:** the centre of mass has to be in front of the feet (lift) and in front of the edge (re-step with a single
  foot down). Hence the ballast on the front wall.
- During the re-step, the feet have to be almost vertical (x = −15). With x = +10, the leg reaction pushes the body
  backwards: with μ = 0.4 the head slips and falls.
- **Final drag:** the previous version ended by dragging the legs to the crawl pose while closing the coxa with the
  feet down. That added ≈ 20° of turn and left the left foot off the tread, and the robot fell on the second step.
  That is why it was removed.
- **Legs up:** with two push cycles and the legs at x = −10, the robot ended further back and ≈ 15° skewed. The left
  foot (open 180 mm from the centre) landed on the edge. On the third step it ended off the tread, only the right foot
  pushed and the robot turned up to 39°. With three pushes and the legs at x = +15, it lands with a 33 mm margin.
- **Bottom lid:** with the open bottom, the head only touched the edge with two internal ribs. With the smooth bottom,
  if the robot is skewed, the rearmost side of the lid rubs the edge and skews it further on each push (hypothesis).
  The version with the push at z = −190 failed in 5 of 5 tests with the lid (with masses of 7 and 40 g, with a finer
  mesh and with a `box`), and the version without the lid climbed. With the feet 6 mm deeper, the back does not touch
  the edge while pushing.
- **Residual turn:** the climb ends ≈ 10-15° skewed, because of slipping when passing the edge and during the pushes.
  The alignment of the next step corrects it.

## Keyboard teleoperation (`teleop_twist_keyboard`)

| Key | Motion |
|---|---|
| `i` | Forward straight |
| `u` / `o` | Forward turning left / right (arc) |
| `j` / `l` | Turn in place left / right |
| `,` | Backward (straight since 2026-12-08, see "Backward and turn in place") |
| `k` or release | Stop (standby after 0.6 s without keys) |

The speed keys (`q`/`z`) change the gait frequency (see "Adjustable speed") and also the arc curvature
(`angular / linear`).

## Dependencies

`lsrc_mov_control` and `lsrc_interfaces` (repository `legged_servo_robot_control`, imported with
`thirdparty.repos`), `pluginlib`, `rclcpp`, `std_msgs`, `std_srvs`, `urdf`; for the tests, `ament_cmake_gtest` and
`yaml-cpp`.
