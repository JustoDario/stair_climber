# Calleja controller tournament

Each team member, with their AI agent and their simulation, develops **their own version** of the staircase
controller. At the end we keep the best one. Nobody replaces anyone else's work: each version lives in its own folder,
and the Pi only builds the one that is **selected**. These rules are the same for people and agents. If one gets in the
way, it is changed by PR before the deadline, not ignored.

**Legend:** [V] verified, [H] hypothesis, [R] recommendation. Values marked `estimado` = estimated, not measured; they
can be adjusted by PR before the deadline.

## 1. Schedule

| Date | What |
|---|---|
| 2026-12-17 | Calibration of the real robot and the URDF. **Frozen model: commit `2649e04`, model hash `b939848`** (joint limits measured on the real robot minus the trims, also in Gazebo). Starting point: the reference scores **39.3 / 100** on the `oficial` battery (section 6). |
| 17 to 19 Dec | Development. Everyone evaluates their versions with `evaluar.py` (`rapida` battery while iterating, `oficial` before submitting). |
| **19 Dec, 23:59** | **Submission deadline:** PR to `main` with the candidate (section 6). |
| 20 Dec, morning | The referee (Justo) reruns the `oficial` battery for every candidate on a single machine, with the same commit. |
| 20 Dec, afternoon | The **2 best** of each category are tested on the real staircase (section 8). **The real robot decides.** The winner goes into `seleccion.txt` and is built on the Pi. |
| 21 Dec | Demo. |

## 2. Categories

| Category | Rubric test | What the controller does | Output |
|---|---|---|---|
| `subida` (climb) | Test 1 (20 %) | From 20 cm from the first riser, facing the staircase: climb Lab III steps (179/178/178 mm). Steps, ≤ 1 min per step and stability are scored. | Up to 3 steps |
| `autonomia` (autonomy) | Test 2 + 1 (20 % + 20 %) | From 20 cm from the riser with the tube (grey PVC, Ø 11 cm) in front: avoid it without touching it, reach the riser in ≤ 1 min and climb. | Riser + up to 3 steps |

Each category has its own winner. An `autonomia` controller can reuse someone else's climb (copying it into its folder,
crediting whose it is).

## 3. File layout

Everything goes in **a single package**, `stair_climber_controllers` (folder `controllers/`). Nobody creates new
packages.

```
controllers/
├── TORNEO.md               # these rules
├── README.md               # package usage
├── seleccion.txt           # the chosen controller of each category (only the referee changes it)
├── CMakeLists.txt  package.xml
├── launch/seleccion.launch.py   # launches the selected controller of a category
├── torneo/
│   ├── evaluar.py          # THE evaluator: the same for everyone
│   ├── escenarios.yaml     # scenarios and batteries
│   └── resultados/         # the referee's official results
├── referencia/climb_178/   # climb reference: the current climb_178 emote, once per step
├── erik/   justo/   juan/   rosi/
│   └── <controller>/       # one folder per version, e.g. justo/empuje_corto
│       ├── controller.cmake            # its nodes (mandatory)
│       ├── README.md                   # idea, how it works, results (mandatory)
│       ├── launch/<person>_<controller>.launch.py   # (mandatory, unique name in the package)
│       ├── src/*.cpp                   # C++ nodes
│       ├── config/                     # emotes, gait, parameters
│       └── resultados/                 # evaluar.py JSONs (those of the submission)
```

Names:

- Controller: `snake_case`, without the person's name (`empuje_corto`, `subida_rapida_v2`).
- Executables: `<person>_<controller>_<node>` (set by `controller_node()` in `controller.cmake`).
- ROS nodes: inside the `/stair_climber` namespace, named `<person>_<controller>_<node>`.
- Own topics: `/stair_climber/<person>_<controller>/...`.

`controller.cmake` (example):

```cmake
# Nodes of justo/empuje_corto. Paths are relative to this folder.
controller_node(climb src/climb.cpp)          # executable justo_empuje_corto_climb
```

Only what the `CONTROLLERS` variable asks for is built (default `seleccion`, the contents of `seleccion.txt`):

