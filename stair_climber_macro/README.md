# stair_climber_macro

Grabar una teleoperación del experto (gateo + subida) y reproducirla después, **tramo a tramo y vigilando el robot**:
un «emote grande» que no se manda de golpe. Pensado para la prueba 2: se pone el obstáculo, Justo lleva el robot a
mano hasta la escalera y lo sube, y el día de la demo se reproduce.

| Nodo | Qué hace |
|---|---|
| `macro_teleop` | Teleop de teclado (en un terminal) que manda `/cmd_vel` y la subida, y lo graba como macro |
| `macro_player` | Reproduce una macro: cada tramo con su `cmd_vel` y su duración, y los emotes esperando su resultado |

En el robot real se usan con el lanzador `calleja` (`stair_climber_bringup/robot/`), no con `ros2 run` a mano.

## Contenido

1. [Uso en el robot real](#uso-en-el-robot-real)
2. [Macros guardadas](#macros-guardadas-macros)
3. [Formato de la macro](#formato-de-la-macro)
4. [Sacar una macro de un rosbag](#sacar-una-macro-de-un-rosbag-toolsbag_a_macropy)
5. [Qué vigila `macro_player`](#qué-vigila-macro_player)
6. [Parámetros](#parámetros)
7. [En simulación](#en-simulación)
8. [Ensayos](#ensayos)
9. [Limitaciones](#limitaciones)
10. [Dependencias](#dependencias)

## Uso en el robot real

```bash
calleja start                       # robot normal (gateo + cámara + sonar)
calleja grabar evasion_1            # teleop que graba (y un rosbag macro_evasion_1_HHMM con la cámara en JPEG)
#   i avanzar | , retroceder | j / l girar | k o espacio parar
#   q / z  velocidad ±10 %  |  e subida climb_178_real (confirmar con s)  |  x cancelar el emote en curso
#   f terminar y guardar (Ctrl+C también guarda; si se cae el SSH, se guarda hasta el último tramo)
calleja play                        # lista las macros
calleja play evasion_1              # reproducirla (≈ 10 s en arrancar)
calleja play evasion_1 paso_a_paso:=true   # cada tramo espera a 'calleja play continuar'
calleja play evasion_1 desde:=5     # empezar en el tramo 5 (p. ej. tras parar a mitad)
calleja play pausa | continuar      # pausa en un tramo de gateo (un emote no se pausa)
calleja play stop                   # PARAR: también a mitad de una subida (el robot se queda quieto)
calleja play log -f
```

Para la demo (macros de la tabla de abajo, robot en la marca de salida de `ev1`, mirando al tubo):

```bash
calleja play full_stairs            # esquiva el tubo y sube los 11 peldaños con climb_178_real (≈ 17.5 min)
calleja play full_stairs_rapido     # igual con la subida rápida (≈ 12.3 min, sin probar todavía)
calleja play full_stairs desde:=23  # retomar en la 3.ª subida (subidas en los tramos 15, 19, 23, …, 55)
```

- Las macros se guardan en `stair_climber_macro/macros/<nombre>.yaml` (en la Pi, dentro del repo) y **nunca se
  sobrescriben**: un nombre que ya existe se rechaza. Las buenas se suben al repo (`CODEOWNERS`: las revisa Justo).
- El robot arranca la reproducción donde y como estaba al grabar: **misma posición y orientación de salida**.
  La reproducción es por tiempo, tal cual (decisión de Justo, 2026-12-18): no corrige si el robot va más rápido o más
  lento ese día.
- `calleja stop` también para la macro. Grabar o reproducir excluye a `calleja auto`, `teleop` y `emote`.

## Macros guardadas (`macros/`)

| Macro | Qué hace | Origen |
|---|---|---|
| `ev1` | Esquiva el tubo y sube 2 peldaños del Lab III (19 tramos, 287 s) | Teleop de Justo en la escalera real (rosbag `ev1`, 2026-12-18), convertida con `tools/bag_a_macro.py` |
| `full_stairs` | `ev1` + 9 subidas más: esquiva el tubo y sube los 11 peldaños del tramo 1 (55 tramos, ≈ 17.5 min) | `ev1` repitiendo el bloque entre su 1.ª y su 2.ª subida (pausa 0.66 s, avanzar 3.08 s, pausa, `climb_178_real`); las pausas de ≈ 22 s antes de cada subida (lo que tardaba en arrancar `calleja emote` al grabar) se dejan en 1 s |
| `full_stairs_rapido` | Igual que `full_stairs` con `climb_178_real_rapido` (56.4 s por subida, ≈ 12.3 min) | Subida rápida: README de `stair_climber_locomotion` |
| `evasion_1_casa`, `evasion_2_casa` | Pruebas de `calleja grabar` en casa (3 tramos) | `calleja grabar`, 2026-12-19 |

Las subidas 3-11 de `full_stairs*` no se han grabado: repiten la 2.ª de `ev1`. Se puede empezar en cualquier peldaño con
`desde:=N` (subidas en los tramos 15, 19, 23, …, 55).

## Formato de la macro

```yaml
nombre: evasion_1
grabada: '2026-12-18 18:40:12'
tramos:
  - {tipo: avanzar, duracion_s: 3.10, vx: 0.500, wz: 0.000, sonar_ini: 0.352, sonar_fin: 0.220}
  - {tipo: girar_der, duracion_s: 1.25, vx: 0.000, wz: -1.000, sonar_ini: 0.220, sonar_fin: 0.640}
  - {tipo: pausa, duracion_s: 1.20, vx: 0.000, wz: 0.000, sonar_ini: 0.640, sonar_fin: 0.638}
  - {tipo: emote, nombre: climb_178_real, duracion_s: 85.30, resultado: ok}
```

- `tipo`: `avanzar`, `retroceder`, `girar_izq`, `girar_der`, `pausa` (el `cmd_vel` `vx`, `wz` durante `duracion_s`) o
  `emote`. `sonar_ini`/`sonar_fin` (m) son informativos (para comparar con lo que mide el robot al reproducir).
- Se puede editar a mano: cambiar duraciones o velocidades, borrar tramos o añadir un emote. Un emote que al grabar
  acabó `cancelado` o `fallo` hace que `play` se niegue hasta que se edite.
- El tiempo antes de la primera tecla y la pausa tras el último movimiento no se graban.
- Velocidad por defecto: la de referencia del gait (0.5 m/s, 1.0 rad/s, factor 1 de `speed.*` en
  `stair_climber_locomotion`), la misma que `teleop_twist_keyboard`.

## Sacar una macro de un rosbag (`tools/bag_a_macro.py`)

Para una teleoperación hecha con `calleja teleop` + `calleja emote` y grabada con `calleja bag` (sin `calleja grabar`):

```bash
source /opt/ros/jazzy/setup.bash
python3 stair_climber_macro/tools/bag_a_macro.py ~/Escritorio/calleja_rosbags/ev1 ev1 ev1.yaml
```

- `/cmd_vel`: mensajes seguidos iguales con menos de 0.6 s entre ellos forman un tramo (del primero al último); el
  tiempo entre tramos, una pausa. En `ev1` no había huecos de más de 0.6 s dentro de los tramos (el robot no se paraba).
- Emotes: de `/rosout` del `foot_trajectory_generator` («Playing emote» … «Emote finished»). El `/cmd_vel` recibido
  durante un emote se descarta (el FTG también lo ignora).
- No se sobrescribe un fichero existente.

## Qué vigila `macro_player`

| Situación | Qué hace |
|---|---|
| Al arrancar: sin `/front_distance`, `/joint_states` o servidor de emotes durante `start_wait_s` (60 s) | `FAILED` |
| Gateando: se pierde `/front_distance` (> 0.5 s) o `/joint_states` (> 1 s) | Para el robot y congela el reloj del tramo; si no vuelve en `sensor_wait_s` (5 s), `FAILED` |
| Emote rechazado o que acaba mal | `FAILED` |
| Emote que acaba en menos del 80 % de lo grabado (`min_emote_fraction`) | `FAILED` (no se ha hecho entero) |
| Emote sin terminar tras 1.5 × lo grabado + 20 s | Lo cancela y `FAILED` |
| `parar`, SIGINT (`calleja play stop`, `calleja stop`) | `cmd_vel` 0 y cancela el emote en curso: el robot se queda quieto donde está |

Estado en `/calleja/behavior_state` (lo leen los LEDs): `MACRO: tramo 3/12 ...`, `PAUSED: ...`, `DONE(n): ...`
(n = emotes hechos), `FAILED: ...`, `STOPPED: ...`. Al acabar, el nodo sale solo a los 2 s.

## Parámetros

| Nodo | Parámetro | Por defecto | Qué es |
|---|---|---|---|
| ambos | `file` | (obligatorio) | Ruta del YAML de la macro |
| ambos | `cmd_vel`, `range_topic`, `emote_action` | `/cmd_vel`, `/front_distance`, `/stair_climber/execute_emote` | Interfaces del robot |
| `macro_teleop` | `name` | el nombre del fichero | Nombre de la macro |
| `macro_teleop` | `linear`, `angular` | 0.5 m/s, 1.0 rad/s | Velocidad inicial (q/z la cambian) |
| `macro_teleop` | `climb_emote` | `climb_178_real` | Emote de la tecla e |
| `macro_player` | `start_segment`, `step_mode` | 1, false | `desde:=` y `paso_a_paso:=` de `calleja play` |
| `macro_player` | `sensor_timeout_s`, `joints_timeout_s`, `sensor_wait_s`, `start_wait_s` | 0.5, 1.0, 5, 60 s | Vigilancia (tabla de arriba) |
| `macro_player` | `min_emote_fraction`, `emote_timeout_margin_s` | 0.8, 20 s | Comprobación de los emotes |
| `macro_player` | `command_topic`, `command_file` | `/calleja/macro/command`, vacío | Órdenes `pausa`, `continuar`, `parar` (`calleja` usa el fichero `/run/calleja/play.cmd`: ≈ 0.1 s, frente a ≈ 15 s de `ros2 topic pub` en la Pi) |
| `macro_player` | `state_topic`, `joint_states_topic` | `/calleja/behavior_state`, `/joint_states` | |

## En simulación

```bash
ros2 launch stair_climber_bringup simulation.launch.py
# en un terminal (el teleop necesita teclado):
ros2 run stair_climber_macro macro_teleop --ros-args -p file:=/tmp/prueba.yaml
ros2 run stair_climber_macro macro_player --ros-args -p file:=/tmp/prueba.yaml -p use_sim_time:=true
ros2 topic pub --once /calleja/macro/command std_msgs/msg/String "{data: parar}"
```

## Ensayos

También en [`docs/ensayos.md`](../docs/ensayos.md).

### Gazebo, 2026-12-18 (con la cancelación de emotes de `lsrc_mov_control`)

| Ensayo | Resultado |
|---|---|
| Grabar con el teclado (en un pty): avanzar, girar, parar, `lift_feet`, retroceder, `f` | 6 tramos guardados; las teclas de gateo durante el emote se ignoran; la pausa final no se graba |
| Reproducir esa macro, midiendo `/cmd_vel` | Tramos de 3.1 / 2.05 / 2.0 s frente a 3.05 / 2.05 / 2.05 grabados; pausas + emote 14.8 s frente a 14.6; `DONE(1)` y sale solo |
| Igual con `use_sim_time:=true` | Igual (antes del arreglo, la espera inicial se contaba desde el tiempo 0 y fallaba) |
| `pausa` 3 s a mitad de un retroceso de 4 s y `continuar` | 1.7 + 2.35 = 4.05 s de retroceso, 3.0 s parado |
| `parar` a los 6 s de `climb_178_real` | `STOPPED`; el KT corta la subida a los 6.3 s y el robot se queda quieto |

### En la Pi, `dry_run:=true` (sin I2C ni servos), 2026-12-18 noche

| Ensayo | Resultado |
|---|---|
| `calleja grabar` con teclas (pty): avanzar, girar, parar, `e` + `s` (`climb_178_real` entera), girar, `f` | 6 tramos; subida `ok` en 85.0 s; sonar real (≈ 0.95 m) en cada tramo; rosbag con imágenes de 18 MB |
| `calleja play` de esa macro | `DONE(1)` |
| `calleja play stop` a los 12 s de la subida | `STOPPED`; el KT corta el paso a los 13.2 de 84.6 s y el FTG se queda quieto; la orden tarda 1.2 s |
| `calleja grabar` con la subida cancelada con `x` | Queda `resultado: cancelado` (12.05 s); `macro_player` se niega a reproducirla (probado en el PC) |
| Compilación en la Pi | `stair_climber_macro` 7 min 45 s (`-j1`); `lsrc_mov_control` 22 min (`calleja build -j1`; con `-j2` se quedó sin RAM) |


### Robot real, 2026-12-19 (en casa de Justo, suelo distinto del Lab III)

| Ensayo | Resultado |
|---|---|
| `calleja grabar` × 2 (`evasion_1_casa`, `evasion_2_casa`) | Grabadas, con rosbag con imágenes (40 y 25 MB) |
| `calleja play ev1` (macro sacada del rosbag del Lab III) | `DONE(2)`: 19 tramos con las duraciones grabadas (p. ej. 5.80 s frente a 5.78, 20.90 frente a 20.88) y las 2 subidas acabadas bien; sin pérdidas de sonar ni de `/joint_states`. Justo: «está muy bien». Lo que hizo el robot sobre el suelo de casa no es comparable con el Lab III |
| `dry_run:=true`: `calleja play full_stairs_rapido desde:=51` y `full_stairs desde:=51` | Las dos `DONE(2)`; subida rápida 56.8 s (61.5 s por peldaño con el avance), normal 85 s (89.9 s). Sin servos: no dice si sube |

## Limitaciones

- **Por tiempo, sin realimentación** (decisión de Justo, 2026-12-18): repite los comandos, no los desplazamientos. El
  movimiento depende también del gait y del suelo: una macro grabada en el Lab III se desvía sobre otro suelo, y si se
  recalibra el gait deja de hacer lo mismo. El error se acumula tramo a tramo: misma marca de salida y macros cortas.
- **Subidas repetidas sin grabar:** en `full_stairs*`, si un peldaño queda distinto (robot girado o más lejos de la
  contrahuella), las subidas siguientes no lo corrigen; solo se para si una subida acaba mal o demasiado pronto.
- **Tiempo por peldaño:** con `climb_178_real` son ≈ 90 s por peldaño (la rúbrica pide ≤ 1 min); con
  `climb_178_real_rapido`, ≈ 61 s, sin probar con el robot.
- **Parar a mitad de una subida** necesita `lsrc_mov_control` con la cancelación de emotes (PR #2 de
  `legged_servo_robot_control`, 2026-12-18); sin ella, la subida sigue hasta el final.

## Dependencias

`rclcpp`, `rclcpp_action`, `geometry_msgs`, `sensor_msgs`, `std_msgs`, `lsrc_interfaces` (acción `ExecuteEmote`),
`yaml-cpp`. Tests: `colcon test --packages-select stair_climber_macro` (lectura y escritura de macros).
