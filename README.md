# stair_climber ("Calleja")

[![CI](https://github.com/JustoDario/stair_climber/actions/workflows/ci.yml/badge.svg)](https://github.com/JustoDario/stair_climber/actions/workflows/ci.yml)

Stair climber robot developed for the Mechatronics course (URJC). Legged robot (no wheels), max
25 × 25 × 25 cm, that crawls with two legs dragging its head (flat bottom), autonomously avoids an obstacle,
detects the first stair riser and climbs it.

## Estado del proyecto (2026-12-13)

Todo lo de esta sección está **verificado en simulación** (Gazebo Harmonic) con el modelo actual: cabeza nueva con 2
ball casters en la cara frontal, cámara y HC-SR04, servos DS3225 a su par de 5 V (2.40 N·m), lastre frontal de 100 g,
fricción μ = 1 y lazo abierto (los sensores aún no se usan). En el robot real todavía no hay ensayos.

| Parte | Estado |
|---|---|
| Modelo (`stair_climber_description`) | Cabeza nueva (casters frontales, Raspberry Pi Camera v1.3, HC-SR04, sensores simulados en Gazebo), servos DS3225, tibia larga con calcetín de TPU (`foot:=normal\|large`). Masa ≈ 0.95 kg con el lastre; varias masas estimadas |
| Gateo con teleop (`/cmd_vel`) | Avanzar ≈ 9 mm/s y retroceder ≈ 12 mm/s rectos (< 1°), girar sobre sí mismo ≈ 3.8°/s. El arco gira menos de lo pedido |
| Subida (`climb_178`) | Sube los 3 primeros peldaños de la escalera del Lab III (179/178/178 mm) en 5 de 5 pruebas (arrancando recto, girado 5° a la izquierda o 10° a la derecha). Girado 10° a la izquierda no se cuadra contra la contrahuella y cae. **122 s por peldaño** (la prueba pide ≤ 1 min) |
| Cubo de 25 cm | Plegado cabe (242 × 214 × 125 mm). En reposo de marcha y de pie no cabe (solo aplica en reposo). Falta un emote para plegar/desplegar |
| Sensores | Cámara v1.3 (intrínsecos del datasheet) y HC-SR04 simulados con los mismos topics que en el robot real (`/camera/*`, `/front_distance`); el HC-SR04 ve la contrahuella y no el suelo. Launch de los sensores reales preparado (`robot_sensors.launch.py`) |
| Autonomía (evasión y detección de la contrahuella) | `stairclimber_simple` (escenario fijo): rodea un tubo de Ø 10 cm sin tocarlo, encuentra la contrahuella y sube los 3 primeros peldaños en todos los ensayos completos en simulación. Tarda ≈ 4.5 min en rodear el tubo (la prueba pide ≤ 1 min) |
| Robot real | `robot.launch.py` con el hardware interface del PCA9685 (`lsrc_hardware`) y GUI de calibración de los servos (`servo_calibration.launch.py`), probados en un PC sin servos (`dry_run`). Sin ensayos con el robot montado |

Registro de ensayos: [`docs/ensayos.md`](docs/ensayos.md).

### Subida de la escalera del Lab III y showcase de movimientos

| Subida: `climb_178` × 3 ([vídeo x4](docs/videos/calleja_escalera_lab3_178mm_x4.mp4)) | Showcase: avanzar, retroceder, giros, `lift_feet` y subida ([vídeo x4](docs/videos/calleja_showcase_movimientos_x4.mp4)) |
|---|---|
| ![Subida de 3 peldaños de la escalera del Lab III](docs/gifs/subida_escalera_lab3.gif) | ![Showcase de movimientos](docs/gifs/showcase_movimientos.gif) |

GIFs a x8; los vídeos enlazados van a x4 y con mejor calidad ([`docs/videos/`](docs/videos/README.md)).

### Autonomía: esquivar el obstáculo y subir (prueba 2 + prueba 1)

Gazebo en el centro y, a los lados, los sensores en RViz: la cámara a la izquierda, y el modelo con el cono del
HC-SR04 a la derecha ([vídeo x8](docs/videos/calleja_autonomia_evasion_subida_x8.mp4)). Detalle en
[`stair_climber_manager`](stair_climber_manager/README.md).

![Evasión del tubo y subida de 3 peldaños](docs/gifs/autonomia_evasion_subida.gif)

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
| [`stair_climber_bringup/`](stair_climber_bringup/README.md) | Paquete ROS 2: simulación en Gazebo (mundo con escalera, controladores) | v0.1 |
| [`stair_climber_locomotion/`](stair_climber_locomotion/README.md) | Paquete ROS 2: gateo con `legged_servo_robot_control` (configuración, emotes e IK de la pierna) | v0.1 |
| [`stair_climber_sim_sensors/`](stair_climber_sim_sensors/README.md) | Paquete ROS 2: sensores simulados con los mismos topics que los drivers reales (HC-SR04 → `/front_distance`) | v0.1 |
| [`stair_climber_manager/`](stair_climber_manager/README.md) | Paquete ROS 2: comportamiento de alto nivel (`stairclimber_simple`: esquivar el obstáculo, encontrar la contrahuella y subir) | v0.1 |
| `thirdparty.repos` | Dependencias que se compilan desde el código fuente (`legged_servo_robot_control`) | — |
| `simulacion/` | Simulación inicial en PyBullet (no es un paquete ROS) | Legacy, se sustituirá por Gazebo |
| `docs/` | Registro de contribuciones, ensayos y material del informe | — |
| [`docs/envolvente/`](docs/envolvente/README.md) | Vídeos de la comprobación del cubo de 25 cm y cómo regenerarlos | — |
| [`docs/videos/`](docs/videos/README.md) | Vídeos de la simulación: subida de la escalera y showcase de movimientos (GIFs en `docs/gifs/`) | — |
| `docs/contexto/` | PDF de contexto del proyecto (locomoción y subida con figuras) y su generador | v1.3 |
| [`tareas.pdf`](tareas.pdf) | Hoja de tareas pendientes del grupo (su generador está en `docs/tareas/`) | v1.0 |
| [`stair_climber_sensors/`](stair_climber_sensors/README.md) | Paquete ROS 2: sensores en la Raspberry (HC-SR04 → `/front_distance`, `sensor_msgs/Range`) | v0.1 |

## Instalación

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

### 4. Autonomía: esquivar el obstáculo y subir

```bash
# Terminal 1: escalera del Lab III, robot a 20 cm de la contrahuella, tubo de 10 x 50 cm delante y stairclimber_simple
ros2 launch stair_climber_bringup autonomy_simulation.launch.py

# Terminal 2 (opcional): estado del comportamiento y sensores en RViz
ros2 topic echo /stairclimber_simple/state
rviz2 -d $(ros2 pkg prefix stair_climber_bringup)/share/stair_climber_bringup/rviz/sensors.rviz --ros-args -p use_sim_time:=true
```

- Rodea el tubo por la derecha (`avoid_side:=left` para la izquierda) y sube hasta 3 peldaños.
- Tamaño y posición del tubo: `obstacle_diameter:=` `obstacle_height:=` `obstacle_x:=` `obstacle_y:=`.
- Estados y parámetros en [`stair_climber_manager`](stair_climber_manager/README.md).

### 5. Robot real: calibrar los servos y lanzar

```bash
# En la Raspberry (con pantalla o VNC), con el robot sobre un soporte y las piernas en el aire
ros2 launch stair_climber_bringup servo_calibration.launch.py
# Después, el robot completo: servos (PCA9685) + controladores + gateo + sensores
ros2 launch stair_climber_bringup robot.launch.py
```

La calibración va servo a servo:

1. montar el horn a 90°;
2. comprobar el sentido de giro;
3. ajustar el offset;
4. comprobar el recorrido.

Al final guarda los offsets y los sentidos en `stair_climber_description/config/servos.yaml`. Detalle en el README de
[`stair_climber_bringup`](stair_climber_bringup/README.md#calibración-de-los-servos-robot-real).

### 6. Comprobar el cubo de 25 cm (al cambiar una malla o un límite)

```bash
cd ~/calleja_ws && source install/setup.bash
python3 src/stair_climber/stair_climber_description/tools/envelope/envelope_video.py diagonal envolvente_diagonal.mp4
```

Genera un vídeo con el robot dentro del cubo. Las piezas que se salen aparecen en rojo, junto con lo que
sobresale y el % de fotogramas dentro. Modos y resultados actuales en
[`docs/envolvente/`](docs/envolvente/README.md).

## Cómo contribuir

Lee [CONTRIBUTING.md](CONTRIBUTING.md) antes de tu primer PR: flujo de ramas, documentación
obligatoria en los README, uso de agentes de IA y la CI que se ejecuta en cada PR.

Si usas un agente de IA (Claude Code u otro), el contexto completo del proyecto está en
[CLAUDE.md](CLAUDE.md): objetivos, hardware, estado actual y problemas conocidos del modelo.