```bash
colcon build --packages-select stair_climber_controllers --cmake-args -DCONTROLLERS=justo          # all of mine
colcon build --packages-select stair_climber_controllers --cmake-args -DCONTROLLERS=justo/empuje_corto
colcon build --packages-select stair_climber_controllers --cmake-args -DCONTROLLERS=all            # all (CI)
```

Note: CMake remembers the value; to go back to the selection, `-DCONTROLLERS=seleccion`.

## 4. Controller contract

A controller is whatever its launch file starts. The evaluator (and the real robot) first bring up the simulation or
the robot **with the `ros2_control` controllers and the sensors, but without locomotion** (`locomotion:=false`). The
controller's launch provides everything else.

1. **Launch:** `launch/<person>_<controller>.launch.py` with the argument `use_sim_time` (default `false`).
2. **Own locomotion:** if it uses the crawl and the emotes, it includes `lsrc_mov_control/launch/lsrc_movement.launch.py`
   with:
   - `params_file` = `stair_climber_locomotion/config/stair_climber_locomotion.yaml` (the robot: legs, IK, standby).
     **It is not changed.**
   - `gait_file` = its own (only `movement.*`, `speed.*`, `movements_enabled`);
   - `emotes_file` = its own (`config/emotes.yaml`).

   The example is in `referencia/climb_178/launch/`. It can also send trajectories directly to
   `/legs_controller/follow_joint_trajectory`.
3. **Start:** it offers the service `/stair_climber/start` (`std_srvs/Trigger`). It answers immediately
   (`success: true`) and starts. **It does not move before.** The clock starts at that call. On the real robot, the
   button or the start command calls that service.
4. **Stop (recommended):** `/stair_climber/stop` (`std_srvs/Trigger`) stops and leaves the robot still.
5. **State (recommended):** `/stair_climber/controller_state` (`std_msgs/String`), e.g. `CLIMB 2/3`, `DONE`,
   `FAILED: <reason>`.

### What it can use (what exists on the real robot)

`/front_distance`, `/camera/image_raw`, `/camera/camera_info`, `/vision/*` (launching `stair_climber_vision` from its
launch), `/joint_states`, `/legs_controller/*`, `/stair_climber/*` (FTG, KT, emotes) and `/clock`.

### What is forbidden (disqualifies)

- Using Gazebo ground truth: `gz` topics or services (`/world/...`, poses, `set_pose`), the `gz` CLI or any data the
  real robot does not have.
- Changing the model, the world, the physics or the `servo_effort`: the URDF/xacro, `worlds/`,
  `stair_climber_controllers.yaml`.
- Touching `torneo/`, `seleccion.txt`, `referencia/` or someone else's folder.
- Changing shared code (`stair_climber_*`, `legged_servo_robot_control`) from the tournament. If something new is
  needed (e.g. an FTG feature), it goes in a separate PR, letting everyone know. Until it is in `main`, it does not
  count for the tournament.
- New dependencies in `package.xml` without agreeing on them (everyone builds the same package).

### What the real robot has to cope with

- Nodes in **C++**. Python only for launch files.
- The Pi 3B is ≈ 10 times slower than a laptop. The evaluator measures the controller's CPU: if it goes over 25 % of
  one PC core (`estimado`), it has to be justified in the README.
- No absolute paths. Whatever is read, from the package `share`.

## 5. Metrics and scoring (computed by `torneo/evaluar.py`)

The evaluator launches each scenario in Gazebo without GUI. To measure it uses Gazebo ground truth, which the
controller cannot use. It measures in **simulation time** from the call to `/stair_climber/start`.

Geometry (Lab III staircase, `worlds/stairs.sdf`): riser k at x_k = 0.500 + 0.2982 (k − 1) m; tread k at
H_k = 0.179, 0.357, 0.535 m. The robot's front (casters) is 0.058 m in front of `base_link`.

**Step k climbed** at t_k: first instant from which, for 3 s in a row,

- `base_link` is at z ≥ z0 + H_k − 0.015 (z0 = height on the floor before starting);
- `base_link` is at x ≥ x_k + 0.04 (the head has passed the edge);
- both feet (tibia tips) are at z ≥ H_k − 0.010 (the whole robot on top);
- and |roll| ≤ 30°.

Step time: Δt_1 = t_1 − t_0 (includes approaching from 20 cm) and Δt_k = t_k − t_(k−1).

