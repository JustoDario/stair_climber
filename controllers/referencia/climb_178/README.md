# referencia/climb_178

Reference for the climb category (`subida`): what existed before the tournament. It sends the repo `climb_178` emote
(`stair_climber_locomotion/config/stair_climber_emotes.yaml`) once per step: approach, alignment against the riser,
climb, legs onto the tread and a few gait cycles. In Gazebo it takes ≈ 122 s per step (CLAUDE.md, 2026-12-13). It is
not a mandatory baseline to beat: it is the starting point and the template of a controller.

```bash
ros2 launch stair_climber_controllers referencia_climb_178.launch.py use_sim_time:=true
ros2 service call /stair_climber/start std_srvs/srv/Trigger
```

| File | |
|---|---|
| `controller.cmake` | `controller_node(climb src/climb.cpp)` → executable `referencia_climb_178_climb` |
| `src/climb.cpp` | Services `/stair_climber/start` and `/stair_climber/stop`, state on `/stair_climber/controller_state` |
| `launch/referencia_climb_178.launch.py` | Locomotion (lsrc) + the node |

Node parameters: `climb_emote` (`climb_178`), `steps` (3).

## Results

| Date | Battery | Model | Result |
|---|---|---|---|
| 2026-12-17 | **`oficial`** (7 scenarios × 2, `--velocidad 0 --paralelo 4`, 24 min) | **`b939848`** (frozen model, commit `2649e04`: limits with the trims) | **39.3 / 100**, reliability 86 %, 2.71 steps on average, 118.3 s per step. The same 12 of 14 with 3 steps (110.7 / 122.8 / 122.8 s); `resbala` (slippery) climbs 1 and tips over in 2 of 2, both with roll > 20°. 2 invalid attempts (the KT cut a step while other simulations were starting), repeated. RTF 1.11-1.51. JSON in `resultados/` |
| 2026-12-17 | `oficial` (same) | `baf0606` (commit `df2a595`, before the trims) | 40.5 / 100, reliability 86 %, 2.71 steps on average, 118.3 s per step. 3 steps in 2 of 2 in `nominal`, `giro_izq`, `giro_der`, `lejos`, `par_bajo` and `lastre_50g` (≈ 1.53 / 3: 110.7 / 122.7 / 122.8 s, max roll 3.1°, final yaw 9-12°). `resbala` (μ 0.5): climbs 1 and tips over in 2 of 2 (roll 101° in one, pitch 77° in the other). RTF 1.19-1.58. No JSON (replaced by the one above) |
| 2026-12-17 | `nominal` × 1 (evaluator test; not the official one) | `824fa9b` + uncommitted changes (before calibrating the URDF) | 3 steps in 111.0 / 122.7 / 122.8 s → 1.53 / 3 points (**51 / 100**). No fall; max roll 3.1°, max pitch 36.4°, final yaw 11.7°, RTF 1.0, controller CPU 15 % |

This is the starting point of the tournament. With the calibrated model there was no need to touch `climb_178`: its
points stay ≥ 8.3° away from the new limits (also with the trims of `2649e04`) (checked with the IK), and in Gazebo it
climbs as before the calibration.
