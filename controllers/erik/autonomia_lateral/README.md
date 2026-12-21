# erik/autonomia_lateral

**Candidate: autonomy**

Controller in the autonomy category (`autonomia`, [`TORNEO.md`](../../TORNEO.md)): it goes around the pipe **moving
sideways, without turning**, reaches the riser in ≈ 40-50 s and climbs the 3 steps with the climb from
[`erik/subida_rapida`](../subida_rapida/) (≈ 54 s per step).

## Idea: how it differs from what existed

`stairclimber_vision` (`stair_climber_manager`) backs off, turns 90°, moves sideways and turns again: 120-138 s to the
climb. Turning in place is slow (≈ 4-5°/s) and with the pipe at 4.5 cm the leg would hit it. This controller:

1. **Sideways.** The gait in this folder (`config/gait.yaml`) enables the framework's `side_left`/`side_right` (the
   hips open and close: the robot moves sideways without turning). It goes `clearance_m` = 0.37 m to the **right**: the
   leg on the pipe side (the feet are ±0.18 m from the centre, just behind the head) has to pass outside the pipe
   (radius 0.055 m) even if it is shifted 8 cm to the right. Distance by time: 15 mm/s measured in Gazebo with
   `side_cmd` 1.0.
2. **Compensating turn.** Moving sideways, the robot twists towards where it goes (≈ −17° in 0.43 m; with μ = 0.5,
   ≈ −33°): at the end it turns the other way for `side_turn_s_per_m` × distance (9 s/m → 3.3 s).
3. **Climb as in `erik/subida_rapida`:** crawls towards the riser using `/front_distance` (with the same watchdog: if
   it does not advance in 8 s, it stops for 1 s and walks again), pushes for 1 s to square up, emote `erik_climb_b`
   (a copy of `config/emotes.yaml` from `subida_rapida`), and a 2.5 s right turn between steps.

The node also looks at the pipe with vision (`side:=auto`, `/vision/obstacle/angle`) to go to the opposite side and
move less, but **it does not work**: at 10 cm the pipe fills the whole image and vision gives no angle (0 of 61 images
in `tubo_centro`). That is why the default side is fixed (`side:=right`) and vision is not launched (`vision:=false`;
with it the CPU rises from 7 to 40 %).

It does not use Gazebo ground truth or touch the model.

## How to launch it

```bash
colcon build --symlink-install --packages-select stair_climber_controllers --cmake-args -DCONTROLLERS=erik/autonomia_lateral
ros2 launch stair_climber_controllers erik_autonomia_lateral.launch.py use_sim_time:=true   # sim with locomotion:=false
ros2 service call /stair_climber/start std_srvs/srv/Trigger
ros2 topic echo /stair_climber/controller_state   # SENSE, SIDE right, APPROACH k/3, CLIMB k/3, TURN k/3, DONE
```

| File | |
|---|---|
| `controller.cmake` | `controller_node(autonomy src/autonomy.cpp)` → `erik_autonomia_lateral_autonomy` |
| `src/autonomy.cpp` | `SENSE` → `SIDE` → `SIDE_TURN` → `APPROACH` → `PUSH` → `SETTLE` → `CLIMB` → (`TURN`) ... → `DONE` |
| `launch/erik_autonomia_lateral.launch.py` | Locomotion (unchanged robot YAML + `config/gait.yaml` + `config/emotes.yaml`), the node and, with `vision:=true`, `stair_climber_vision` |
| `config/gait.yaml` | `movements_enabled` + `side_left`/`side_right` (estimated, tuned in Gazebo) |
| `config/emotes.yaml` | Copy of the `erik/subida_rapida` emotes |

Launch arguments: `vision` (`false`), and the node parameters `side` (`right`; `left`; `auto` needs `vision:=true`),
`clearance_m` (0.37), `side_cmd` (1.0), `side_speed_mps` (0.015), `side_turn_s_per_m` (9.0) and those of
`erik/subida_rapida` (`climb_emote`, `approach_speed`, `stop_distance_m`, `push_s`, `turn_after_climb_s`; node-only
`stall_s`, `kick_s`).

## Results

### Official battery

`evaluar.py erik/autonomia_lateral autonomia --bateria oficial --velocidad 0 --paralelo 2` (unchanged evaluator),
2026-12-17, on Erik's laptop (Docker `osrf/ros:jazzy-desktop-full` + `gz_ros2_control`, 24 cores), commit `6c05f79`
unchanged, **frozen model `b939848`**. JSON: [`resultados/`](resultados/).

