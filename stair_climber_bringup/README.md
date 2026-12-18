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

# Test 2 + test 1 (autonomy): Lab III stairs + grey tube of 11 x 50 cm in front of the robot + the behaviour of
# stair_climber_manager: behavior:=simple (stairclimber_simple, sonar only, default) or behavior:=vision
# (stairclimber_vision + 2 stair_vision_node). Args: obstacle_diameter:= obstacle_height:= obstacle_x:= obstacle_y:=
# obstacle_static:=false (0.5 kg tube that moves if touched) avoid_side:=right|left|auto manager:=false gui:=false
ros2 launch stair_climber_bringup autonomy_simulation.launch.py behavior:=vision

# Real robot (Raspberry Pi): ros2_control with the PCA9685 servos + controllers + crawl + sensors.
# dry_run:=true (no I2C, to test on a PC)  locomotion:=false  sensors:=false  servo_config:=<yaml>
# The crawl uses the real-robot gait (stair_climber_locomotion/config/stair_climber_gait_real.yaml).
# gait_tuning:=true: gait_tuner instead of the crawl, to tune that gait live (on the Pi: `calleja tune`;
# GUI on the laptop: see "Calibrar el gait en el robot real" in the stair_climber_locomotion README)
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
| `launch/autonomy_simulation.launch.py` | Escenario de la prueba 2: incluye `simulation.launch.py` con el robot a 20 cm de la primera contrahuella, crea el obstáculo (tubo gris de `obstacle_diameter` × `obstacle_height`, por defecto 0.11 × 0.50 m: diámetro del equipo (2026-12-16), altura estimada; centrado en x = 0.40) y lanza el comportamiento de [`stair_climber_manager`](../stair_climber_manager/README.md): `behavior:=simple` (`stairclimber_simple`, por defecto) o `behavior:=vision` (`stairclimber_vision` con los nodos de visión) |
| `rviz/sensors.rviz` | RViz con el modelo, el cono del HC-SR04 (`/front_distance`) y la imagen de la cámara: `rviz2 -d $(ros2 pkg prefix stair_climber_bringup)/share/stair_climber_bringup/rviz/sensors.rviz --ros-args -p use_sim_time:=true` |
| `launch/robot_gazebo.launch.py` | Gazebo (servidor y GUI opcional), `robot_state_publisher`, spawn del robot, bridge y RViz opcional |
| `launch/robot_controllers.launch.py` | Spawners de `joint_state_broadcaster` y `legs_controller` |
| `config/stair_climber_bridge.yaml` | Bridge Gazebo → ROS: `/clock`, la cámara (`/camera/image_raw`, `/camera/camera_info`) y la rejilla de rayos del HC-SR04 (`/ultrasonic/sim_points`, interna: la usa `hc_sr04_sim`). Los sensores son *lazy*: Gazebo solo renderiza la cámara si alguien se suscribe |
| `launch/robot.launch.py` | **Robot real:** `robot_state_publisher` con `hardware:=real`, `ros2_control_node` con `lsrc_hardware/Pca9685SystemHardware`, `joint_state_broadcaster` + `legs_controller` (o `controller:=legs_position_controller`), el gateo (`locomotion:=`) y los sensores (`sensors:=`). Argumentos: `dry_run:=` `servo_config:=` `calibration_mode:=` |
| `launch/servo_calibration.launch.py` | **Robot real:** `robot.launch.py` en modo calibración (sin offsets, todos los servos a 90°, `legs_position_controller`) + la GUI `servo_calibration`. Argumentos: `dry_run:=` `servo_config:=`, y `robot:=false` / `gui:=false` para lanzar la GUI y el robot en ordenadores distintos |
| `launch/servo_calibration_arduino.launch.py` | **Sin la Raspberry:** solo la GUI, que manda los pulsos por USB serie a una Arduino Mega con `calleja_pca9685_slave`. Argumentos: `port:=` (por defecto `/dev/ttyUSB0`) y `servo_config:=` |
| `arduino/calleja_pca9685_slave/` | Sketch para la Arduino Mega 2560: esclavo serie que maneja la PCA9685 por I2C igual que `lsrc_hardware` |
| `src/servo_calibration.cpp` | GUI de calibración (C++, Qt5): montaje, sentido de giro, offset y recorrido de cada servo; escribe `offset_rad` e `inverted` en `servo_config` |
| `calibration/images/` | Imágenes de la GUI (renders del URDF) y `poses.yaml` (ángulos de cada imagen, los que manda la GUI). Se regeneran con `tools/render_calibration_images.py` al cambiar una malla, un origen o un límite |
| `launch/robot_sensors.launch.py` | **Robot real:** driver de la cámara (`camera_ros`, 640 × 480, modo del sensor `1296:972` para el campo de visión completo, `frame_id` `camera_optical_frame`) y del HC-SR04 (`stair_climber_sensors`). Mismos topics que la simulación. La cámara va montada del revés en la cabeza: `camera_orientation:=180` (por defecto) gira la imagen en el propio sensor, sin gastar CPU. Argumentos: `camera:=` `ultrasonic:=` `camera_info_url:=` `camera_orientation:=` (0, 90, 180 o 270). Necesita `camera_ros` y `stair_climber_sensors` en la Raspberry |
| `launch/servo_post_calibration.launch.py` | **Robot real:** post-calibración de los servos (rangos reales → límites del URDF, y ajuste fino con los dos pies en el mismo punto). GUI y gemelo en el portátil; `fake:=true` para probarla sin robot. Ver [abajo](#post-calibración-de-los-servos-robot-real) |
| `launch/calleja_status.launch.py` | **Robot real:** `robot_supervisor` + `status_leds`, siempre activos. Lo lanza el servicio `calleja-status` al encender la Pi, no se lanza a mano. Ver [`robot/`](robot/README.md#supervisor-y-leds-siempre-activos-calleja-status) |
| `robot/` | **En la Raspberry:** lanzador `calleja` (`start`, `stop`, `status`, `check`, `teleop`, `emote`, `bag`). Es la única forma de arrancar el robot real: servicio de systemd `calleja-robot` con una sola instancia, entorno con la libcamera de la Pi la última y comprobado con `ldd`, rosbag sin la imagen en bruto. Se instala con `robot/install.sh`. Ver [`robot/README.md`](robot/README.md) |
| `tools/build_libcamera_pi.sh` | **En la Raspberry:** instala las dependencias y compila libcamera 0.8.0 solo con `rpi/vc4` y los IPA firmados, en `~/libcamera_ws`. Sin ella `camera_ros` no publica imágenes (el IPA de `ros-jazzy-libcamera` tiene la firma rota y se cae). Después: `source ~/libcamera_ws/setup.bash` tras el de ROS. ≈ 50 min en la Pi 3B. Ver el paso 1b del [README principal](../README.md#en-la-raspberry-pi-robot-real) |
| `tools/medir_gateo/` | **En la Raspberry:** mide con el HC-SR04 las velocidades de gateo (y el giro) que usa la autonomía. Ver su [README](tools/medir_gateo/README.md) |
| `tools/recursos_pi/` | **En la Raspberry:** `medir.py` (CPU, RAM, temperatura y procesos mientras corre algo) y `optimizar_pi.sh` (apaga los servicios que el robot no usa; `--revert` lo deshace). Ver su [README](tools/recursos_pi/README.md) y el [informe de recursos](../docs/robot_real/recursos_pi/README.md) |
| `config/camera_info/rpi_camera_v13.yaml` | Calibración **real** de la cámara del robot (2026-12-16, RMS 0.17 px): intrínsecos y distorsión `plumb_bob`. Gazebo sigue con los nominales del datasheet |
| `tools/calibracion_camara/` | **Robot real:** calibración de la cámara (intrínsecos) y medida de la postura de reposo con un tablero en una tablet; la Pi manda las imágenes y el portátil las procesa. Guía: [`tools/calibracion_camara`](tools/calibracion_camara/README.md) |
| `worlds/stairs.sdf` | Suelo, escalera del Lab III (tramo 1, medida: 11 peldaños, primera contrahuella en x = 0.5 m) y escalera de prueba de 150 mm (3 peldaños, centrada en y = 2 m). Física a 1 ms. Sistema `Sensors` (ogre2) para la cámara y el HC-SR04 |


## Calibración de los servos (robot real)

Sirve para montar los horns y para que el bajo nivel sepa el sentido y el offset de cada servo. Así, el ángulo de cada
joint en el robot real es el mismo que en el URDF y en la simulación.

La Raspberry lleva **Ubuntu Server, sin escritorio** (con 1 GB de RAM no da para el de escritorio). La GUI no necesita
un escritorio en la Pi: basta con que su ventana se vea en otro ordenador. Hay dos formas.

**A) Recomendada: todo en la Pi, la ventana en el portátil por SSH (X11 forwarding).** Solo necesita SSH, el YAML se
guarda directamente en la Pi y no depende de que ROS 2 se descubra por la red:

```bash
# En el portátil (Ubuntu; en Windows, MobaXterm hace lo mismo)
ssh -X <usuario>@<ip-de-la-pi>
# Ya dentro de la Pi
source ~/calleja_ws/install/setup.bash
ros2 launch stair_climber_bringup servo_calibration.launch.py
```

Requisitos en la Pi, una sola vez: `sudo apt install xauth`, y `X11Forwarding yes` en `/etc/ssh/sshd_config`. En
Ubuntu viene así por defecto; si se cambia, hay que reiniciar con `sudo systemctl restart ssh`. Las librerías de Qt
las instala `rosdep`; no hace falta instalar ningún escritorio. Para comprobarlo: con `ssh -X`, `echo $DISPLAY` tiene
que mostrar algo como `localhost:10.0`.

**B) Alternativa: el robot en la Pi y la GUI en el portátil, por ROS 2.** Para cuando X11 por SSH no funcione o vaya
lento. El portátil tiene que tener el workspace compilado (la GUI es del mismo paquete):

```bash
# En la Pi (por SSH normal)
ros2 launch stair_climber_bringup servo_calibration.launch.py gui:=false
# En el portátil
ros2 launch stair_climber_bringup servo_calibration.launch.py robot:=false
```

- Los dos tienen que estar en la misma red, con el mismo `ROS_DOMAIN_ID` y sin `ROS_LOCALHOST_ONLY=1`.
- Las redes de la universidad (eduroam) suelen bloquear el descubrimiento de ROS 2: en ese caso, usad el hotspot de
  un móvil.
- Arriba de la GUI se ve **● Conectado al robot** en verde o **● SIN CONEXIÓN** en rojo.
- **El YAML se guarda en el portátil.** Para que la Pi lo use, haz commit y push en el portátil y `git pull` en la
  Pi, o cópialo con `scp`.

Si se lanza la GUI sin pantalla (por ejemplo, por SSH sin `-X`), se cierra con un mensaje que explica estas dos
opciones. El hardware sigue en marcha.

Para probar la GUI en un PC sin servos: `dry_run:=true servo_config:=/tmp/servos.yaml`.

**C) Sin la Raspberry: con una Arduino Mega 2560 conectada al portátil por USB.** Sirve para montar y calibrar los
servos aunque la Pi no esté a mano. No usa ROS en el lado del robot:

