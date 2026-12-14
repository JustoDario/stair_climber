# stair_climber_bringup

Launch files, Gazebo worlds and configuration to run Calleja in simulation (Gazebo Harmonic +
`gz_ros2_control`).

## Uso

```bash
# Everything: Gazebo + robot + controllers + crawl locomotion (stair_climber_locomotion).
# The defaults are the calibrated values (servo_effort 2.40 N m, front_ballast_kg 0.1)
ros2 launch stair_climber_bringup simulation.launch.py
# Lab III stairs (default, 178-179 mm risers): emote climb_178 with x:=0.30. foot:=normal|large picks the TPU sock.
# Test stairs (3 x 150 mm, y = 2 m) for the climb emote climb_150: x:=0.30 y:=2.0
#   (see the root README, "Probar en vivo la subida")
# Useful arguments: gui:=false (headless)  rviz:=true  world:=stairs  x:=0.242 y:=0.0 z:=0.06 yaw:=0.0
# use_casters:=true (ball casters on the front face of the head; false only to compare)
# servo_effort:=2.40 (N m, DS3225 datasheet at 5 V). Use e.g. 5.0 to study a motion without torque saturation
# front_ballast_kg:=0.1 (100 g against the front wall of the head, Justo; the climb needs it)
# locomotion:=false (only Gazebo and the controllers, e.g. to send trajectories by hand)
# sensors:=false (do not start the simulated HC-SR04 node, stair_climber_sim_sensors)

# Test 2 + test 1 (autonomy): Lab III stairs + tube of 10 x 50 cm in front of the robot + stairclimber_simple
# (stair_climber_manager). Args: obstacle_diameter:= obstacle_height:= obstacle_x:= obstacle_y:=
# obstacle_static:=false (0.5 kg tube that moves if touched) avoid_side:=right|left manager:=false gui:=false
ros2 launch stair_climber_bringup autonomy_simulation.launch.py

# Real robot (Raspberry Pi): ros2_control with the PCA9685 servos + controllers + crawl + sensors.
# dry_run:=true (no I2C, to test on a PC)  locomotion:=false  sensors:=false  servo_config:=<yaml>
ros2 launch stair_climber_bringup robot.launch.py

# Servo calibration of the real robot (GUI, on the Raspberry with a screen or VNC). See "Calibración de los servos"
ros2 launch stair_climber_bringup servo_calibration.launch.py

# Real robot sensors (camera_ros + HC-SR04 driver, same topics as the simulation)
ros2 launch stair_climber_bringup robot_sensors.launch.py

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
| `launch/autonomy_simulation.launch.py` | Escenario de la prueba 2: incluye `simulation.launch.py` con el robot a 20 cm de la primera contrahuella, crea el obstáculo (tubo de `obstacle_diameter` × `obstacle_height`, por defecto 0.10 × 0.50 m, tamaño sin confirmar, centrado en x = 0.40) y lanza `stairclimber_simple` de [`stair_climber_manager`](../stair_climber_manager/README.md) |
| `rviz/sensors.rviz` | RViz con el modelo, el cono del HC-SR04 (`/front_distance`) y la imagen de la cámara: `rviz2 -d $(ros2 pkg prefix stair_climber_bringup)/share/stair_climber_bringup/rviz/sensors.rviz --ros-args -p use_sim_time:=true` |
| `launch/robot_gazebo.launch.py` | Gazebo (servidor y GUI opcional), `robot_state_publisher`, spawn del robot, bridge y RViz opcional |
| `launch/robot_controllers.launch.py` | Spawners de `joint_state_broadcaster` y `legs_controller` |
| `config/stair_climber_bridge.yaml` | Bridge Gazebo → ROS: `/clock`, la cámara (`/camera/image_raw`, `/camera/camera_info`) y la rejilla de rayos del HC-SR04 (`/ultrasonic/sim_points`, interna: la usa `hc_sr04_sim`). Los sensores son *lazy*: Gazebo solo renderiza la cámara si alguien se suscribe |
| `launch/robot.launch.py` | **Robot real:** `robot_state_publisher` con `hardware:=real`, `ros2_control_node` con `lsrc_hardware/Pca9685SystemHardware`, `joint_state_broadcaster` + `legs_controller` (o `controller:=legs_position_controller`), el gateo (`locomotion:=`) y los sensores (`sensors:=`). Argumentos: `dry_run:=` `servo_config:=` `calibration_mode:=` |
| `launch/servo_calibration.launch.py` | **Robot real:** `robot.launch.py` en modo calibración (sin offsets, todos los servos a 90°, `legs_position_controller`) + la GUI `servo_calibration`. Argumentos: `dry_run:=` `servo_config:=` |
| `src/servo_calibration.cpp` | GUI de calibración (C++, Qt5): montaje, sentido de giro, offset y recorrido de cada servo; escribe `offset_rad` e `inverted` en `servo_config` |
| `calibration/images/` | Imágenes de la GUI (renders del URDF) y `poses.yaml` (ángulos de cada imagen, los que manda la GUI). Se regeneran con `tools/render_calibration_images.py` al cambiar una malla, un origen o un límite |
| `launch/robot_sensors.launch.py` | **Robot real:** driver de la cámara (`camera_ros`, 640 × 480, modo del sensor `1296:972` para el campo de visión completo, `frame_id` `camera_optical_frame`) y del HC-SR04 (`stair_climber_sensors`). Mismos topics que la simulación. Argumentos: `camera:=` `ultrasonic:=` `camera_info_url:=`. Necesita `camera_ros` y `stair_climber_sensors` en la Raspberry |
| `config/camera_info/rpi_camera_v13.yaml` | Calibración **nominal** de la cámara (datasheet, sin distorsión), la misma que en Gazebo. Sustituir por una calibración real (`camera_calibration`) |
| `worlds/stairs.sdf` | Suelo, escalera del Lab III (tramo 1, medida: 11 peldaños, primera contrahuella en x = 0.5 m) y escalera de prueba de 150 mm (3 peldaños, centrada en y = 2 m). Física a 1 ms. Sistema `Sensors` (ogre2) para la cámara y el HC-SR04 |


## Calibración de los servos (robot real)

Sirve para montar los horns y para que el bajo nivel sepa el sentido y el offset de cada servo. Así, el ángulo de cada
joint en el robot real es el mismo que en el URDF y en la simulación. Corre en la Raspberry, con pantalla o VNC:

```bash
ros2 launch stair_climber_bringup servo_calibration.launch.py
# En un PC, sin servos (solo para probar la GUI): dry_run:=true servo_config:=/tmp/servos.yaml
```

**Antes de empezar:**

- Prepara la Raspberry (permisos de I2C, cableado): ver "Instalación → En la Raspberry Pi" en el README raíz.
- Pon el robot sobre un soporte, con las piernas en el aire. Los servos se mueven solos.
- Si la Raspberry no tiene pantalla, abre la GUI en el portátil con `ssh -X <usuario>@<ip-de-la-pi>` (el launch corre
  en la Raspberry y la ventana sale en el portátil) o por VNC.

Al arrancar, todos los servos van a 90°. La GUI recorre los 6 servos en orden (cadera, fémur y tibia, izquierda y
luego derecha) y muestra el canal del PCA9685 de cada uno. Cada servo pasa por 4 pasos:

1. **Montaje.** Con el servo a 90°, monta el horn para que la pieza naranja quede como en la imagen.
2. **Sentido de giro.** El servo gira despacio de 90° a 115° (en las caderas, 114.8°, para no salir de sus límites) y
   vuelve rápido a 90°, en bucle. Indica si gira como la flecha azul o al revés. Si gira al revés, el servo queda
   marcado como `inverted`.
3. **Ajuste fino.** Con los botones ±0.5° / ±2°, deja la pieza exactamente a 90°. La corrección es el `offset_rad`.
   Si pasa de 10°, mejor recolocar el horn un diente.
4. **Recorrido.** Ya con la calibración aplicada, el joint va despacio entre sus límites del URDF (5° por dentro) y
   vuelve a 90°. Comprueba que llega a las dos posiciones de la imagen sin chocar.

Detalles de la GUI:

- El botón rojo **PARAR** congela todos los servos en su posición actual en cualquier momento.
- Al final, **Guardar** escribe `offset_rad` e `inverted` en el YAML. Por defecto es
  `stair_climber_description/config/servos.yaml`; con `--symlink-install`, el del código fuente, que es el que hay
  que subir al repo.
- Guarda una copia del archivo anterior en `.bak`.
- Los servos que se saltan conservan sus valores. `calibrated` solo pasa a `true` si se calibran los 6.

![Paso 2 de la calibración: sentido de giro del fémur izquierdo](calibration/images/left_femur_joint_dir.png)

Las imágenes se generan desde las mallas del URDF con la FK:

- con todos los demás joints a 90°;
- en naranja, lo que mueve el joint;
- vista a lo largo de su eje: desde detrás del robot en las caderas, desde el lado de la pierna en el fémur y la tibia.

Si cambia el modelo, regéneralas:

```bash
python3 src/stair_climber/stair_climber_bringup/tools/render_calibration_images.py   # workspace sourced
```

**Hechos verificados (2026-12-14, PC, `dry_run:=true`, pantalla virtual):**

- El flujo completo funciona y los comandos llegan al hardware interface:
  - **cadera normal** con +3.5° de corrección: recorre 0.148-2.065 rad (5°-115° + 3.5°);
  - **fémur invertido** con +2°: a 90° manda 1.536 rad, y recorre 3.019-0.052 rad;
  - las caderas ya calibradas se quedan en su 90°;
  - PARAR congela la posición;
  - el YAML se escribe con los valores correctos.
- `robot.launch.py dry_run:=true`: los controladores se activan y `/cmd_vel` mueve las articulaciones con el gateo.

**Pendiente:**

- probarlo con los servos reales;
- confirmar el rango de pulso del DS3225 (500-2500 µs, estimado) y el cableado de los canales;
- el `ros2_control_node` avisa de que no puede usar prioridad de tiempo real. En la Raspberry hay que dar permisos de
  `rtprio` al usuario, según la documentación de `ros2_control`.

## Topics e interfaces

- `/joint_states` (`joint_state_broadcaster`).
- `/legs_controller/follow_joint_trajectory` (action) y `/legs_controller/joint_trajectory` (topic).
- `/clock` (Gazebo).
- Sensores, iguales en simulación y en el robot real: `/camera/image_raw` y `/camera/camera_info`
  (`camera_optical_frame`) y `/front_distance` (`sensor_msgs/Range`, `ultrasonic_link`). En simulación los publica
  Gazebo + `stair_climber_sim_sensors` (`sensors:=false` para no lanzar su nodo); en el robot,
  `robot_sensors.launch.py`.
- Con la locomoción: `/cmd_vel` y `/stair_climber/execute_emote` (ver el README de `stair_climber_locomotion`).

## Estado verificado

Con la cabeza nueva (2026-12-13, headless): los controladores se activan, el robot apoya la base de la cabeza en el
suelo (los casters no tocan) y la marcha y la subida funcionan con los valores por defecto (ver el README de
`stair_climber_locomotion`). El SDF generado tiene los dos sensores y las dos esferas de los casters con `mu = 0`.

Prueba anterior (headless, 2026-12-07, con la convención de ángulos de servo):

- Los controladores pasan a `active` unos segundos después de lanzar.
- Las 6 interfaces de posición quedan reclamadas por `legs_controller`.
- El robot aparece en la postura de gateo (cadera π/2 / π/2, fémur 1.51356 / 1.62803, tibia 1.98 / 1.16159),
  apoyado sobre los casters (base a z = 0.046 m) y estable. (Desde el 2026-12-07 la simulación arranca sin casters por
  defecto: la base de la cabeza apoya en el suelo, base a z ≈ 0.037 m con 9° morro abajo en la postura de gateo.) `/joint_states` coincide con esos valores.
- La trayectoria de ejemplo (tibias de 1.98 / 1.16159 a 1.5 / 1.64159 rad) se completa con éxito y el robot
  avanza ≈ 5.7 cm (x de 0.257 a 0.314 m). Al final del empuje la base queda con un pitch de ≈ 0.34 rad
  (la parte trasera de la cabeza se levanta): pendiente de analizar.

## Pendiente de verificar

- **Escalera de prueba (`test_stairs_150`, no existe en el laboratorio):** 3 peldaños de 150 mm, misma huella y
  chaflán que la del Lab III, 0.8 m de ancho, centrada en y = 2 m con la primera contrahuella en x = 0.5 m. Sirve
  para probar la subida con alturas que el robot actual sí alcanza. Para empezar delante de ella, con la cara
  frontal a 5 mm de la contrahuella: `ros2 launch stair_climber_bringup simulation.launch.py x:=0.457 y:=2.0`.
- **Escalera (medida por el equipo, Lab III, tramo 1):** 11 peldaños; contrahuella 179 mm la primera y 178 mm el
  resto (media medida; rango medido 177-181 mm); huella 298.2 mm de contrahuella a contrahuella (media), con un
  chaflán de 10 mm a 45° en la arista, así que la parte plana mide ≈ 288 mm; ancho 1.95 m. Profundidad del
  rellano final: 1 m (estimado, sin medir).
- **Obstáculo de la prueba 2:** sin definir, no está en el mundo.
- **Ultrasonidos:** no está simulado todavía (M3).
- **Pose inicial:** cara frontal de la cabeza a unos 20 cm de la contrahuella (x = 0.262 m, calculado con el
  bounding box de la cabeza).
- **Gait:** el gateo está en `stair_climber_locomotion` (ver su README).
