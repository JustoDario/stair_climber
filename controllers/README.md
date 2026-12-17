# stair_climber_controllers

Controllers de la escalera del **torneo** del equipo: cada integrante desarrolla sus versiones en su carpeta
(`erik/`, `justo/`, `juan/`, `rosi/`) y al final se elige la mejor de cada categoría. **Reglas, contrato, métricas y
calendario: [`TORNEO.md`](TORNEO.md).**

| Carpeta / fichero | |
|---|---|
| `TORNEO.md` | Reglas del torneo (para personas y agentes) |
| `seleccion.txt` | Controller elegido por categoría (`subida`, `autonomia`); solo lo cambia el árbitro |
| `referencia/climb_178/` | Referencia de subida (el emote `climb_178` por peldaño) y plantilla de controller |
| `erik/`, `justo/`, `juan/`, `rosi/` | Controllers de cada uno |
| `torneo/evaluar.py` | Evaluador común (Gazebo sin GUI + verdad de Gazebo → JSON con métricas y puntuación) |
| `torneo/escenarios.yaml` | Escenarios y baterías (`rapida`, `oficial`) |
| `launch/seleccion.launch.py` | Lanza el controller seleccionado: `categoria:=subida|autonomia` |

## Compilar

Por defecto solo se compilan los controllers de `seleccion.txt` (lo que hace la Pi). Para los tuyos:

```bash
colcon build --symlink-install --packages-select stair_climber_controllers --cmake-args -DCONTROLLERS=justo
# o -DCONTROLLERS=justo/empuje_corto, -DCONTROLLERS=all (todos), -DCONTROLLERS=seleccion (volver al defecto)
```

## Evaluar

Con el ordenador libre (una simulación cada vez):

```bash
ros2 run stair_climber_controllers evaluar.py referencia/climb_178 subida                     # batería rapida
ros2 run stair_climber_controllers evaluar.py justo/empuje_corto subida --bateria oficial \
  --salida src/stair_climber/controllers/justo/empuje_corto/resultados/
# Depurar: --escenario resbala --repeticiones 1 --gui
```

Cada intento lanza `stair_climber_bringup simulation.launch.py` (o `autonomy_simulation.launch.py`) con
`locomotion:=false`, su propio `ROS_DOMAIN_ID` y `GZ_PARTITION`, y el launch del controller. Llama a
`/stair_climber/start` y mide con `/world/stairs/pose/info` de Gazebo: peldaños, tiempos, caídas, roll/pitch, contacto
con el tubo, RTF y CPU del controller. Los logs de cada intento quedan en `/tmp/torneo_*`.

## Lanzar el seleccionado

```bash
ros2 launch stair_climber_controllers seleccion.launch.py categoria:=subida use_sim_time:=true
ros2 service call /stair_climber/start std_srvs/srv/Trigger
```

Dependencias: las de `package.xml` (comunes a todos los controllers: no añadir sin acordarlo), `lsrc_mov_control`,
`stair_climber_locomotion`, `stair_climber_bringup` y `python3-yaml` para el evaluador.
