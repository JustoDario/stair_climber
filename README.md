# stair_climber ("Calleja")

[![CI](https://github.com/JustoDario/stair_climber/actions/workflows/ci.yml/badge.svg)](https://github.com/JustoDario/stair_climber/actions/workflows/ci.yml)

Stair climber robot developed for the Mechatronics course (URJC). Legged robot (no wheels), max
25 × 25 × 25 cm, that autonomously avoids an obstacle, detects the first stair riser and climbs it.

## Contenido

| Carpeta | Descripción | Estado |
|---------|-------------|--------|
| `stair_climber_description/` | URDF exportado desde Blender con Phobos y meshes del robot | En migración a paquete ROS 2 |
| `simulacion/` | Simulación inicial en PyBullet con escalera de 6 peldaños | Legacy, se sustituirá por Gazebo |
| `docs/` | Registro de contribuciones, ensayos y material del informe | — |
| `docs/contexto/` | PDF de contexto del proyecto (locomoción y subida con figuras) y su generador | v1.0 |

## Cómo contribuir

Lee [CONTRIBUTING.md](CONTRIBUTING.md) antes de tu primer PR: flujo de ramas, documentación
obligatoria en los README, uso de agentes de IA y la CI que se ejecuta en cada PR.

Si usas un agente de IA (Claude Code u otro), el contexto completo del proyecto está en
[CLAUDE.md](CLAUDE.md): objetivos, hardware, estado actual y problemas conocidos del modelo.
