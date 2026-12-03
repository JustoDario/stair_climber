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
| `simulacion/` | Simulación inicial en PyBullet (no es un paquete ROS) | Legacy, se sustituirá por Gazebo |
| `docs/` | Registro de contribuciones, ensayos y material del informe | — |
| `docs/contexto/` | PDF de contexto del proyecto (locomoción y subida con figuras) y su generador | v1.1 |

## Instalación

Requisitos: Ubuntu 24.04, [ROS 2 Jazzy](https://docs.ros.org/en/jazzy/Installation.html) y Gazebo
Harmonic (se instala con `ros-jazzy-ros-gz`).

```bash
mkdir -p ~/calleja_ws/src && cd ~/calleja_ws/src
git clone git@github.com:JustoDario/stair_climber.git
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

# Simulación completa: Gazebo + escalera + robot + controladores
ros2 launch stair_climber_bringup simulation.launch.py
```

Ejemplos para mover las piernas y argumentos de los launch: ver el README de cada paquete.

## Cómo contribuir

Lee [CONTRIBUTING.md](CONTRIBUTING.md) antes de tu primer PR: flujo de ramas, documentación
obligatoria en los README, uso de agentes de IA y la CI que se ejecuta en cada PR.

Si usas un agente de IA (Claude Code u otro), el contexto completo del proyecto está en
[CLAUDE.md](CLAUDE.md): objetivos, hardware, estado actual y problemas conocidos del modelo.