```
portátil (GUI) --USB serie--> Arduino Mega (calleja_pca9685_slave) --I2C--> PCA9685 --> servos
```

1. **Flashear la Mega, una vez.** Abre `arduino/calleja_pca9685_slave/calleja_pca9685_slave.ino` con el Arduino IDE
   (`./arduino-ide_<versión>.AppImage --no-sandbox`), elige la placa "Arduino Mega or Mega 2560" y el puerto
   (`/dev/ttyUSB0` en los clones con CH340, `/dev/ttyACM0` en las originales), y pulsa Upload. No necesita librerías:
   solo `Wire.h`.
2. **Cablear:** 5V→VCC, GND→GND, pin 20→SDA y pin 21→SCL de la PCA9685. Los servos, en los canales 0-5, y su
   potencia por el bornero V+/GND desde el UBEC o una fuente de 5-6 V, nunca desde la Mega. PDF con el esquema, los
   canales y el paso a paso: [`docs/cableado/arduino_mega_calibracion.pdf`](../docs/cableado/arduino_mega_calibracion.pdf).
3. **Lanzar la GUI** (cierra antes el monitor serie del IDE):

   ```bash
   ros2 launch stair_climber_bringup servo_calibration_arduino.launch.py port:=/dev/ttyUSB0
   ```

   Arriba aparece en verde **Arduino ... y PCA9685 conectadas**. Si sale en rojo, el mensaje dice qué revisar: el
   puerto, el sketch o el I2C. Al abrir el puerto la Mega se reinicia; unos 2 s después, todos los servos van a 90°.