**Points of a step** (rubric: ≤ 1 min per step):

```
p(Δt) = 1                               if Δt ≤ 60 s
      = max(0.25, 1 − (Δt − 60) / 120)  if Δt > 60 s      (90 s → 0.75, 120 s → 0.5, ≥ 150 s → 0.25)
```

**Fall**, which ends the attempt with −1: |roll| > 60°, |pitch| > 75°, `base_link` below z0 + H_kmax − 0.08 after
having climbed kmax steps (it falls down a step), or |y| > 0.9 m (it goes off the side).

**Stability** (rubric: "stability is valued"): −0.25 if at any moment |roll| > 20°; −0.25 if it ends with
|yaw| > 25°.

### Category `subida`

```
attempt = Σ p(Δt_k) (k = 1..3)  − fall − stability       max. 3, min. −1.5
score = 100 · mean(attempts) / 3
```

Limit: 450 s of simulation from `start`. Whatever has not been climbed by then does not count.

### Category `autonomia`

The tube is movable (0.5 kg, `obstacle_static:=false`). **Contact** is counted if it moves > 1 cm or tilts > 3°.

- **Riser reached** at t_r: the robot's front is at x ≥ 0.47 (≤ 3 cm from the riser), with |y| ≤ 0.8 m and
  |yaw| ≤ 20°. Points: `1` if t_r ≤ 60 s; otherwise, `max(0.25, 1 − (t_r − 60) / 240)`.
- **Climb:** 0.5 · Σ p(Δt_k), with Δt_1 = t_1 − t_r.

```
attempt = riser + climb − 1 · contact − fall − stability       max. 2.5
score = 100 · mean(attempts) / 2.5
```

Limit: 600 s of simulation.

### Also reported (not scored; used for tie-breaks and for the real robot)

- **Reliability:** % of attempts with at least 1 step and no fall.
- Mean time per step, maximum |roll| and |pitch|, final yaw and lateral drift.
- Controller CPU (% of one core).
- Simulation real-time factor (RTF).

**Ranking:** score. If the difference is under 2 points, reliability decides; then, the mean time per step.

**Invalid attempt** (repeated, not scored): mean RTF < 0.5, the KT cut a step for timing, the controller does not offer
`start` within 120 s, or Gazebo or the controllers do not start. The lesson of the simulated staircase: with the
computer saturated the climb fails even with working code, because the simulation drops below real time and the KT
watchdog (in wall-clock time) cuts the emote. **Evaluate with the computer idle** and without exceeding
`--paralelo` = cores / 4 (section 6).

## 6. Scenarios and batteries (`torneo/escenarios.yaml`)

The perturbations target what separates the simulation from the real robot (sim-to-real). Their values are
`estimado`.

| Scenario | Category | Change from nominal |
|---|---|---|
| `nominal` | subida | Front 20 cm from the riser, straight |
| `giro_izq` / `giro_der` | subida | Turned +10° / −10° |
| `lejos` (far) | subida | At 30 cm |
| `par_bajo` (low torque) | subida | `servo_effort` 2.0 N·m (servos weaker than the datasheet or low battery) |
| `lastre_50g` | subida | `front_ballast_kg` 0.05 (mass distributed differently from the model) |
| `resbala` (slippery) | subida | μ = 0.5 on the floor and the staircase (in the lab the feet slip) |
| `tubo_centro` | autonomia | Tube centred in the 20 cm gap |
| `tubo_izq` / `tubo_der` | autonomia | Tube moved 8 cm to the left / right |
| `girado` (turned) | autonomia | Robot turned +10° |
| `tubo_resbala` | autonomia | Tube centred and μ = 0.5 |

| Battery | What | Duration in real time | With `--velocidad 0 --paralelo 4` [V, 16-core PC] |
|---|---|---|---|
| `rapida` (quick) | subida: `nominal` + `giro_der`; autonomia: `tubo_centro`. Once | 15-20 min per category | ≈ 5 min (subida) |
| `oficial` (official) | Every scenario of the category, **twice** | ≈ 2 h subida, ≈ 1.5 h autonomia | **21-24 min** (subida) |

