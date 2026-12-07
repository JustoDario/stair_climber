# stair_climber_bringup

Launch files, Gazebo worlds and configuration to run Calleja in simulation (Gazebo Harmonic +
`gz_ros2_control`).

## Uso

```bash
# Everything: Gazebo + robot + controllers + crawl locomotion (stair_climber_locomotion)
ros2 launch stair_climber_bringup simulation.launch.py
# Useful arguments: gui:=false (headless)  rviz:=true  world:=stairs  x:=0.262 y:=0.0 z:=0.06 yaw:=0.0
#                   locomotion:=false (only Gazebo and the controllers, e.g. to send trajectories by hand)

# Drive the crawl with the keyboard
ros2 run teleop_twist_keyboard teleop_twist_keyboard

# Or in two terminals
ros2 launch stair_climber_bringup robot_gazebo.launch.py
ros2 launch stair_climber_bringup robot_controllers.launch.py
```

Mover las piernas a mano (con `locomotion:=false`; ejemplo: un "empuje" desde la postura inicial abriendo las tibias, 2 s):

```bash
ros2 action send_goal /legs_controller/follow_joint_trajectory control_msgs/action/FollowJointTrajectory \
"{trajectory: {joint_names: [left_hip_joint, left_femur_joint, left_tibia_joint, right_hip_joint, right_femur_joint, right_tibia_joint],
  points: [{positions: [1.5708, 1.51356, 1.5, 1.5708, 1.62803, 1.64159], time_from_start: {sec: 2}}]}}"
```

## Contenido

| Archivo | Descripción |
|---------|-------------|
| `launch/simulation.launch.py` | Incluye `robot_gazebo`, `robot_controllers` y (si `locomotion:=true`, por defecto) el gateo de `stair_climber_locomotion`. Los spawners esperan (hasta 60 s) al `controller_manager` |
| `launch/robot_gazebo.launch.py` | Gazebo (servidor y GUI opcional), `robot_state_publisher`, spawn del robot, bridge y RViz opcional |
| `launch/robot_controllers.launch.py` | Spawners de `joint_state_broadcaster` y `legs_controller` |
| `config/stair_climber_bridge.yaml` | Bridge Gazebo → ROS (de momento solo `/clock`) |
| `worlds/stairs.sdf` | Suelo y escalera del Lab III (tramo 1, medida): 11 peldaños, primera contrahuella en x = 0.5 m. Física a 1 ms |

## Topics e interfaces

- `/joint_states` (`joint_state_broadcaster`).
- `/legs_controller/follow_joint_trajectory` (action) y `/legs_controller/joint_trajectory` (topic).
- `/clock` (Gazebo).
- Con la locomoción: `/cmd_vel` y `/stair_climber/execute_emote` (ver el README de `stair_climber_locomotion`).

## Estado verificado (prueba headless, 2026-12-07, con la convención de ángulos de servo)

- Los controladores pasan a `active` unos segundos después de lanzar.
- Las 6 interfaces de posición quedan reclamadas por `legs_controller`.
- El robot aparece en la postura de gateo (cadera π/2 / π/2, fémur 1.51356 / 1.62803, tibia 1.98 / 1.16159),
  apoyado sobre los casters (base a z = 0.046 m) y estable. `/joint_states` coincide con esos valores.
- La trayectoria de ejemplo (tibias de 1.98 / 1.16159 a 1.5 / 1.64159 rad) se completa con éxito y el robot
  avanza ≈ 5.7 cm (x de 0.257 a 0.314 m). Al final del empuje la base queda con un pitch de ≈ 0.34 rad
  (la parte trasera de la cabeza se levanta): pendiente de analizar.

## Pendiente de verificar

- **Escalera (medida por el equipo, Lab III, tramo 1):** 11 peldaños; contrahuella 179 mm la primera y 178 mm el
  resto (media medida; rango medido 177-181 mm); huella 298.2 mm de contrahuella a contrahuella (media), con un
  chaflán de 10 mm a 45° en la arista, así que la parte plana mide ≈ 288 mm; ancho 1.95 m. Profundidad del
  rellano final: 1 m (estimado, sin medir).
- **Obstáculo de la prueba 2:** sin definir, no está en el mundo.
- **Ultrasonidos:** no está simulado todavía (M3).
- **Pose inicial:** cara frontal de la cabeza a unos 20 cm de la contrahuella (x = 0.262 m, calculado con el
  bounding box de la cabeza).
- **Gait:** el gateo está en `stair_climber_locomotion` (ver su README).