**Protocolo serie** (115200 baudios, una orden por línea):

- `P` → `OK <1|0>` (1 = la PCA9685 responde);
- `S <canal> <µs>` fija el pulso de un canal (0 = salida apagada);
- `X` apaga todas las salidas.

Al arrancar, la Mega escribe `READY calleja_pca9685_slave 1 <1|0>` y deja todas las salidas apagadas: ningún servo se
mueve hasta que la GUI manda algo.

**La calibración sirve después en la Raspberry:**

- el sketch configura la PCA9685 y convierte µs en cuentas exactamente igual que `lsrc_hardware`;
- la GUI convierte ángulos en µs con los `min/max_pulse_us` y `range_rad` del YAML, como `lsrc_hardware` en modo
  calibración.

Con la misma placa PCA9685 y los mismos servos, los pulsos son idénticos. **El YAML se guarda en el portátil:** súbelo
al repo.

**Antes de empezar:**

- Prepara la Raspberry (permisos de I2C, cableado): ver "Instalación → En la Raspberry Pi" en el README raíz.
- Pon el robot sobre un soporte, con las piernas en el aire. Los servos se mueven solos.

Al arrancar, todos los servos van a 90°. La GUI recorre los 6 servos en orden (cadera, fémur y tibia, izquierda y
luego derecha) y muestra el canal del PCA9685 de cada uno. Cada servo pasa por 4 pasos:

