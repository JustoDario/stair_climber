# stair_climber_controllers

Stair controllers from the team's **tournament**: each member develops their versions in their own folder (`erik/`,
`justo/`, `juan/`, `rosi/`) and at the end the best one in each category is chosen. **Rules, contract, metrics and
schedule: [`TORNEO.md`](TORNEO.md).**

| Folder / file | |
|---|---|
| `TORNEO.md` | Tournament rules (for people and agents) |
| `seleccion.txt` | Selected controller per category (`subida` = climb, `autonomia` = autonomy); only the referee changes it |
| `referencia/climb_178/` | Climb reference (the `climb_178` emote per step) and controller template |
| `erik/`, `justo/`, `juan/`, `rosi/` | Each member's controllers |
| `torneo/evaluar.py` | Common evaluator (headless Gazebo + Gazebo ground truth → JSON with metrics and score) |
| `torneo/escenarios.yaml` | Scenarios and batteries (`rapida` = quick, `oficial` = official) |
| `launch/seleccion.launch.py` | Launches the selected controller: `categoria:=subida|autonomia` |

## Build

By default only the controllers in `seleccion.txt` are built (what the Pi does). For your own:

```bash
colcon build --symlink-install --packages-select stair_climber_controllers --cmake-args -DCONTROLLERS=justo
# or -DCONTROLLERS=justo/empuje_corto, -DCONTROLLERS=all (all of them), -DCONTROLLERS=seleccion (back to the default)
```

## Evaluate

With the computer free (no other simulations running):

```bash
# 4 attempts at once and Gazebo at full speed: the official climb battery takes 21-24 min (16 cores)
ros2 run stair_climber_controllers evaluar.py referencia/climb_178 subida --velocidad 0 --paralelo 4   # rapida battery
ros2 run stair_climber_controllers evaluar.py justo/empuje_corto subida --bateria oficial --velocidad 0 --paralelo 4 \
  --salida src/stair_climber/controllers/justo/empuje_corto/resultados/
# Debug: --escenario resbala --repeticiones 1 --gui
```

`--velocidad` is Gazebo's `real_time_factor` (1 = real time, the default; 0 = as fast as possible) and `--paralelo`
the number of attempts at once (default 1; at most cores / 4). Each attempt must run at RTF ≥ 1: below that, the KT
watchdog cuts the emotes and the attempt is invalid (`TORNEO.md`, section 6).

Each attempt launches `stair_climber_bringup simulation.launch.py` (or `autonomy_simulation.launch.py`) with
`locomotion:=false`, its own `ROS_DOMAIN_ID` and `GZ_PARTITION`, and the controller launch file. It calls
`/stair_climber/start` and measures with Gazebo's `/world/stairs/pose/info`: steps, times, falls, roll/pitch, contact
with the pipe, RTF and controller CPU. The logs of each attempt stay in `/tmp/torneo_*` (with `--paralelo`, in one
subfolder per attempt).

## Launch the selected one

```bash
ros2 launch stair_climber_controllers seleccion.launch.py categoria:=subida use_sim_time:=true
ros2 service call /stair_climber/start std_srvs/srv/Trigger
```

Dependencies: those in `package.xml` (shared by all controllers: do not add any without agreeing on it),
`lsrc_mov_control`, `stair_climber_locomotion`, `stair_climber_bringup` and `python3-yaml` for the evaluator.