```bash
# From the workspace root, with the package built (CONTROLLERS including yours)
ros2 run stair_climber_controllers evaluar.py justo/empuje_corto subida --bateria rapida --velocidad 0 --paralelo 4
ros2 run stair_climber_controllers evaluar.py justo/empuje_corto subida --bateria oficial --velocidad 0 --paralelo 4 \
  --salida src/stair_climber/controllers/justo/empuje_corto/resultados/
```

**Speed.** There is no need to simulate in real time: the evaluator and the controllers run in simulation time.

- `--velocidad 0` (speed) lets Gazebo run as fast as it can (1.9× with a single simulation).
- `--paralelo N` (parallel) runs N attempts at once, each with its own `ROS_DOMAIN_ID` and `GZ_PARTITION`. With 4 at
  once each one runs at ≈ 1.2×.
- [V] The reference gives the same times per step at 1×, 1.2× and 1.9× (± 0.3 s).
- **Never below 1×:** the lsrc KT watchdog counts in wall-clock time and an emote is a single step. With the simulation
  slower than real time it cuts the emote halfway through the climb. The evaluator detects it ("the KT cut a step for
  timing"), marks the attempt invalid and repeats it. [V] With 4 at once on 16 cores it happened in 2 of 16 attempts,
  while other simulations were starting. If it happens often, lower `--paralelo`. Rule of thumb: `--paralelo` ≤
  cores / 4, and check each attempt's RTF (it must be ≥ 1).

**Starting point (reference `climb_178`, model `b939848`, 2026-12-17) [V]:** **39.3 / 100**, reliability 86 %, 2.71
steps on average, 118.3 s per step. It climbs the 3 steps in 12 of 14 attempts: `nominal`, `giro_izq`, `giro_der`,
`lejos`, `par_bajo` and `lastre_50g` in 2 of 2 (≈ 1.53 / 3 points: 110.7 / 122.8 / 122.8 s). In `resbala` it climbs the
first and tips over in both (with roll > 20°: −0.25 more). What has to improve: the time (> 1 min per step) and low
friction. JSON in `referencia/climb_178/resultados/`.

The result is one JSON per battery, with:

- each attempt and its metrics;
- the score;
- the repo commit and whether there were uncommitted changes;
- the **model hash** (`git rev-parse HEAD:stair_climber_description`);
- the machine.

Only results with the same model hash are compared.

## 7. Submission (before 19 Dec, 23:59)

1. Branch `torneo/<person>`. PR to `main` that **only** touches `controllers/<person>/`. It passes CI (`colcon build`
   with `CONTROLLERS=all`). No AI attribution (`CONTRIBUTING.md`).
2. **At most 2 candidates per person and category.** Each one marked in its README with `Candidato: subida` or
   `Candidato: autonomia`. Other versions can stay in the folder (they are not built on the Pi).
3. Controller README with:
   - the idea and how it differs from the reference;
   - how to launch it;
   - the `oficial` battery table (its JSON in `resultados/`) with the frozen model hash;
   - known limitations.
4. Record the work in `docs/contribuciones.md` (it counts for each person's self-assessment).

## 8. Final on the real robot (20 Dec)

- The 2 best of each category according to the referee's `oficial` battery. The referee selects them one by one in
  `seleccion.txt` and builds them on the Pi (`calleja build`).
- 3 attempts per controller on the Lab III staircase, from 20 cm (and with the tube in `autonomia`).
- Scored with the same formulas, measuring with video and a stopwatch:
  - "fall" = someone has to catch the robot;
  - "contact" = it touches the tube.
- The best real-robot mean wins. On a tie, the simulator's.
- It is recorded in `docs/ensayos.md`, with video.

## 9. Rules for AI agents

In addition to `CLAUDE.md` and `CONTRIBUTING.md`:

- Work **only** in `controllers/<your person>/`. If you think something else needs touching, ask your person.
- Always evaluate with `torneo/evaluar.py` and without changing it. If you find a bug in the evaluator, report it
  (issue or separate PR) instead of fixing it in your branch.
- Test simulations: without GUI, with their own `ROS_DOMAIN_ID` and `GZ_PARTITION` (the evaluator already does it),
  **one at a time**, and leave no process alive at the end.
- Nothing on the Pi except what your person asks, and following `/root/CLAUDE.md` (`calleja status` before anything).
- Record the trials you run (also the failed ones) in your controller's README.