1. **Montaje.** Con el servo a 90°, monta el horn para que la pieza naranja quede como en la imagen.
2. **Sentido de giro.** El servo gira despacio de 90° a 115° (en las caderas, 114.8°, para no salir de sus límites) y
   vuelve rápido a 90°, en bucle. Indica si gira como la flecha azul o al revés. Si gira al revés, el servo queda
   marcado como `inverted`.
3. **Ajuste fino.** Con los botones ±0.5° / ±2°, deja la pieza exactamente a 90°. La corrección es el `offset_rad`.
   Si pasa de 10°, mejor recolocar el horn un diente.
4. **Recorrido.** Ya con la calibración aplicada, el joint va despacio hasta sus límites del URDF, exactamente (sin margen; con
   `--limit-margin-deg` al regenerar las imágenes se puede dejar un margen), y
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
- Modo separado (`gui:=false` y `robot:=false`, en dos launch distintos del mismo PC): la GUI muestra SIN CONEXIÓN
  hasta que arranca el robot, luego Conectado, y el barrido llega al hardware (cadera 1.571 → 2.003 rad). Sin
  `DISPLAY`, la GUI sale con el mensaje de ayuda. **Sin probar:** `ssh -X` hasta una Raspberry real y el modo
  separado entre dos ordenadores.
- Modo Arduino (2026-12-15, con una Arduino simulada en un pseudo-terminal que contesta como el sketch):
  - no se manda nada hasta el `READY` de la Mega; después, los 6 canales a 1500 µs (90°);
  - el barrido de la cadera izquierda va de 1500 a 1775 µs (90° → 114.8°) por el canal 0;
  - el indicador pasa a verde con `OK 1`; al desconectar la Arduino sale en rojo "NO SE PUEDE ABRIR".
- El sketch compila para la Mega 2560 con `arduino-cli` 1.2.0 y `arduino:avr` 1.8.7: 8366 bytes de flash (3 %) y 456
  bytes de RAM (5 %).
