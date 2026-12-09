# stair_climber ("Calleja")

[![CI](https://github.com/JustoDario/stair_climber/actions/workflows/ci.yml/badge.svg)](https://github.com/JustoDario/stair_climber/actions/workflows/ci.yml)

Stair climber robot developed for the Mechatronics course (URJC). Legged robot (no wheels), max
25 × 25 × 25 cm, that crawls with two legs dragging its head (flat bottom), autonomously avoids an obstacle,
detects the first stair riser and climbs it.

## Vídeos (simulación en Gazebo, 2026-12-09: tibia larga + calcetín de TPU)

| Vídeo | Qué muestra |
|---|---|
| [Subida de la escalera del Lab III, x4](docs/videos/calleja_escalera_lab3_178mm_x4.mp4) | `climb_178` × 3: los 3 primeros peldaños (179/178/178 mm), 98 s |
| [Showcase de movimientos, x4](docs/videos/calleja_showcase_movimientos_x4.mp4) | Avanzar, retroceder, girar 90° a cada lado, `lift_feet`, avanzar hasta la escalera y subir 3 peldaños, 129 s |
| [Cubo de 25 cm: plegado](docs/envolvente/calleja_envolvente_plegado.mp4), [erguido](docs/envolvente/calleja_envolvente_erguido.mp4), [diagonal](docs/envolvente/calleja_envolvente_diagonal.mp4) | Render "Vitruvio": el robot dentro del cubo de 25 cm mientras mueve todas las articulaciones; en rojo lo que se sale ([resultados](docs/envolvente/README.md)) |

Condiciones: servos de 5 N·m (sin saturación de par), lastre frontal de 100 g, fricción μ = 1, lazo abierto. Detalle
en [`docs/videos/`](docs/videos/README.md).

## Contenido

| Carpeta | Descripción | Estado |
|---------|-------------|--------|
| [`stair_climber_description/`](stair_climber_description/README.md) | Paquete ROS 2: xacro, meshes, `ros2_control` y visualización en RViz | v0.1 |
| [`stair_climber_bringup/`](stair_climber_bringup/README.md) | Paquete ROS 2: simulación en Gazebo (mundo con escalera, controladores) | v0.1 |
| [`stair_climber_locomotion/`](stair_climber_locomotion/README.md) | Paquete ROS 2: gateo con `legged_servo_robot_control` (configuración, emotes e IK de la pierna) | v0.1 |
| `thirdparty.repos` | Dependencias que se compilan desde el código fuente (`legged_servo_robot_control`) | — |
| `simulacion/` | Simulación inicial en PyBullet (no es un paquete ROS) | Legacy, se sustituirá por Gazebo |
| `docs/` | Registro de contribuciones, ensayos y material del informe | — |
| [`docs/envolvente/`](docs/envolvente/README.md) | Vídeos de la comprobación del cubo de 25 cm y cómo regenerarlos | — |
| [`docs/videos/`](docs/videos/README.md) | Vídeos de la simulación: subida de la escalera y showcase de movimientos | — |
| `docs/contexto/` | PDF de contexto del proyecto (locomoción y subida con figuras) y su generador | v1.3 |
| [`tareas.pdf`](tareas.pdf) | Hoja de tareas pendientes del grupo (su generador está en `docs/tareas/`) | v1.0 |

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
# Terminal 1 (tarda ≈ 30 s). La marcha y la subida están calibradas con estos dos argumentos:
ros2 launch stair_climber_bringup simulation.launch.py servo_effort:=5.0 front_ballast_kg:=0.1
```

- `servo_effort:=5.0`: par de los servos en N·m. Todo lo calibrado se ajustó con 5 N·m, es decir, sin
  saturación de par. El valor por defecto, 0.268 N·m del datasheet del Parallax, no está probado con la marcha
  actual.
- `front_ballast_kg:=0.1`: lastre de 100 g en la pared frontal de la cabeza; la subida lo necesita.
- Por defecto el robot aparece delante de la escalera medida del Lab III, con contrahuellas de 178-179 mm (emote
  `climb_178`). En `y = 2.0` hay una escalera de prueba con contrahuellas de 150 mm (emote `climb_150`).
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

| Tecla | Movimiento (simulación, 2026-12-09, tibia larga) |
|---|---|
| `i` | Avanzar recto (≈ 9 mm/s, 2° de desvío en 16 s) |
| `,` | Retroceder recto (≈ 15 mm/s, < 1° de desvío en 28 s) |
| `j` / `l` | Girar sobre sí mismo a la izquierda / derecha (≈ 3.8°/s) |
| `u` / `o` | Avanzar en arco (gira ≈ 3 veces menos de lo pedido) |
| `k` o soltar | Parar (vuelve al reposo a los 0.6 s sin teclas) |

- La tecla `q`/`z` no cambia la velocidad: el gait usa los parámetros del YAML de locomoción.
- Sin teclado: `ros2 topic pub -r 10 /cmd_vel geometry_msgs/msg/Twist "{linear: {x: 0.05}}"`.

### 3. Probar en vivo la subida de la escalera (emote `climb_178`)

```bash
# Terminal 1: robot a ≈ 16 cm de la escalera del Lab III (178-179 mm), lastre de 100 g
ros2 launch stair_climber_bringup simulation.launch.py x:=0.30 servo_effort:=5.0 front_ballast_kg:=0.1

# Terminal 2: un peldaño por envío (≈ 124 s cada uno); el bucle sube los 3 primeros peldaños
for i in 1 2 3; do
  ros2 action send_goal --feedback /stair_climber/execute_emote lsrc_interfaces/action/ExecuteEmote "{emote_name: climb_178}"
done
```

Para la escalera de prueba de 150 mm: `x:=0.30 y:=2.0` en el launch y `climb_150` en el emote.

- El emote anda solo hasta la contrahuella, se cuadra contra ella y sube. Arranca bien hasta ≈ 250 mm de la
  contrahuella y ≈ 30° torcido, así que también se puede acercar el robot con el teclado y lanzar entonces el
  emote.
- Mientras se ejecuta un emote, el teclado no tiene efecto.
- Fases, resultados y limitaciones: README de [`stair_climber_locomotion`](stair_climber_locomotion/README.md).

### 4. Comprobar el cubo de 25 cm (al cambiar una malla o un límite)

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
