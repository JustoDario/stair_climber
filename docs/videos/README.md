# Simulation and real-robot videos

Videos of the real robot climbing: [`docs/stair_climbing_videos/`](../stair_climbing_videos/README.md).

## Simulation

Recorded in Gazebo Harmonic on 2026-12-13, with the camera of a recording world (a copy of `stairs.sdf` with a fixed
camera) and the repo locomotion: parameters from `stair_climber_locomotion.yaml` and emotes from
`stair_climber_emotes.yaml`. The video runs at ×4; the counter at the bottom is simulation time.

Model: new head (front casters, camera and HC-SR04), long tibia with the normal TPU sock (`foot:=normal`), DS3225
servos at their 5 V torque (2.40 N·m, the default), 100 g front ballast and friction μ = 1. Robot at y = −0.7 m from
the Lab III staircase (risers of 179/178/178 mm).

| Video | What it shows | Result |
|---|---|---|
| [`calleja_escalera_lab3_178mm_x4.mp4`](calleja_escalera_lab3_178mm_x4.mp4) | Casters ≈ 14 cm from the riser, `climb_178` sent 3 times | Climbs the 3 steps; ≈ 122 s per step |
| [`calleja_showcase_movimientos_x4.mp4`](calleja_showcase_movimientos_x4.mp4) | With `/cmd_vel` like the teleop: forward 16 s, backward 16 s, turn left and right up to ≈ 90°; `lift_feet` emote; forward to the staircase and `climb_178` × 3 | Every motion and emote ends well; it starts the climb turned ≈ 5° and climbs the 3 steps (ends turned ≈ 12°) |
| [`calleja_autonomia_evasion_subida_x8.mp4`](calleja_autonomia_evasion_subida_x8.mp4) (×8) | `autonomy_simulation.launch.py` with the defaults: Ø 10 × 50 cm pipe in front of the robot, which starts 20 cm from the riser (y = 0). Centre, Gazebo; left, the camera in RViz; right, the model and the HC-SR04 cone in RViz. Top, the `stairclimber_simple` state, the HC-SR04 reading and the simulation time | Goes around the pipe on the right without touching it and climbs the 3 steps (`DONE` at 598 s of simulation) |
| [`calleja_autonomia_vision_x8.mp4`](calleja_autonomia_vision_x8.mp4) (×8, 2026-12-16) | `autonomy_simulation.launch.py behavior:=vision` with the dynamic pipe: `stairclimber_vision` uses the HC-SR04 and the camera angles. Left, Gazebo; right, the debug image of `stair_vision_node`, the angles for the two poses the vision node measures, the state and the HC-SR04. Current version: grey Ø 11 cm pipe, beige staircase, vision from PRs #5-#7 and `straight_after_first_step` | Goes around the pipe on the right without touching it, sends the first climb ≈ 130 s after starting and climbs the 3 steps (`DONE` ≈ 510 s after starting) |

The autonomy videos were recorded in the normal `stairs.sdf` world, with a camera added for the video (and, in the
`stairclimber_simple` one, RViz with `stair_climber_bringup/rviz/sensors.rviz` on a virtual display). They run at ×8.

To see it live, see "Usage" in the [root README](../../README.md). The 25 cm cube videos are in
[`docs/envolvente/`](../envolvente/README.md).

## Real robot

Recorded with a phone on 2026-12-16 in the workshop: first crawl of the assembled robot, with keyboard teleop
(`robot.launch.py sensors:=false` and `teleop_twist_keyboard` on the Raspberry Pi over SSH, see
[`docs/robot_real/`](../robot_real/README.md)). Servos calibrated that day; gait parameters from
`stair_climber_locomotion.yaml`, unchanged from simulation. Real speed, no audio, 406 × 720. The GIF in the root
README (`docs/gifs/robot_real_gateo.gif`) joins the 4 at ×4.

| Video | Motion (key) | Duration |
|---|---|---|
| [`calleja_real_gateo_1.mp4`](calleja_real_gateo_1.mp4) | Backward (`,`) | 23 s |
| [`calleja_real_gateo_2.mp4`](calleja_real_gateo_2.mp4) | Forward (`i`) | 21 s |
| [`calleja_real_gateo_3.mp4`](calleja_real_gateo_3.mp4) | Turn right (`l`) | 15 s |
| [`calleja_real_gateo_4.mp4`](calleja_real_gateo_4.mp4) | Turn left (`j`) | 25 s |

### Tuned gait (2026-12-17)

Recorded with a phone on 2026-12-17: crawling with teleop (`calleja start sensors:=false` + `calleja teleop`) after the
servo post-calibration (`servo_ranges.yaml`) and after tuning the gait live with the gait tuner
(`stair_climber_gait_real.yaml`). Real speed, no audio, 1024 × 576.

| Video | Content | Duration |
|---|---|---|
| [`calleja_real_gait_calibrado.mp4`](calleja_real_gait_calibrado.mp4?raw=true) | Crawling with the tuned gait | 58 s |

GitHub does not preview MP4 files stored in the repo: the link downloads it. The root README shows it as a GIF at ×4
(`docs/gifs/robot_real_gait_calibrado.gif`).