- **Sin probar** con la Mega y la PCA9685 reales.
- `robot.launch.py dry_run:=true`: los controladores se activan y `/cmd_vel` mueve las articulaciones con el gateo.

**Pendiente:**

- probarlo con los servos reales;
- confirmar el rango de pulso del DS3225 (500-2500 µs, estimado) y el cableado de los canales;
- el `ros2_control_node` avisa de que no puede usar prioridad de tiempo real. En la Raspberry hay que dar permisos de
  `rtprio` al usuario, según la documentación de `ros2_control`.

## Post-calibración de los servos (robot real)

Se hace **después** de la calibración de montaje (sección anterior) y corrige dos cosas que se vieron al gatear con el
robot real (2026-12-17): la pierna derecha no baja tanto como la izquierda, aunque el controlador las manda al mismo
punto, y los servos no recorren los 180° teóricos de 500-2500 µs. Tiene dos fases, en este orden (decidido por Justo):

1. **Rangos, servo a servo.** Todos los servos a 1500 µs (90°). Para cada uno:
   - se baja el pulso poco a poco (−50/−10/−2 µs) hasta el tope real, o hasta que deje de zumbar si choca (extremo A);
   - se mueve el gemelo digital (URDF en RViz) hasta que su pierna esté igual que la del robot;
   - lo mismo subiendo el pulso (extremo B);
   - se comprueba el centro: el servo vuelve a 1500 µs y el gemelo va a donde dice la recta medida. Si no coinciden, el
     servo no es lineal y la GUI dice cuánto se desvía.

   La recta que pasa por los dos extremos sustituye a la suposición de 500-2500 µs = 180°, y los extremos pasan a ser los
   **límites del URDF**, en el robot real y también en simulación: el gemelo se mueve como el robot.
2. **Pies (ajuste fino), cuando ya están los 6 rangos.** Cabeza apoyada en una mesa plana. La GUI lleva las dos piernas a la
   misma posición del pie, con la IK de `stair_climber_locomotion` y la derecha en espejo. Hay varias posturas, en
   `calibration/fine_poses.yaml`: gateo, pies adelante, atrás, abiertos, y piernas abajo con el robot en el aire. Los dos
   pies tienen que tocar la mesa a la vez y quedar igual. Si no, se corrige con el ajuste (`trim`) del servo que toque,
   en pasos de 0.2° o de 1°, y se comprueba en las demás posturas.

