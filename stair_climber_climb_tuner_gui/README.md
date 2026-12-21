# stair_climber_climb_tuner_gui

Desktop GUI (C++/Qt5) of the **climb tuner** (`stair_climber_locomotion/climb_tuner`). The tuner runs on the robot and
this GUI on the laptop, with a **digital twin** in RViz (optional: `rviz:=true`). It is used to tune the real robot's
climb phase by phase. What each phase and each parameter does: section "Tuning the climb on the real robot" of the
[stair_climber_locomotion README](../stair_climber_locomotion/README.md).

**Laptop only:** the Pi has no Qt, so `calleja build all` does not build this package (`PC_ONLY_PKGS`).

## Usage

```bash
# On the Pi
calleja climb
# On the laptop (ROS_DOMAIN_ID 42 and IP-based discovery only for these nodes)
ros2 launch stair_climber_climb_tuner_gui climb_tuner_gui.launch.py robot_ip:=<Tailscale IP of the Pi>
```

![Climb tuner GUI](doc/climb_tuner_gui.png)

Recommended flow, with the robot in front of the staircase:

1. **Phase 1:** lower `ciclos` (cycles) until the robot just reaches the riser and squares up. If the gait is slow,
   shorten `t_empuje` (push time). Press **Ejecutar la fase** (run the phase).
2. If it goes well, press **Siguiente ▶** (next) and **Ejecutar la fase**: each phase starts where the previous one
   ended (● in the list = the feet are at the start of that phase). If it goes wrong, **PARAR** (stop), place the
   robot, press **Ir al inicio de la fase** (go to the start of the phase), change the parameters and repeat.
3. Note every attempt (**Salió bien** / **Falló** = went well / failed, + text). It is kept on the Pi with the phase
   parameters.
4. **Guardar (Ctrl+S)** (save) whenever you want: it also saves a half-finished recipe. When `calleja climb` starts
   again, it starts from it.
5. At the end, **Subida entera** (whole climb), with or without "Pausar entre fases" (pause between phases) +
   **Continuar** (continue), to try the full sequence.

- **STOP:** red button, space or Esc. The robot stops in under 1 s (1 s steps) and stays where it is.
- **Global speed:** a 0.2-1.0 factor on all the times, to try slowly. It does not change the recipe.
- **Parameters:** typed in and applied with Enter. Lists are comma-separated. The robot rejects out-of-range values and
  says so in the log. "Valores por defecto de esta fase" (this phase's defaults) goes back to those of `climb_178`.
- **Margin to the limits:** for the selected phase, the minimum margin of each joint to its URDF limit, in degrees
  (orange < 5°, red = outside; with the IK and URDF of this laptop). The robot checks it again before moving.
- **Advanced, keyframes:** the table shows the keyframes of the phase. Editing a cell pins that keyframe (yellow) and
  replaces the generated one. With "Simétrico" (symmetric), the other leg copies the change. "Quitar las ediciones"
  (remove the edits) goes back to the generated ones. The first row is the end of the previous phase and cannot be
  edited.
- **Preview** (with `rviz:=true`): the slider and **Reproducir** (play) move the RViz twin through the selected phase
  (laptop IK). The twin is the solid model. The translucent model is the robot, with what is being sent to it (there
  are no position sensors: it is not measured).
- **Log:** commands, replies and warnings from the `climb_tuner` and the KT (unreachable points, slowed-down
  segments...).

## Launch arguments

| Argument | Default | What it does |
|---|---|---|
| `robot_ip` | (empty) | IP of the Pi (`ROS_STATIC_PEERS`). The Pi has to know the laptop's (`CALLEJA_PEERS` in `/etc/calleja.env`) |
| `domain_id` | 42 | Robot `ROS_DOMAIN_ID` (in Gazebo, the simulation's) |
| `recipe` | `real` | `real`: on save, the GUI also writes `config/climb_178_real.yaml` and the `climb_178_real` emote to the laptop's repo. `sim`: it writes nothing |
| `rviz` | `false` | `true`: also opens RViz with the twin and the robot. Not by default, because with the real robot its traffic loads the Pi 3B and delays the controllers (2026-12-17; without RViz the tuner worked well). In Gazebo it can be used without problems |
| `robot_name` | `stair_climber` | Robot namespace |

## Interfaces

| Interface | Type | |
|---|---|---|
| `/stair_climber/climb_tuner` (parameters) | `fase.<phase>.<parameter>`, `comun.*`, `editados.<phase>`, `velocidad` | read on connect, and written |
| `/stair_climber/climb_tuner/command` (pub) | `std_msgs/String` | `ir_inicio K`, `ejecutar K`, `ejecutar_desde K [pausa]`, `continuar`, `parar` (go to start, run, run from, continue, stop) |
| `/stair_climber/climb_tuner/state` (sub) | `std_msgs/String` (JSON) | state, phase, progress, message |
| `/stair_climber/climb_tuner/nota` (pub) | `std_msgs/String` | notes on the attempts |
| `/stair_climber/climb_tuner/guardar` (client) | `std_srvs/Trigger` | save on the robot |
| `/twin/joint_states` (pub) | `sensor_msgs/JointState` | twin (with `robot_state_publisher` in `/twin`, frames `twin/...`) |
| `/rosout` (sub) | `rcl_interfaces/Log` | warnings from the `climb_tuner` and the KT |

## Dependencies

`stair_climber_locomotion` (`climb_recipe` library and leg IK), `lsrc_mov_control`, `pluginlib`, `rclcpp`,
`sensor_msgs`, `std_msgs`, `std_srvs`, `urdf`, Qt5 (`qtbase5-dev`), and for the launch file `robot_state_publisher`,
`rviz2`, `tf2_ros`, `xacro` and `stair_climber_description`.
