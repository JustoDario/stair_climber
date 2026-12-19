# stair_climber ("Calleja")

[![CI](https://github.com/JustoDario/stair_climber/actions/workflows/ci.yml/badge.svg)](https://github.com/JustoDario/stair_climber/actions/workflows/ci.yml)

Stair climber robot developed for the Mechatronics course (URJC). Legged robot (no wheels), max
25 × 25 × 25 cm, that crawls with two legs dragging its head (flat bottom), autonomously avoids an obstacle,
detects the first stair riser and climbs it.

## Estado del proyecto (2026-12-16)

Todo lo de esta sección está **verificado en simulación** (Gazebo Harmonic) con el modelo actual: cabeza nueva con 2
ball casters en la cara frontal, cámara y HC-SR04, servos DS3225 a su par de 5 V (2.40 N·m), lastre frontal de 100 g y
fricción μ = 1. La marcha y la subida van en lazo abierto; el HC-SR04 solo lo usa la autonomía. Robot real: ver la
última fila.

| Parte | Estado |
|---|---|
| Modelo (`stair_climber_description`) | Cabeza nueva (casters frontales, Raspberry Pi Camera v1.3, HC-SR04, sensores simulados en Gazebo), servos DS3225, tibia larga con calcetín de TPU (`foot:=normal\|large`). Masa ≈ 0.95 kg con el lastre; varias masas estimadas |
| Gateo con teleop (`/cmd_vel`) | Avanzar ≈ 9 mm/s y retroceder ≈ 12 mm/s rectos (< 1°), girar sobre sí mismo ≈ 3.8°/s. El arco gira menos de lo pedido |
| Subida (`climb_178`) | Sube los 3 primeros peldaños de la escalera del Lab III (179/178/178 mm) en 5 de 5 pruebas (arrancando recto, girado 5° a la izquierda o 10° a la derecha). Girado 10° a la izquierda no se cuadra contra la contrahuella y cae. **122 s por peldaño** (la prueba pide ≤ 1 min) |
| Cubo de 25 cm | Plegado cabe (242 × 214 × 125 mm). En reposo de marcha y de pie no cabe (solo aplica en reposo). Falta un emote para plegar/desplegar |
| Sensores | Cámara v1.3 (intrínsecos del datasheet) y HC-SR04 simulados con los mismos topics que en el robot real (`/camera/*`, `/front_distance`); el HC-SR04 ve la contrahuella y no el suelo. Launch de los sensores reales preparado (`robot_sensors.launch.py`) |
| Autonomía (evasión, contrahuella y subida) | Escenario fijo (tubo gris de Ø 11 cm, escalera beige). `stairclimber_vision` (sonar + cámara, recomendado): **rodea el tubo sin tocarlo y sube los 3 peldaños en 5 de 5 ensayos** (tubo centrado, desplazado ±8 cm, robot girado 10°), ≈ 2-2.3 min hasta la primera subida y ≈ 8.5 min en total. Tras el primer peldaño solo va recto y sube (`straight_after_first_step`). `stairclimber_simple` (solo sonar): 4.5-5.5 min hasta la subida; con el tubo desplazado lo toca. Ninguno cumple aún el minuto de la prueba. En simulación |
| Robot real | `robot.launch.py` con el hardware interface del PCA9685 (`lsrc_hardware`) y GUI de calibración de los servos (`servo_calibration.launch.py`), probados en un PC sin servos (`dry_run`). **Con el robot montado (2026-12-16), funciona en el robot real:** los 6 servos calibrados, el **gateo con teleop por teclado** (probado por Justo: va bien), el **HC-SR04** (`/front_distance` a 15 Hz, mide bien la pared a 27.6 cm) y la **cámara** (`camera_ros`, `/camera/image_raw` 640 × 480). Guía: [`docs/robot_real`](docs/robot_real/README.md). Red de la Pi configurada y probada (2026-12-16): Wi-Fi con prioridades y `ssh root@calleja` desde cualquier red ([`docs/red_pi`](docs/red_pi/README.md)) |

Registro de ensayos: [`docs/ensayos.md`](docs/ensayos.md).

### Robot real: gateo con teleop (2026-12-16)

Primer gateo del robot montado, con los servos calibrados, en el suelo del taller. `robot.launch.py` y
`teleop_twist_keyboard` corren en la Raspberry por SSH, con los mismos parámetros de marcha que en la simulación.
Pasos para reproducirlo: [`docs/robot_real/`](docs/robot_real/README.md).

<img src="docs/gifs/robot_real_gateo.gif" alt="Calleja gateando con teleop en el robot real" width="216">

GIF a x4 con los 4 vídeos seguidos: retroceder, avanzar, girar a la derecha y girar a la izquierda. Vídeos a velocidad
real ([`docs/videos/`](docs/videos/README.md#robot-real)): [retroceder](docs/videos/calleja_real_gateo_1.mp4),
[avanzar](docs/videos/calleja_real_gateo_2.mp4), [girar a la derecha](docs/videos/calleja_real_gateo_3.mp4) y
[girar a la izquierda](docs/videos/calleja_real_gateo_4.mp4).

**Con la calibración nueva (2026-12-17):** gateo con teleop después de la post-calibración de los servos y de ajustar
el gait en vivo con el gait tuner. GIF a x4; vídeo a velocidad real (58 s):
[descargar](docs/videos/calleja_real_gait_calibrado.mp4?raw=true).

<img src="docs/gifs/robot_real_gait_calibrado.gif" alt="Calleja gateando con el gait calibrado en el robot real" width="320">

### Subida de la escalera del Lab III y showcase de movimientos

| Subida: `climb_178` × 3 ([vídeo x4](docs/videos/calleja_escalera_lab3_178mm_x4.mp4)) | Showcase: avanzar, retroceder, giros, `lift_feet` y subida ([vídeo x4](docs/videos/calleja_showcase_movimientos_x4.mp4)) |
|---|---|
| ![Subida de 3 peldaños de la escalera del Lab III](docs/gifs/subida_escalera_lab3.gif) | ![Showcase de movimientos](docs/gifs/showcase_movimientos.gif) |

GIFs a x8; los vídeos enlazados van a x4 y con mejor calidad ([`docs/videos/`](docs/videos/README.md)).

### Autonomía: esquivar el obstáculo y subir (prueba 2 + prueba 1)

Comportamiento actual, `stairclimber_vision` (HC-SR04 + cámara), 2026-12-16: rodea el tubo gris de Ø 11 cm sin
tocarlo, se encara con la escalera y sube los 3 peldaños yendo recto tras el primero (3 peldaños en 5 de 5 ensayos en
Gazebo). A la izquierda Gazebo; a la derecha la imagen de depuración de la cámara, el estado y el HC-SR04
([vídeo x8](docs/videos/calleja_autonomia_vision_x8.mp4)). Detalle en
[`stair_climber_manager`](stair_climber_manager/README.md).

![stairclimber_vision: rodea el tubo y sube 3 peldaños](docs/gifs/autonomia_vision.gif)

Versión anterior, solo con el HC-SR04 (`stairclimber_simple`, 2026-12-13), con los sensores en RViz:
[vídeo x8](docs/videos/calleja_autonomia_evasion_subida_x8.mp4) y [GIF](docs/gifs/autonomia_evasion_subida.gif).

### Cubo de 25 cm ("Vitruvio")

El robot dentro del cubo de 25 cm mientras mueve todas las articulaciones. En rojo, lo que se sale.

**Plegado → reposo → barridos → marcha → subida** ([vídeo](docs/envolvente/calleja_envolvente_plegado.mp4)):

![Vitruvio: postura plegada y barridos](docs/gifs/vitruvio_plegado.gif)

**De pie, cubo en diagonal** ([vídeo](docs/envolvente/calleja_envolvente_diagonal.mp4); también
[de pie con el cubo recto](docs/envolvente/calleja_envolvente_erguido.mp4)):

![Vitruvio: de pie en diagonal](docs/gifs/vitruvio_erguido_diagonal.gif)

Resultados y cómo regenerarlos: [`docs/envolvente/`](docs/envolvente/README.md).

## Contenido

| Carpeta | Descripción | Estado |
|---------|-------------|--------|
| [`stair_climber_description/`](stair_climber_description/README.md) | Paquete ROS 2: xacro, meshes, `ros2_control` y visualización en RViz | v0.1 |
| [`stair_climber_bringup/`](stair_climber_bringup/README.md) | Paquete ROS 2: simulación en Gazebo (mundo con escalera, controladores), launch del robot real (servos por PCA9685, sensores) y GUI de calibración de los servos | v0.1 |
| [`stair_climber_locomotion/`](stair_climber_locomotion/README.md) | Paquete ROS 2: gateo con `legged_servo_robot_control` (configuración, emotes e IK de la pierna) y calibrador de la subida fase a fase (`climb_tuner`, `calleja climb`) | v0.1 |
| [`stair_climber_climb_tuner_gui/`](stair_climber_climb_tuner_gui/README.md) | Paquete ROS 2, solo portátil: GUI Qt del calibrador de la subida con gemelo digital en RViz | v0.1 |
| [`stair_climber_sim_sensors/`](stair_climber_sim_sensors/README.md) | Paquete ROS 2: sensores simulados con los mismos topics que los drivers reales (HC-SR04 → `/front_distance`) | v0.1 |
| [`stair_climber_sensors/`](stair_climber_sensors/README.md) | Paquete ROS 2: sensores en la Raspberry (HC-SR04 → `/front_distance`, `sensor_msgs/Range`) | v0.1 |
| [`controllers/`](controllers/README.md) | Paquete ROS 2 `stair_climber_controllers`: **torneo de controllers** de la escalera (una carpeta por integrante, evaluador común, selección del ganador). Reglas en [`controllers/TORNEO.md`](controllers/TORNEO.md) y resumen en [`docs/torneo/torneo_controllers.pdf`](docs/torneo/torneo_controllers.pdf) | v0.1 |
| [`stair_climber_macro/`](stair_climber_macro/README.md) | Paquete ROS 2: grabar una teleoperación del experto (gateo + subida) con `calleja grabar` y reproducirla tramo a tramo, vigilando el robot, con `calleja play` | v0.1 |
| [`stair_climber_manager/`](stair_climber_manager/README.md) | Paquete ROS 2: comportamiento de alto nivel (esquivar el obstáculo, encontrar la contrahuella y subir): `stairclimber_vision` (sonar + cámara) y `stairclimber_simple` (solo sonar) | v0.2 |
| [`stair_climber_vision/`](stair_climber_vision/README.md) | Paquete ROS 2: visión con OpenCV (tarea 6). Publica el ángulo respecto a la perpendicular de la escalera (`/vision/stairs/angle`) y el rumbo del obstáculo (`/vision/obstacle/angle`) | v0.1 |
| `thirdparty.repos` | Dependencias que se compilan desde el código fuente: `legged_servo_robot_control` (gateo y hardware interface de los servos) y `camera_ros` (driver de la cámara) | — |
| `simulacion/` | Simulación inicial en PyBullet (no es un paquete ROS) | Legacy, se sustituirá por Gazebo |
| [`cad/`](cad/README.md) | CAD de las piezas impresas: cabeza, tapa y cubierta de la cámara (STEP, **STL para imprimir**, planos con cotas y tornillería) y piernas (STL), con los ajustes de impresión | — |
| `docs/` | Registro de contribuciones, ensayos y material del informe | — |
| [`docs/bom.md`](docs/bom.md) | Lista de componentes del robot (BOM): qué lleva, para qué y dónde se compró | — |
| [`docs/envolvente/`](docs/envolvente/README.md) | Vídeos de la comprobación del cubo de 25 cm y cómo regenerarlos | — |
| [`docs/robot_real/`](docs/robot_real/README.md) | **Robot real paso a paso:** compilar en la Pi, calibrar los servos (con capturas de la GUI), arrancar y teleoperar | — |
| [`docs/cableado/`](docs/cableado/README.md) | Montaje eléctrico: esquemas de potencia y señales, pines de la Raspberry Pi 3B y canales de la PCA9685 | — |
| [`docs/red_pi/`](docs/red_pi/README.md) | Red de la Raspberry: Wi-Fi con prioridades (taller, hotspot, eduroam), acceso por SSH desde cualquier red con Tailscale (`ssh root@calleja`) y scripts de configuración | — |
| [`docs/videos/`](docs/videos/README.md) | Vídeos de la simulación: subida de la escalera y showcase de movimientos (GIFs en `docs/gifs/`) | — |
| `docs/contexto/` | PDF de contexto del proyecto (locomoción y subida con figuras) y su generador | v1.3 |
| [`tareas.pdf`](tareas.pdf) | Hoja de tareas pendientes del grupo (su generador está en `docs/tareas/`) | v1.0 |

## Instalación

### En el PC (simulación y desarrollo)

Requisitos: Ubuntu 24.04, [ROS 2 Jazzy](https://docs.ros.org/en/jazzy/Installation.html) y Gazebo
Harmonic (se instala con `ros-jazzy-ros-gz`).

```bash
mkdir -p ~/calleja_ws/src && cd ~/calleja_ws/src
git clone git@github.com:JustoDario/stair_climber.git
vcs import < stair_climber/thirdparty.repos   # sudo apt install python3-vcstool
cd ~/calleja_ws
rosdep update
rosdep install --from-paths src --ignore-src -y
colcon build --symlink-install
source install/setup.bash
```

Si `rosdep` o `apt` dicen `Unable to locate package ros-jazzy-...`, el repositorio de ROS 2 está desactivado (pasa tras
actualizar Ubuntu de versión). Hay que volver a añadirlo como en la
[instalación de ROS 2](https://docs.ros.org/en/jazzy/Installation/Ubuntu-Install-Debs.html). Para compilar en el PC
sin él, `camera_ros` también funciona con la libcamera de Ubuntu: `sudo apt install libcamera-dev`.

### En la Raspberry Pi (robot real)

La Raspberry Pi 3B lleva Ubuntu 24.04 y ROS 2 Jazzy, igual que el PC. Los pasos, en orden:

**0. Red y SSH.** La Pi se conecta sola por Wi-Fi (taller RoboTech, hotspot o eduroam) y se entra desde el portátil
con `ssh root@calleja` aunque estéis en redes distintas (Tailscale). Cómo entrar, cómo dar acceso a otro portátil,
mantenimiento y ensayos: **[`docs/red_pi/`](docs/red_pi/README.md)**.

**1. Workspace.** Es el mismo que en el PC, pero sin Gazebo ni RViz, que la Raspberry no necesita:

```bash
mkdir -p ~/calleja_ws/src && cd ~/calleja_ws/src
git clone https://github.com/JustoDario/stair_climber.git
vcs import < stair_climber/thirdparty.repos
cd ~/calleja_ws
rosdep update
rosdep install --from-paths src --ignore-src -y \
  --skip-keys "gz_ros2_control ros_gz_bridge ros_gz_sim rviz2 joint_state_publisher_gui"
# 1 GB de RAM: compilar de uno en uno para no quedarse sin memoria (tarda)
MAKEFLAGS=-j1 colcon build --symlink-install --parallel-workers 1
source install/setup.bash
```

Si la compilación se corta con `Killed` o `c++: fatal error: Killed signal`, se ha quedado sin memoria. Añade 2 GB de
swap una vez y vuelve a compilar:

```bash
sudo fallocate -l 2G /swapfile && sudo chmod 600 /swapfile && sudo mkswap /swapfile && sudo swapon /swapfile
echo '/swapfile none swap sw 0 0' | sudo tee -a /etc/fstab
```

**1b. libcamera para la cámara.** La `libcamera` del paquete `ros-jazzy-libcamera` (0.8.0) no sirve en la Pi: la firma de
su módulo IPA `ipa_rpi_vc4.so` no es válida (probablemente porque el paquete se recorta, `strip`, después de firmarlo), libcamera lo ejecuta aislado
en otro proceso y ese proceso se cae al empezar a capturar (`A list of V4L2 controls requires a ControlInfoMap`,
`Call timeout!`): `camera_ros` arranca pero no publica imágenes. Se compila libcamera 0.8.0 en la Pi, solo con lo de la
Pi 3, en un workspace aparte, con
[`stair_climber_bringup/tools/build_libcamera_pi.sh`](stair_climber_bringup/tools/build_libcamera_pi.sh) (instala las
dependencias de compilación, descarga, compila e instala en `~/libcamera_ws`; ≈ 50 min con `-j2` en la Pi 3B, medido
el 2026-12-16; se puede repetir sin rehacer lo ya compilado):

```bash
~/calleja_ws/src/stair_climber/stair_climber_bringup/tools/build_libcamera_pi.sh
```

El script comprueba que los IPA se firman (`IPA modules signed with` en la configuración de meson). Antes de lanzar el robot, después de
`/opt/ros/jazzy/setup.bash` y del workspace: `source ~/libcamera_ws/setup.bash`. Es la misma versión, así que
`camera_ros` (de `thirdparty.repos` o el paquete `ros-jazzy-camera-ros`) no hay que recompilarlo. Comprobación:
`LIBCAMERA_LOG_LEVELS=IPAManager:0 ros2 run camera_ros camera_node` dice `signature is valid`. La cámara se detecta
al arrancar (`camera_auto_detect=1` en `/boot/firmware/config.txt`); conectar el cable con la Pi apagada.

**2. Permisos** (después, cerrar sesión y volver a entrar):

- **I2C (PCA9685):** `sudo usermod -aG i2c $USER`. Comprueba que existe `/dev/i2c-1` (`ls /dev/i2c-1`). Si no existe,
  añade `dtparam=i2c_arm=on` a `/boot/firmware/config.txt` y reinicia. `i2cdetect -y 1` (paquete `i2c-tools`) debe
  mostrar el PCA9685 en `40`.
- **GPIO (HC-SR04 y LEDs):** ver "Permisos" en [`stair_climber_sensors`](stair_climber_sensors/README.md).
- **Tiempo real (opcional):** sin este permiso, `ros2_control` avisa de que no puede usar prioridad de tiempo real y
  funciona igual, con menos determinismo. Para darlo, según la documentación de `ros2_control`:
  `sudo addgroup realtime && sudo usermod -aG realtime $USER`, y en `/etc/security/limits.conf`:
  `@realtime soft rtprio 99`, `@realtime hard rtprio 99`, `@realtime soft memlock 102400` y
  `@realtime hard memlock 102400`.

**3. Cableado.** Guía visual paso a paso (potencia, pines de la Raspberry, servos en la PCA9685, sensor, botón y LEDs,
y la lista de comprobaciones antes de enchufar la batería): **[`docs/cableado/`](docs/cableado/README.md)**.

[![Pines de la Raspberry Pi 3B](docs/cableado/gpio_rpi3b.png)](docs/cableado/README.md)

Resumen:

- **Servos:** al PCA9685, en los canales de
  [`stair_climber_description/config/servos.yaml`](stair_climber_description/config/servos.yaml):
  - canales 0-2: cadera, fémur y tibia derechos;
  - canales 3-5: los izquierdos (montaje del equipo, 2026-12-16).

  El rango de pulso es provisional. Si enchufáis los servos en otro orden, cambiad el `channel` en el YAML antes de
  calibrar. Los DS3225 se alimentan del
  UBEC, nunca directamente de la batería 2S.
- **HC-SR04:** ver "Cableado" en [`stair_climber_sensors`](stair_climber_sensors/README.md). El Echo va con divisor
  de tensión.
- **Cámara:** cable plano al conector CSI.

**4. Calibrar y montar los servos (después del cableado, antes del primer arranque).** Guía con capturas de cada
pantalla: **[`docs/robot_real/`](docs/robot_real/README.md#4-calibrar-los-servos)**. Pon el robot sobre un soporte
con las piernas en el aire:

```bash
ros2 launch stair_climber_bringup servo_calibration.launch.py
```

La GUI pone todos los servos a 90° y va servo a servo:

1. montar el horn como en la imagen;
2. comprobar el sentido de giro;
3. ajustar el offset;
4. comprobar el recorrido.

[![Paso 1 de la calibración: montar el horn](docs/robot_real/img/calibracion_01_montaje.png)](docs/robot_real/README.md#4-calibrar-los-servos)

Al final guarda los offsets y sentidos en `servos.yaml`: súbelo al repo, porque es la calibración de **este** robot.

- **Pantalla:** la Raspberry lleva Ubuntu Server, sin escritorio. Conéctate desde el portátil con
  `ssh -X root@calleja` ([red de la Pi](docs/red_pi/README.md)) y lanza ahí el mismo comando: la ventana se abre en el portátil y el YAML se guarda
  en la Pi. En la Pi hace falta `sudo apt install xauth` una vez. Si X11 por SSH no funciona, se puede lanzar el robot
  en la Pi (`gui:=false`) y la GUI en el portátil (`robot:=false`).
- **Sin la Raspberry:** con una Arduino Mega 2560 conectada al portátil por USB, usando
  `servo_calibration_arduino.launch.py`. Ver el
  [PDF del montaje con la Mega](docs/cableado/arduino_mega_calibracion.pdf).
- Pasos con detalle en [`stair_climber_bringup`](stair_climber_bringup/README.md#calibración-de-los-servos-robot-real).
- Repite la calibración si desmontas un horn o cambias un servo.

**5. Arrancar el robot y teleoperar:** ver "Uso → 5. Robot real" y [`docs/robot_real/`](docs/robot_real/README.md).
Para comprobar todo esto en el PC sin hardware, usa `dry_run:=true` en los dos launch.

## Uso

```bash
# Ver el modelo en RViz y mover los joints con sliders
ros2 launch stair_climber_description robot_state_publisher.launch.py
```

### 1. Lanzar la simulación (Gazebo con GUI + robot + controladores + gateo)

```bash
# Terminal 1 (tarda ≈ 30 s)
ros2 launch stair_climber_bringup simulation.launch.py
```

- Los valores por defecto son los calibrados: `servo_effort:=2.40` (par del DS3225 a 5 V, en N·m) y
  `front_ballast_kg:=0.1` (lastre de 100 g en la pared frontal de la cabeza; la subida lo necesita).
- Por defecto el robot aparece con su parte delantera (los casters) a 20 cm de la escalera medida del Lab III, con
  contrahuellas de 178-179 mm (emote `climb_178`). En `y = 2.0` hay una escalera de prueba con contrahuellas de
  150 mm (emote `climb_150`).
- Sensores (los mismos topics que en el robot real; ver [`stair_climber_sim_sensors`](stair_climber_sim_sensors/README.md)):
  la cámara publica en `/camera/image_raw` y `/camera/camera_info`, y el HC-SR04 en `/front_distance`
  (`sensor_msgs/Range`). `sensors:=false` no lanza el nodo del ultrasonidos simulado.
- `foot:=normal` (por defecto) o `foot:=large`: calcetín de TPU de la tibia larga. La marcha y la subida están
  calibradas con el normal.
- Otros argumentos:
  - `gui:=false`: sin ventana;
  - `x:= y:= yaw:=`: posición inicial;
  - `locomotion:=false`: solo Gazebo y controladores.

  Lista completa en el README de [`stair_climber_bringup`](stair_climber_bringup/README.md).

### 2. Teleoperar con el teclado

```bash
# Terminal 2 (con el workspace sourced)
ros2 run teleop_twist_keyboard teleop_twist_keyboard
```

| Tecla | Movimiento (simulación, 2026-12-13, cabeza nueva y DS3225) |
|---|---|
| `i` | Avanzar recto (≈ 9 mm/s, 0.7° de desvío en 20 s) |
| `,` | Retroceder recto (≈ 12 mm/s, < 1° de desvío en 18 s) |
| `j` / `l` | Girar sobre sí mismo a la izquierda / derecha (≈ 3.8°/s) |
| `u` / `o` | Avanzar en arco (gira ≈ 3 veces menos de lo pedido) |
| `k` o soltar | Parar (vuelve al reposo a los 0.6 s sin teclas) |

- La tecla `q`/`z` no cambia la velocidad: el gait usa los parámetros del YAML de locomoción.
- Sin teclado: `ros2 topic pub -r 10 /cmd_vel geometry_msgs/msg/Twist "{linear: {x: 0.05}}"`.

### 3. Probar en vivo la subida de la escalera (emote `climb_178`)

```bash
# Terminal 1: robot (casters) a ≈ 14 cm de la escalera del Lab III (178-179 mm)
ros2 launch stair_climber_bringup simulation.launch.py x:=0.30

# Terminal 2: un peldaño por envío (≈ 122 s cada uno); el bucle sube los 3 primeros peldaños
for i in 1 2 3; do
  ros2 action send_goal --feedback /stair_climber/execute_emote lsrc_interfaces/action/ExecuteEmote "{emote_name: climb_178}"
done
```

Para la escalera de prueba de 150 mm: `x:=0.30 y:=2.0` en el launch y `climb_150` en el emote.

- El emote anda solo hasta la contrahuella, se cuadra contra ella y sube. Arranca bien hasta ≈ 250 mm de la
  contrahuella y recto o girado hasta 10° a la derecha; girado a la izquierda, solo hasta ≈ 5° (los casters
  ruedan por la contrahuella y no siempre lo cuadran). Si acercas el robot con el teclado, déjalo recto.
- Mientras se ejecuta un emote, el teclado no tiene efecto.
- Fases, resultados y limitaciones: README de [`stair_climber_locomotion`](stair_climber_locomotion/README.md).
- **Robot real:** `climb_178` no sube en el robot real (2026-12-17). La subida se ajusta fase a fase con el calibrador
  (`calleja climb` + [`stair_climber_climb_tuner_gui`](stair_climber_climb_tuner_gui/README.md)) y queda en el emote
  `climb_178_real`.

### 4. Autonomía: esquivar el obstáculo y subir

Dos comportamientos: `stairclimber_vision` (sonar + cámara, recomendado) y `stairclimber_simple` (solo sonar).

```bash
# Terminal 1: escalera del Lab III, robot a 20 cm de la contrahuella, tubo gris de 11 x 50 cm delante y el comportamiento
ros2 launch stair_climber_bringup autonomy_simulation.launch.py behavior:=vision   # o behavior:=simple (por defecto)

# Terminal 2 (opcional): estado del comportamiento, lo que ve la cámara y sensores en RViz
ros2 topic echo /calleja/behavior_state            # estado del manager (vision o simple)
ros2 run rqt_image_view rqt_image_view /vision/debug_image
rviz2 -d $(ros2 pkg prefix stair_climber_bringup)/share/stair_climber_bringup/rviz/sensors.rviz --ros-args -p use_sim_time:=true
```

- Lado del rodeo: `avoid_side:=right|left` (y `auto` con `vision`, por defecto: el lado contrario al que esté
  desplazado el tubo).
- Tamaño y posición del tubo: `obstacle_diameter:=` `obstacle_height:=` `obstacle_x:=` `obstacle_y:=`; pose del robot:
  `x:=` `y:=` `yaw:=`.
- Estados y parámetros en [`stair_climber_manager`](stair_climber_manager/README.md).

#### Autonomía con cámara (`stairclimber_vision`)

![stairclimber_vision: rodea el tubo y sube 3 peldaños](docs/gifs/autonomia_vision.gif)

[Vídeo completo (x8)](docs/videos/calleja_autonomia_vision_x8.mp4), versión actual (2026-12-16): a la izquierda Gazebo,
a la derecha lo que ve la cámara del robot con las detecciones y el estado del comportamiento. Tubo gris de Ø 11 cm
centrado y escalera beige (los colores reales). Rodea el tubo sin tocarlo, manda la primera subida ≈ 130 s después de
arrancar y sube los 3 peldaños (`DONE` ≈ 510 s después de arrancar).

Usa, además del HC-SR04, los ángulos que [`stair_climber_vision`](stair_climber_vision/README.md) saca de la cámara:
el rumbo del tubo (para decidir por qué lado y cuánto rodearlo) y el ángulo de la escalera (para encararse con ella).
Comparado con `stairclimber_simple` en Gazebo (2026-12-16, tiempo hasta la primera subida):

| Caso | `stairclimber_simple` | `stairclimber_vision` |
|---|---|---|
| Tubo centrado | 325 s hasta la subida | 127 s |
| Tubo 8 cm a un lado | Lo toca y se para (probado con el tubo a la izquierda) | 120-137 s, sin tocarlo, por el lado libre (probado a los dos lados) |
| Robot girado 10° | 261 s | 138 s |

- **Mejora:** ≈ 2-2.5 veces más rápido, sabe dónde está el tubo y llega a la contrahuella con el rumbo corregido.
- **Progreso del 2026-12-16:**
  - Visión nueva de Erik (PRs #5-#7): un solo nodo que mide con las dos posturas del robot, sin el falso obstáculo en
    la base de la contrahuella, con el tubo y los colores reales en la simulación.
  - **Simplificación tras el primer peldaño** (`straight_after_first_step`, por defecto): las decisiones difíciles
    (rodear el tubo y encararse con la escalera) solo se toman en el suelo. Después basta con avanzar recto y mandar
    `climb_178`, que empuja la cabeza contra la contrahuella y cuadra el robot solo. Girar sobre la huella (≈ 29 cm)
    era lo que lo hacía caer. Resultado, de uno en uno: **3 peldaños en 5 de 5** (antes 4 de 5).
  - Antes de cada subida para el gateo 1 s, y un `climb_178` que acaba en < 30 s no cuenta como peldaño: así se
    evita un `DONE` falso que se vio en Gazebo.
- **No resuelve:** el minuto de la prueba (el gateo va a ≈ 1 cm/s). Sin IMU, el nodo no sabe si el robot se ha caído.
- En Gazebo el robot reposa en dos posturas (morro arriba/abajo) que cambian los ángulos de la cámara: el nodo de
  visión mide cada imagen con las dos y el comportamiento elige. Detalle en
  [`stair_climber_manager`](stair_climber_manager/README.md) y ensayos en [`docs/ensayos.md`](docs/ensayos.md).

### 5. Robot real: calibrar, arrancar y teleoperar

Guía completa: **[`docs/robot_real/`](docs/robot_real/README.md)**. En la Pi todo se lanza con la orden `calleja`
([`stair_climber_bringup/robot/`](stair_climber_bringup/robot/README.md)); antes de nada, `calleja busy` (la Pi la
usan varias personas). Para entrar en la Pi: [`docs/red_pi/ACCESO.md`](docs/red_pi/ACCESO.md).

Hay tres calibraciones, en este orden. Las tres se guardan en el repo y la Pi las lee sin recompilar:

| Calibración | Qué corrige | Dónde se guarda | Cuándo repetirla |
|---|---|---|---|
| 1. Montaje | Cero y sentido de cada servo | `stair_climber_description/config/servos.yaml` | Al montar o desmontar un horn |
| 2. Post-calibración (rangos + ajuste fino) | Recorrido real de cada servo y que los dos pies vayan al mismo punto | `stair_climber_description/config/servo_ranges.yaml` | Después del montaje, o si una pierna no baja como la otra |
| 3. Gait | Cómo gatea en el suelo real (resbalones, velocidad, rumbo) | `stair_climber_locomotion/config/stair_climber_gait_real.yaml` | Al cambiar de suelo o después de 1-2 |

Las GUI van en el portátil (con RViz, la Pi no puede). En el portátil, antes de cada una:

```bash
cd ~/calleja_ws && source install/setup.bash
unset ROS_LOCALHOST_ONLY; export ROS_DOMAIN_ID=42 ROS_STATIC_PEERS=<IP de Tailscale de la Pi>
```

**1. Montaje** (robot en un soporte, piernas en el aire): `ssh -X root@calleja` y
`ros2 launch stair_climber_bringup servo_calibration.launch.py` (con `calleja stop` antes). Detalle y capturas en
[`docs/robot_real/`](docs/robot_real/README.md).

**2. Post-calibración** ([detalle](stair_climber_bringup/README.md#post-calibración-de-los-servos-robot-real)):

```bash
calleja calib                                                                     # en la Pi
ros2 launch stair_climber_bringup servo_post_calibration.launch.py robot:=false   # en el portátil
```

- *Pestaña 1, rangos* (robot en un soporte): para cada servo, baja el pulso con los botones de µs hasta su tope real
  (o hasta que zumbe), mueve el gemelo de RViz (semitransparente) hasta que su pierna quede igual que la real, y lo
  mismo hacia el otro tope. La GUI comprueba el centro. Esos topes pasan a ser los límites del URDF, también en
  simulación. **Espacio = PARADA** (todos a 1500 µs); SOLTAR deja los servos sin fuerza.

  ![Post-calibración: rangos servo a servo y gemelo digital en RViz](docs/robot_real/img/gui_rangos.png)

- *Pestaña 2, ajuste fino* (cabeza apoyada en una mesa): cada postura lleva los dos pies al mismo punto con la IK. Si
  un pie toca antes o queda distinto, corrige el servo que toque con ±0.2° / ±1° y comprueba las demás posturas.
  Al acabar, «Guardar ajuste fino».

  ![Post-calibración: ajuste fino con los dos pies en el mismo punto](docs/robot_real/img/gui_pies.png)

  (Capturas con `fake:=true`: el robot gris es un robot falso con errores inventados, para probar la GUI sin el robot.)

- La GUI guarda en el repo del portátil. Pásalo a la Pi:
  `scp stair_climber_description/config/servo_ranges.yaml root@calleja:/root/calleja_ws/src/stair_climber/stair_climber_description/config/`

**3. Gait** ([detalle](stair_climber_locomotion/README.md#calibrar-el-gait-en-el-robot-real-gait-tuner)), con el
robot en el suelo donde va a trabajar:

```bash
calleja stop; calleja tune                                                        # en la Pi
ros2 launch stair_climber_locomotion gait_tuner_gui.launch.py robot_ip:=<IP de Tailscale de la Pi>   # en el portátil
```

![Gait tuner: el robot repite el movimiento y cada cambio se aplica en el paso siguiente](docs/robot_real/img/gui_gait.png)

Cómo calibrarlo:

1. Pulsa `1` (Avanzar): el robot gatea sin parar. **Espacio** lo para; si se cierra la GUI o se cae la red, se para
   solo en 1 s.
2. **Si los pies resbalan**, baja la postura (*Pies: altura (z)* más negativa: más carga en los pies) o acorta la
   *Longitud de paso*.
3. **Para ir más rápido**, sube la *Frecuencia* poco a poco (máx. 2 Hz). Si el robot avanza menos con más frecuencia,
   los pies resbalan o los servos no llegan: vuelve atrás. Los avisos del robot salen abajo.
4. **Si se desvía**, ajusta la *Escala de paso* de la pierna que se queda corta (+ = pasos más largos).
5. *Altura de paso*: lo justo para que el pie no arrastre en el swing.
6. Repite con `2`, `3` y `4` (retroceder y girar): cada movimiento tiene sus parámetros.
7. **Guardar (Ctrl+S)**: lo escribe la Pi en su repo y la GUI en el del portátil. Haz commit del de tu portátil.

Resultado con la calibración del 2026-12-17 (GIF a x4; [vídeo](docs/videos/calleja_real_gait_calibrado.mp4?raw=true)):

<img src="docs/gifs/robot_real_gait_calibrado.gif" alt="Gateo con el gait calibrado" width="320">

**Arrancar y teleoperar** (dos terminales SSH en la Pi):

```bash
calleja start sensors:=false     # terminal 1: servos + controladores + gateo (sin sensores: arranca antes)
calleja teleop                   # terminal 2: i avanzar, , retroceder, j/l girar, k parar, q/z velocidad
calleja emote climb_178          # terminal 2, tras salir del teleop: subir un peldaño (robot frente a la contrahuella)
calleja stop                     # al acabar
```

Al arrancar, los servos van **de golpe** a la postura de gateo: robot en el suelo y sujeto. Si el teleop deja de
mandar comandos 0.6 s (por ejemplo, se cae el SSH), el robot se para.

La autonomía con cámara en el robot real se lanza con `real_robot:=true` (postura de reposo del robot real: cuerpo
plano en el suelo, cámara 3° hacia abajo; ver [la calibración de la cámara](stair_climber_bringup/tools/calibracion_camara/README.md)).
Las velocidades de giro y de avance de la autonomía siguen medidas en simulación: hay que medirlas de nuevo en el
robot real (ver [`stair_climber_manager`](stair_climber_manager/README.md)).

### 6. Comprobar el cubo de 25 cm (al cambiar una malla o un límite)

```bash
cd ~/calleja_ws && source install/setup.bash
python3 src/stair_climber/stair_climber_description/tools/envelope/envelope_video.py diagonal envolvente_diagonal.mp4
```

Genera un vídeo con el robot dentro del cubo. Las piezas que se salen aparecen en rojo, junto con lo que
sobresale y el % de fotogramas dentro. Modos y resultados actuales en
[`docs/envolvente/`](docs/envolvente/README.md).

## Cómo contribuir

**Torneo de controllers (17 al 20-dic-2026):** cada integrante desarrolla su controller de subida o de autonomía en
`controllers/<persona>/` y se evalúa con `controllers/torneo/evaluar.py`. Reglas, contrato, métricas y calendario en
[`controllers/TORNEO.md`](controllers/TORNEO.md). Entregas hasta el **19-dic, 23:59**.

Lee [CONTRIBUTING.md](CONTRIBUTING.md) antes de tu primer PR: flujo de ramas, documentación
obligatoria en los README, uso de agentes de IA y la CI que se ejecuta en cada PR.

Si usas un agente de IA (Claude Code u otro), el contexto completo del proyecto está en
[CLAUDE.md](CLAUDE.md): objetivos, hardware, estado actual y problemas conocidos del modelo.