Todo se guarda en `stair_climber_description/config/servo_ranges.yaml` (ver el
[README de description](../stair_climber_description/README.md#rangos-medidos-de-los-servos-configservo_rangesyaml)).

**Seguridad:**

- En `pulse_mode` el comando de cada joint es el pulso en µs. Lo recorta `lsrc_hardware` a **300-2700 µs** (límite duro:
  ni la GUI ni otro nodo pueden pasarlo).
- La GUI mueve los servos con una rampa de 200 µs/s (unos 18°/s) y no los hace saltar.
- **PARADA** (botón rojo o barra espaciadora) manda todos los servos a 1500 µs al instante. **SOLTAR** apaga la salida de
  todos: el servo deja de hacer fuerza, por si se queda bloqueado contra un tope. **Reanudar** los vuelve a 1500 µs.
- La GUI publica a 20 Hz a través de `pulse_watchdog`, que corre en el robot. Si pasa 1 s sin pulsos (GUI cerrada o
  Wi-Fi caído), manda todos los servos a 1500 µs.
- Robot en un soporte con las piernas en el aire para la fase 1, y la mano cerca de PARADA.

```bash
# En la Raspberry: el robot en pulse_mode (legs_position_controller + pulse_watchdog)
calleja calib
# En el portátil (mismo ROS_DOMAIN_ID y ROS_STATIC_PEERS = IP de la Pi): GUI + gemelo + RViz
ros2 launch stair_climber_bringup servo_post_calibration.launch.py robot:=false
# Al acabar: copiar el resultado a la Pi y volver al robot normal
scp stair_climber_description/config/servo_ranges.yaml \
    root@calleja:/root/calleja_ws/src/stair_climber/stair_climber_description/config/
ssh root@calleja 'calleja restart'
```

La GUI escribe en el `servo_ranges.yaml` del workspace del portátil: es el del repo, con `--symlink-install`. Hay que
subirlo al repo, porque es la calibración de este robot.

**Sin el robot (prueba en este PC):**

```bash
ros2 launch stair_climber_bringup servo_post_calibration.launch.py fake:=true
```

Hardware en `dry_run` más un **robot falso** (`fake_servo_robot`, en gris en RViz, debajo del gemelo semitransparente),
con errores inventados en cada servo (`calibration/fake_robot_truth.yaml`: escala del 90 al 105 % y desfases de unos
grados) y topes que no puede pasar. La GUI no conoce esos errores. Con `fake:=true` se guarda en
`/tmp/calleja_servo_ranges_fake.yaml`, nunca en el del repo.

| Fichero | Qué es |
|---|---|
| `src/servo_post_calibration.cpp` | GUI (C++, Qt5) |
| `src/pulse_watchdog.cpp` | Nodo del robot entre la GUI (`/servo_post_calibration/pulses`) y `/legs_position_controller/commands`; lo lanza `robot.launch.py pulse_mode:=true` |
| `src/fake_servo_robot.cpp` | Robot falso para las pruebas (`/fake_robot/joint_states`) |
| `include/stair_climber_bringup/servo_range.hpp` | Cálculos (recta, trim, rampa) y lectura/escritura de `servo_ranges.yaml`; tests en `test/servo_range_test.cpp` |
| `launch/servo_post_calibration.launch.py` | `robot:=` `gui:=` `fake:=` `dry_run:=` `servo_ranges:=` `servo_config:=` |
| `calibration/fine_poses.yaml` | Posturas del ajuste fino (desplazamientos respecto al standby de cada pierna) |
| `rviz/servo_post_calibration.rviz` | Gemelo (`/twin/robot_description`, frames `twin/...`) y robot falso |

**Ensayos (2026-12-17, en este PC con `fake:=true`, GUI manejada con clics en una pantalla virtual):**

| Prueba | Resultado |
|---|---|
| Fase 1, tibia izquierda (verdad: 10.22 µs/°, topes 5.0° y 129.0°) | A 566 µs = 5.5°, B 1828 µs = 128.9°: 10.23 µs/°, error en el centro 0.0°. Guardado en el fichero de `/tmp`; el del repo, sin tocar |
| Fase 2 con rangos exactos salvo +3° en el fémur derecho (error de ojo simulado) | Postura de gateo: real − gemelo = −3.00° en el fémur derecho y < 0.05° en los demás. Con trim +3°: 0.00°. Sigue en 0.00° en «pies abiertos» |
| Matar la GUI (`kill -9`) | A 1 s el watchdog manda los 6 servos a 1500 µs |
| Espacio / SOLTAR / Reanudar | 1500 µs al instante / 0 (salida apagada) / 1500 µs |
| `servo_range_test` (gtest, 7 tests) | Recupera la recta con servos normales e invertidos, trim, rampa, ida y vuelta del YAML siguiendo el enlace de `--symlink-install` |
| xacro con un `servo_ranges.yaml` de prueba | Los parámetros de `lsrc_hardware` dan el mismo pulso que la recta (también invertida) en todo el rango; límites del URDF = extremos − trim; `check_urdf` y `gz sdf` OK |

Sin probar todavía con el robot real.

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
  rellano final: 1 m (estimado, sin medir). Color beige claro, y el suelo del mismo color (dato del equipo,
  2026-12-16; el tono del modelo es estimado).
- **Obstáculo de la prueba 2:** sin definir, no está en el mundo.
- **Ultrasonidos:** no está simulado todavía (M3).
- **Pose inicial:** cara frontal de la cabeza a unos 20 cm de la contrahuella (x = 0.262 m, calculado con el
  bounding box de la cabeza).
- **Gait:** el gateo está en `stair_climber_locomotion` (ver su README).