**Score 100.0 / 100**, reliability 100 %, 3.0 steps on average, 50.4 s per step (the 1st from the riser), 0 falls,
10 valid attempts and 0 invalid (RTF ≥ 2.07). Controller CPU ≤ 17.1 % (at RTF ≈ 2; in real time, ≈ 7 %). It never
touches the pipe.

| Scenario | Attempt | Riser [s] | Touches the pipe | Steps | Time per step [s] | Points | Final yaw [°] | CPU [%] |
|---|---|---|---|---|---|---|---|---|
| `tubo_centro` | 1 | 44.8 | no | 3 | 41.8 / 54.8 / 53.9 | 2.5 | 9.1 | 16.9 |
| `tubo_izq` | 1 | 45.7 | no | 3 | 42.0 / 54.4 / 54.2 | 2.5 | 10.6 | 17.1 |
| `tubo_der` | 1 | 45.2 | no | 3 | 42.0 / 54.4 / 54.3 | 2.5 | 8.5 | 16.7 |
| `girado` | 1 | 43.7 | no | 3 | 42.3 / 54.4 / 54.4 | 2.5 | 8.5 | 16.7 |
| `tubo_resbala` | 1 | 49.6 | no | 3 | 42.2 / 54.3 / 54.4 | 2.5 | 11.8 | 16.6 |
| `tubo_centro` | 2 | 45.5 | no | 3 | 42.7 / 53.9 / 54.5 | 2.5 | 9.9 | 16.8 |
| `tubo_izq` | 2 | 45.4 | no | 3 | 42.2 / 54.4 / 54.5 | 2.5 | 9.1 | 16.7 |
| `tubo_der` | 2 | 45.4 | no | 3 | 42.8 / 54.2 / 54.1 | 2.5 | 10.7 | 16.5 |
| `girado` | 2 | 43.9 | no | 3 | 42.3 / 54.5 / 53.9 | 2.5 | 10.6 | 16.7 |
| `tubo_resbala` | 2 | 50.2 | no | 3 | 41.7 / 55.9 / 55.2 | 2.5 | 11.4 | 16.4 |

### Development trials (copy of `evaluar.py` with a pose trace, 1 attempt per scenario)

Laptop (Docker `osrf/ros:jazzy-desktop-full` + `gz_ros2_control`, RTF 1.0), model `824fa9b` (before the servo
calibration).

| Version | Scenarios | Result |
|---|---|---|
| `side:=auto`, 0.29 m assumed at 10 mm/s | tubo_centro | Vision does not see the pipe → right by default; it moves 0.47 m (it goes at 15 mm/s), −17° of yaw, riser at 48 s, 3 steps → 100 |
| `side:=right`, 0.37 m at 15 mm/s | tubo_centro, tubo_izq, tubo_der, girado | Without touching the pipe, riser at 34-52 s, 3 steps in all 4 → 100 |
| same | tubo_resbala | Twists −33° sideways, reaches the riser at −12° and tips over while climbing |
| + compensating turn 9 s/m | tubo_resbala, tubo_centro | 3 steps in both, riser at 51 / 45 s → 100 |
| Same, official battery (×2) with model `baf0606`, in real time, **with vision launched** | the 5 × 2 | 100 / 100, but controller CPU 39-42 % (> 25 %): vision processes every image without contributing anything. From here on `vision:=false` by default |
| Same without vision | the 5 × 2 | 100 / 100, riser at 43-51 s, CPU 7 % |
| Frozen model `b939848`, `--velocidad 0 --paralelo 4` / `--paralelo 2` | the 5 × 2 | 100 / 100; with 4 at once, 2 invalid attempts (they do not start) |
| + approach watchdog (**submitted version**) | tubo_centro; then the official battery above | 3 steps |

## Limitations

- **The whole way around is open loop** (distance by time, compensating turn by time), calibrated in Gazebo. On the
  real floor (the feet slip) the sideways speed and the drift will differ: they must be measured on the robot and
  `side_speed_mps` and `side_turn_s_per_m` tuned without rebuilding.
- Fixed side (right): with the pipe shifted to the right it moves as much as if it were on the left (8 cm too much in
  the best case).
- Vision does not detect the pipe at 10 cm; the real autonomy of the way around comes down to not touching it by
  construction.
- Not tested on the real robot.
