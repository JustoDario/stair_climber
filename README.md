# stair_climber ("Calleja")

[![CI](https://github.com/JustoDario/stair_climber/actions/workflows/ci.yml/badge.svg)](https://github.com/JustoDario/stair_climber/actions/workflows/ci.yml)

Stair climber robot developed for the Mechatronics course (URJC). Legged robot (no wheels), max
25 × 25 × 25 cm, that crawls with its head on ball casters, autonomously avoids an obstacle, detects
the first stair riser and climbs it.

## Contenido

| Carpeta | Descripción | Estado |
|---------|-------------|--------|
| [`stair_climber_description/`](stair_climber_description/README.md) | Paquete ROS 2: xacro, meshes, `ros2_control` y visualización en RViz | v0.1 |
| [`stair_climber_bringup/`](stair_climber_bringup/README.md) | Paquete ROS 2: simulación en Gazebo (mundo con escalera, controladores) | v0.1 |
| [`stair_climber_locomotion/`](stair_climber_locomotion/README.md) | Paquete ROS 2: gateo con `legged_servo_robot_control` (configuración, emotes e IK de la pierna) | v0.1 |
| `thirdparty.repos` | Dependencias que se compilan desde el código fuente (`legged_servo_robot_control`) | — |
| `simulacion/` | Simulación inicial en PyBullet (no es un paquete ROS) | Legacy, se sustituirá por Gazebo |
| `docs/` | Registro de contribuciones, ensayos y material del informe | — |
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

# Terminal 1. Simulación completa: Gazebo + escalera del Lab III + robot + controladores + gateo
# (tarda ≈ 30 s; el robot sale a 20 cm de la contrahuella, x:=-0.5 para tener más sitio)
ros2 launch stair_climber_bringup simulation.launch.py

# Terminal 2. Teleoperar el gateo con el teclado (sourcing el workspace antes)
ros2 run teleop_twist_keyboard teleop_twist_keyboard
```

Teclas: `i` avanzar recto, `u` / `o` avanzar en arco a la izquierda / derecha, `j` / `l` girar sobre sí mismo,
`,` retroceder (se desvía), `k` o soltar = parar. Sin teclado:
`ros2 topic pub -r 10 /cmd_vel geometry_msgs/msg/Twist "{linear: {x: 0.1}}"`. Detalle y limitaciones en el
README de [`stair_climber_locomotion`](stair_climber_locomotion/README.md).

Ejemplos para mover las piernas y argumentos de los launch: ver el README de cada paquete.

## Cómo contribuir

Lee [CONTRIBUTING.md](CONTRIBUTING.md) antes de tu primer PR: flujo de ramas, documentación
obligatoria en los README, uso de agentes de IA y la CI que se ejecuta en cada PR.

Si usas un agente de IA (Claude Code u otro), el contexto completo del proyecto está en
[CLAUDE.md](CLAUDE.md): objetivos, hardware, estado actual y problemas conocidos del modelo.
