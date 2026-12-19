# stair_climber_manager

Comportamiento de alto nivel de Calleja para la **prueba 2** (esquivar el obstáculo y detectar la contrahuella) seguida
de la **prueba 1** (subir peldaños). Hay dos nodos alternativos:

| Nodo | Sensores | Cuándo usarlo |
|---|---|---|
| [`stairclimber_vision`](#stairclimber_vision-sonar--cámara) | HC-SR04 + ángulos de la cámara ([`stair_climber_vision`](../stair_climber_vision/README.md)) | Por defecto si la cámara funciona: rodea el tubo en ≈ 2 min en vez de ≈ 4.5-5.5 min y sabe por qué lado ir |
| [`stairclimber_simple`](#stairclimber_simple-solo-sonar) | Solo el HC-SR04 | Si la cámara o la visión fallan |

Los dos suponen un **escenario fijo**:

- el robot arranca mirando a la escalera, con los casters a 20 cm de la primera contrahuella;
- delante tiene un obstáculo: un tubo de PVC gris de Ø 11 cm (dato del equipo, 2026-12-16), de 50 cm de alto en la
  simulación (altura estimada).

Usan solo el contrato de sensores del robot, así que los mismos nodos valen en simulación y en el robot real:

- **sensores:** el HC-SR04 (`/front_distance`) y, en `stairclimber_vision`, `/vision/*` (salen de `/camera/image_raw`);
- **movimiento:** el gateo (`/cmd_vel`) y el emote de subida (`climb_178`).

## stairclimber_vision (sonar + cámara)

![stairclimber_vision: rodea el tubo y sube 3 peldaños](../docs/gifs/autonomia_vision.gif)

[Vídeo completo (x8)](../docs/videos/calleja_autonomia_vision_x8.mp4): `autonomy_simulation.launch.py behavior:=vision` con
los valores por defecto (tubo gris de Ø 11 cm centrado, dinámico; escalera beige), grabado el 2026-12-16 con la
versión actual (`straight_after_first_step`). A la izquierda, Gazebo; a la derecha, la imagen de depuración de la
visión (postura morro abajo), los ángulos de las dos posturas, el estado del nodo y el HC-SR04.
Rodea el tubo por la derecha sin tocarlo, manda la primera subida ≈ 130 s después de arrancar y sube los 3 peldaños
(`DONE` ≈ 510 s después de arrancar).

**Subida completa (3 peldaños), de uno en uno, Gazebo 2026-12-16** (pose real de Gazebo, no la del nodo):

| Caso | Con correcciones sobre la huella (antes) | `straight_after_first_step` (por defecto) |
|---|---|---|
| Tubo centrado | 2 de 2 | 3 de 3 (una es la del vídeo) |
| Tubo a +8 cm (`obstacle_y:=0.08`) | Sube el 1.º y cae de la huella | Sube los 3 |
| Tubo a −8 cm | Sube los 3 | Sube los 3 |
| Robot girado +10° (`yaw:=0.1745`) | Sube los 3 | Sube los 3 |

Con `straight_after_first_step` acaba a los 506-515 s de simulación. De estos ensayos, dos centrados (uno, el vídeo) y el de +8 cm ya
llevan la espera antes del emote (`CLIMB_WAIT`); los otros tres no (ver [`docs/ensayos.md`](../docs/ensayos.md)).

### Mejora respecto a `stairclimber_simple`

Mismo escenario, Gazebo, 2026-12-16 (tubo dinámico de 0.5 kg para ver si el robot lo toca). Tiempo = tiempo simulado desde que el
nodo arranca hasta que manda la subida del primer peldaño.

| Caso | `stairclimber_simple` | `stairclimber_vision` |
|---|---|---|
| Tubo centrado | 325 s, holgura 0.245 m | 127 s, holgura 0.305 m; en las 3 ejecuciones completas grabadas, 118-126 s |
| Tubo desplazado 8 cm a la izquierda (`obstacle_y:=0.08`) | **Falla**: el sonar no ve el tubo (ve la contrahuella a 0.23 m), no retrocede, al girar la pierna izquierda empuja el tubo 9.4 cm y se para (`FAILED`) | 120 s, holgura 0.351 m |
| Tubo desplazado 8 cm a la derecha (`obstacle_y:=-0.08`) | Sin probar | 137 s, holgura 0.345 m (elige rodearlo por la izquierda) |
| Robot girado 10° a la izquierda (`yaw:=0.1745`) | 261 s, holgura 0.318 m | 138 s, holgura 0.319 m |

- Holgura = distancia lateral mínima de `base_link` al eje del tubo al pasar a su lado (el robot necesita
  0.185 + 0.05 = 0.235 m con el tubo de 10 cm de estos ensayos; con el de 11 cm, 0.24 m).
- En todos los ensayos de la versión final (4 de 4) el tubo no se movió y el robot subió el primer peldaño.
- **Es ≈ 2-2.5 veces más rápido**, porque no gira 55-110° tras cada tramo para buscar el tubo con el sonar ni barre
  ±20° delante de la contrahuella. Sigue lejos del minuto que pide la prueba: el gateo avanza a ≈ 1 cm/s y el
  recorrido mínimo (retroceder 15 cm, girar 90°, 30 cm al lado, girar 90°, ≈ 40 cm hasta la contrahuella) son ≈ 110 s.
- **Sabe dónde está el tubo**: elige el lado y la distancia del rodeo, y no lo toca aunque no esté centrado.
- Llega a la contrahuella con el rumbo corregido por la cámara (error < 3° en la última medida).

### Uso

```bash
# Simulación completa: Gazebo + escalera del Lab III + tubo + gateo + visión + stairclimber_vision
ros2 launch stair_climber_bringup autonomy_simulation.launch.py behavior:=vision
# Variantes: obstacle_y:=0.08 (tubo desplazado), yaw:=0.17 (robot girado), avoid_side:=right|left|auto

# Solo el comportamiento (+ el nodo de visión), con la simulación ya lanzada (manager:=false)
ros2 launch stair_climber_manager stairclimber_vision.launch.py use_sim_time:=true

# En el robot real: robot.launch.py (servos + HC-SR04 + camera_ros) en marcha y luego
ros2 launch stair_climber_manager stairclimber_vision.launch.py real_robot:=true

# Ver qué hace y qué ve
ros2 topic echo /calleja/behavior_state
ros2 run rqt_image_view rqt_image_view /vision/debug_image
```

`stairclimber_vision.launch.py` lanza el nodo y `stair_vision_node`, que mide cada imagen con las dos posturas (ver
abajo). Argumentos: `use_sim_time`, `avoid_side` (`auto` por defecto), `vision` (`false` si el nodo de visión ya está
lanzado), `real_robot` (`true`: posturas medidas en el robot real, `stair_climber_vision/config/vision_robot_real.yaml`,
y la subida calibrada en el robot real, emote `climb_178_real`, 84.6 s), `climb_emote` (otro emote de subida) y
`nose_up_height` / `nose_up_pitch` (segunda postura; vacíos, la del yaml: en Gazebo, morro arriba).

### El problema de la postura (y por qué hay dos juegos de ángulos)

Los ángulos de `stair_climber_vision` dependen de la altura y la inclinación de la cámara sobre el suelo, que el nodo
toma de dos parámetros fijos (`base.height`, `base.pitch`). En Gazebo, con los mismos ángulos de articulación, el
robot reposa en una de dos posturas: **morro 12.5° abajo** (casters en el suelo) o **11.3° arriba** (casters en el
aire), y no hay IMU para saber en cuál está.

Hechos medidos en Gazebo (2026-12-16, robot colocado con `set_pose`, gateo, parada y mediana de 1.5 s):

- Con la postura equivocada, el ángulo de la escalera sale **15-50° mal**, a veces con el signo cambiado.
- Tras avanzar 1.5-5 s, el robot quedó **morro arriba en 6 de 6** pruebas (el README de la visión dice que tras
  avanzar queda morro abajo). Tras retroceder, unas veces una y otras otra. Un emote corto que hunde y retrasa los pies
  lo dejó morro abajo en 4 de 8: no hay ninguna maniobra fiable para fijar la postura.
- Medida con la postura morro arriba (`alt_posture.height` 0.048, `alt_posture.pitch` −0.197), la escalera sale
  con **< 1.5° de error cuando el robot está morro arriba**, y casi nunca se detecta cuando está morro abajo (y
  viceversa con la postura normal). Se midió con dos nodos de visión; ahora uno solo publica los dos juegos de
  ángulos, con los mismos topics y el mismo resultado, y gasta un 32 % más que con una postura en lugar del doble.

Por eso `stairclimber_vision` usa los dos juegos de ángulos (`/vision/...` y `/vision/nose_up/...`):

- **escalera:** si solo una da un valor válido, esa; si las dos, la más cercana al rumbo estimado (cerca de 0° las dos
  coinciden y lejos de 0° difieren en decenas de grados);
- **tubo:** cada instancia da una posición candidata. Al arrancar se usa la más cercana al eje del robot (la que pide
  más desplazamiento lateral). Tras retroceder se vuelve a medir y solo se acepta una candidata que esté a < 4 cm de
  una de las del principio.

Esto no hace falta si el robot real tiene una sola postura de reposo: entonces basta con poner esa postura en
`base.*`, `alt_posture.enabled: false` en la visión y `stairs_angle_nose_up_topic: ""` aquí.

**Robot real (medido el 2026-12-16, [calibración de la cámara](../stair_climber_bringup/tools/calibracion_camara/README.md)):**
una sola postura: el cuerpo plano en el suelo (tras arrancar, gatear 1-5 s y `lift_feet`); la postura morro arriba no
aparece. `base_link` a 0.034 m (CAD) y la cámara 3.0° hacia abajo (medido). Con `real_robot:=true`, `base.*` y
`alt_posture.*` son esa misma postura, así que las dos instancias dan el mismo ángulo. Falta probar con la escalera
real y entonces quitar la segunda (`alt_posture.enabled: false`, `stairs_angle_nose_up_topic: ""`), que gasta un 32 %
más de CPU.

### Qué hace

No hay odometría: la pose (x hacia la escalera, y a la izquierda, rumbo) se integra a partir de los comandos con las
velocidades medidas en Gazebo, y el ángulo de la escalera reinicia el rumbo. Los ángulos de la visión solo se leen
**parado** (estado `MEASURE`: parar, esperar 1 s y tomar la mediana de 1.5 s).

1. **Mirar** (`MEASURE`): rumbo del tubo (las dos posturas) y distancia del sonar si el tubo está en su cono →
   posición del tubo. Si no hay tubo, va directo a la escalera.
2. **Lado y distancia:** con `avoid_side: auto` rodea el tubo por el lado contrario al que está desplazado (centrado,
   a menos de 4 cm: por la derecha). Desplazamiento = 0.31 m (semiancho 0.185 + margen 0.07 + radio 0.055) menos lo
   que el tubo ya esté apartado hacia el otro lado. Si ya está apartado lo suficiente, no lo rodea.
3. **Retroceder** (`BACKOFF`) hasta tener el tubo a 0.31 m de `base_link` (para girar sin que una pierna lo golpee) y
   volver a mirar.
4. **Girar 90°, desplazarse y volver a encararse** (`TURN_AWAY`, `SIDESTEP`, `FACE_STAIRS`).
5. **Comprobar el rumbo** con la escalera (`MEASURE` + `CORRECT`, hasta 3 correcciones si el error supera 3°). Si la
   cámara ve todavía el tubo donde debería estar, el desplazamiento no bastó: otro desplazamiento lateral. Un rumbo de
   tubo a más de 20° de donde debería estar se ignora (ver "Limitaciones").
6. **Ir a la contrahuella** (`APPROACH`) parando cada 10 cm a comprobar el rumbo, hasta que el sonar lee < 5 cm, y
   mandar `climb_178` (`CLIMB`).
7. **En cada huella** (`ON_TREAD`, con `straight_after_first_step: true`, por defecto): avanzar 6 cm (o hasta tener
   la contrahuella a 12 cm) e ir **recto** a la contrahuella, sin medir ni girar. `climb_178` empuja la cabeza contra la
   contrahuella antes de subir y cuadra el robot solo, así que la única parte con decisiones es la del suelo, antes del
   primer peldaño. Si el sonar no ve ninguna contrahuella delante (a menos de 0.6 m), ha llegado arriba (`DONE`).
   Con `straight_after_first_step: false` (versión anterior) mira la escalera, corrige el rumbo una vez como mucho y,
   si la cámara no la ve (pasa casi siempre sobre la huella), hace el barrido de ±20° con el sonar de
   `stairclimber_simple` (`ALIGN_*`). Girar sobre la huella es lo que hacía caer al robot (ver "Limitaciones").
8. **Antes de cada subida** (`CLIMB_WAIT`): parar el gateo y esperar 1 s. Un emote mandado justo al parar a veces
   terminaba al instante sin moverse. Si aun así `climb_178` termina en menos de 30 s (dura ≈ 122 s), no cuenta el
   peldaño y vuelve a aproximarse (hasta 2 veces).

| Estado | Qué hace | Sale cuando |
|---|---|---|
| `WAIT_START` | Espera a `/front_distance`, al servidor de emotes, `start_delay_s` y a los ángulos de la visión (hasta `vision_wait_s`, 60 s: en la Pi la visión tarda ≈ 10 s en arrancar) | Todo listo (sin visión tras `vision_wait_s` avisa y sigue solo con el sonar) |
| `MEASURE` | Parado: muestrea la visión y el sonar | Muestras tomadas: decide según para qué medía (salida, tubo o rumbo) |
| `BACKOFF` | Retrocede lo calculado | Distancia recorrida |
| `TURN_AWAY` | Gira 90° hacia el lado elegido | Giro completado. Falla si hay algo a ese lado |
| `SIDESTEP` | Avanza el desplazamiento lateral calculado | Distancia recorrida |
| `FACE_STAIRS` | Vuelve a mirar a la escalera | Giro completado |
| `CORRECT` | Gira lo que dice el ángulo de la escalera | Giro completado: vuelve a medir |
| `APPROACH` | Avanza hacia la contrahuella | Eco < 5 cm: `CLIMB`. En el suelo, cada 10 cm: `MEASURE` |
| `ALIGN_START` / `ALIGN_SWEEP` / `ALIGN_RETURN` | Respaldo sin cámara: barrido de ±20° con el sonar | Encarado |
| `CLIMB_WAIT` | Parado 1 s (`settle_wait_s`) antes del emote | Espera cumplida: `CLIMB` |
| `CLIMB` | Emote `climb_178` | Fin del emote: `ON_TREAD`, o `DONE` tras `max_steps`. Si duró < 30 s: `APPROACH` otra vez |
| `ON_TREAD` | Avanza sobre la huella | 6 cm o contrahuella a 12 cm: `APPROACH` recto (o `MEASURE` con `straight_after_first_step: false`) |
| `DONE` / `FAILED` | Robot parado. El motivo se publica en `/calleja/behavior_state` | — |

### Topics y parámetros

| Topic | Tipo | Dirección |
|---|---|---|
| `/front_distance` | `sensor_msgs/Range` | Entrada: HC-SR04 |
| `/vision/stairs/angle`, `/vision/obstacle/angle` | `std_msgs/Float64` | Entrada: `stair_vision_node` (postura morro abajo) |
| `/vision/nose_up/stairs/angle`, `/vision/nose_up/obstacle/angle` | `std_msgs/Float64` | Entrada: `stair_vision_node` (postura morro arriba, `alt_posture.*`) |
| `/cmd_vel` | `geometry_msgs/Twist` | Salida: el gateo |
| `/stair_climber/execute_emote` | `lsrc_interfaces/action/ExecuteEmote` | Cliente: `climb_178` |
| `/calleja/behavior_state` (`~/state` remapeado en el launch) | `std_msgs/String` (transient local) | Salida: `ESTADO: motivo`. Lo muestran los LEDs ([contrato](../docs/estado_robot/README.md)) |

Parámetros en [`config/stairclimber_vision.yaml`](config/stairclimber_vision.yaml), cada uno con su origen. Los que
comparte con `stairclimber_simple` tienen el mismo valor. Los propios:

| Parámetro | Valor | Notas |
|---|---|---|
| `avoid_side` | `auto` | `auto`, `right` o `left` |
| `spin_clearance` | 0.31 m | Distancia del tubo a `base_link` para girar sin tocarlo (la de `stairclimber_simple`) |
| `obstacle_default_distance` | 0.16 m | Distancia al tubo si el sonar no lo ve (en medio de los 20 cm libres) |
| `settle_wait_s`, `sample_s` | 1.0 s, 1.5 s | Espera tras parar y duración de cada medida |
| `heading_tolerance_deg`, `max_corrections` | 3°, 3 | Corrección del rumbo |
| `recheck_distance`, `recheck_min_range` | 0.10 m, 0.20 m | Paradas a comprobar el rumbo (solo en el suelo) |
| `tread_advance`, `tread_stop_distance` | 0.06 m, 0.12 m | Avance sobre la huella tras cada subida |
| `straight_after_first_step` | `true` | Tras el primer peldaño, solo avanzar recto y subir (sin medir ni girar sobre la huella) |
| `min_climb_duration_s` | 30 s | Un `climb_178` más corto no cuenta como peldaño: se repite la aproximación (2 reintentos) |
| `tube_match_deg`, `tube_match_distance` | 20°, 0.04 m | Filtros contra falsos tubos |
| `backward_speed` | 0.0123 m/s | Medida en Gazebo (README de `stair_climber_locomotion`). **Medir en el robot real** |

### Limitaciones y ensayos fallidos

- **Sobre la huella (resuelto en simulación con `straight_after_first_step`).** Tras cada subida la base queda a solo
  ≈ 4 cm del borde de la huella. Las versiones que medían y giraban sobre la huella a veces se deslizaban hacia atrás y
  caían o se atascaban (también `stairclimber_simple`); el 2026-12-16, de una en una, la versión con correcciones subió
  los 3 peldaños en 4 de 5 casos. Yendo recto tras el primer peldaño, 5 de 5 (ver
  [`docs/ensayos.md`](../docs/ensayos.md)).
- **`DONE` falso.** Sin IMU el nodo no sabe si el robot ha caído: si `climb_178` dura lo normal, cuenta el peldaño
  aunque no haya subido. El caso de un emote que termina al instante sí se detecta (`min_climb_duration_s`).
- **Varias simulaciones a la vez** (PC cargado) hacen fallar la subida también con código que funciona: los ensayos se
  hacen de uno en uno.
- **Falsos tubos.** Cuando el nodo de visión no detecta la escalera y ve la contrahuella de frente, a veces toma su
  base por el obstáculo (rumbos de −7° a +17°). Se filtran comparando con la posición conocida del tubo (`tube_match_*`).
  Conviene comentarlo con el autor de `stair_climber_vision`.
- **Sobre la huella** la cámara casi nunca ve la escalera (la siguiente contrahuella está a 8-20 cm): por eso, con
  `straight_after_first_step: false`, se usa el barrido del sonar.
- Correcciones pequeñas del rumbo (3-4°) a veces casi no giran el robot (el gait tarda en arrancar); por eso se repite
  la medida hasta 3 veces.
- **Parar a mitad de una subida** (arreglado el 2026-12-18 en `lsrc_mov_control`, PR #2 de `legged_servo_robot_control`):
  al pararse, el nodo cancela el emote en curso y el robot se queda quieto donde está. Antes, el FTG mandaba la subida
  entera al KT y solo miraba la cancelación al terminar. Probado en Gazebo y en la Pi con `dry_run` (se corta a los
  13 s); sin probar con los servos.
- **Robot real (sin probar):** hay que medir las velocidades de gateo y giro con el gait calibrado
  ([`medir_gateo`](../stair_climber_bringup/tools/medir_gateo/README.md)) y ponerlas en `stairclimber_vision.yaml`:
  con las de Gazebo el rodeo del tubo sale mal. La Pi 3B mueve la visión con las dos posturas con la cámara a 5 fps
  ([recursos de la Pi](../docs/robot_real/recursos_pi/README.md)).



## stairclimber_simple (solo sonar)

![Evasión del tubo y subida de 3 peldaños](../docs/gifs/autonomia_evasion_subida.gif)

[Vídeo completo (x8)](../docs/videos/calleja_autonomia_evasion_subida_x8.mp4).

- **Centro:** Gazebo.
- **Izquierda:** la cámara en RViz.
- **Derecha:** el modelo y el cono del HC-SR04 en RViz (`base_link` fijo).

### Uso

```bash
# Simulación completa: Gazebo + escalera del Lab III + tubo + gateo + stairclimber_simple
ros2 launch stair_climber_bringup autonomy_simulation.launch.py   # behavior:=simple por defecto

# Solo el comportamiento, con la simulación ya lanzada
ros2 launch stair_climber_manager stairclimber_simple.launch.py use_sim_time:=true avoid_side:=right

# En el robot real (con stair_climber_bringup robot.launch.py en marcha; use_sim_time es false por defecto)
ros2 launch stair_climber_manager stairclimber_simple.launch.py

# Ver qué hace
ros2 topic echo /calleja/behavior_state
```

Argumentos de `autonomy_simulation.launch.py`:

| Argumento | Por defecto | Qué hace |
|---|---|---|
| `obstacle_diameter` | `0.11` | Diámetro del tubo, en m (tubo de PVC gris, dato del equipo, 2026-12-16) |
| `obstacle_height` | `0.50` | Altura del tubo, en m (estimado) |
| `obstacle_x` | `0.40` | Posición del tubo: centrado en los 20 cm libres |
| `obstacle_y` | `0.0` | Posición lateral del tubo |
| `obstacle_static` | `true` | Con `false`, el tubo pesa 0.5 kg y se mueve si el robot lo toca (sirve para comprobar la holgura) |
| `behavior` | `simple` | `simple` (`stairclimber_simple`) o `vision` (`stairclimber_vision` + los dos nodos de visión) |
| `avoid_side` | vacío | Lado por el que rodea el tubo: `right`, `left` o (solo `vision`) `auto`. Vacío: el de cada nodo (`right` / `auto`) |
| `manager` | `true` | Con `false` no lanza el comportamiento |
| `gui` | `true` | Ventana de Gazebo |
| `x`, `y`, `yaw` | `0.242`, `0`, `0` | Pose inicial del robot |

### Qué hace

No hay odometría. El rumbo se estima integrando los giros mandados a la velocidad medida (`spin_rate_dps`) y las
distancias a partir de la velocidad de gateo (`forward_speed`). El HC-SR04 corrige las dos estimaciones:

- Al rodear el tubo, después de cada tramo corto el robot **gira hacia el tubo hasta volver a verlo**. La distancia y
  el rumbo de ese eco dicen dónde está el tubo:
  - cuánto lo tiene al lado (para saber si se ha separado lo suficiente);
  - cuánto le queda por delante.
- Cuando mira a la escalera, un **barrido de ±20° delante de la contrahuella** busca el rumbo con la distancia mínima.
  Ese es el rumbo perpendicular a la pared, y corrige el error del rumbo estimado.
- Solo trata un eco como **contrahuella** cuando ya tiene el tubo al lado. Así no confunde el tubo con el peldaño.
  Al buscar el tubo, solo cuenta los ecos a más de 55° del frente (`look_min_yaw_deg`), porque por debajo de ese
  ángulo el cono todavía ve la contrahuella.

| Estado | Qué hace | Sale cuando |
|---|---|---|
| `WAIT_START` | Espera a `/front_distance` y al servidor de emotes, y luego `start_delay_s` | Todo listo |
| `APPROACH_OBSTACLE` | Avanza recto | Eco < `obstacle_detect_distance` (0.30 m) |
| `AVOID_BACKOFF` | Retrocede para poder girar sin que una pierna golpee el tubo (las piernas salen 18.5 cm por cada lado) | Eco ≥ `backoff_distance` (0.22 m) |
| `AVOID_TURN_AWAY` | Gira 90° hacia `avoid_side` | Giro completado. Falla si hay algo a ese lado |
| `AVOID_SIDESTEP` | Avanza lo que falta para separarse del tubo: semiancho + margen + radio = 0.305 m | Distancia recorrida |
| `AVOID_FACE_STAIRS` | Vuelve a mirar a la escalera y corrige el rumbo con el barrido (`ALIGN_*`) | Giro completado |
| `AVOID_FORWARD` | Avanza un tramo (≤ `pass_step`, 8 cm) | Tramo hecho, o contrahuella a < 12 cm |
| `AVOID_LOOK` | Gira hacia el tubo hasta verlo (ecos a ≥ 55° y < 0.8 m) y calcula dónde está | Lo ve, o llega a 110° sin verlo (ya ha pasado) |
| `AVOID_LOOK_BACK` | Vuelve a mirar a la escalera | Si está demasiado cerca del tubo, otro desplazamiento lateral; si el tubo sigue por delante, otro tramo; si ya lo tiene al lado, a por la contrahuella |
| `ALIGN_START` / `ALIGN_SWEEP` / `ALIGN_RETURN` | Barrido de ±20° y vuelta al rumbo perpendicular a la contrahuella | Encarado. Si no hay contrahuella después de subir algún peldaño, `DONE` |
| `APPROACH_STEP` | Avanza hacia la contrahuella | Eco < `climb_trigger_distance` (5 cm) |
| `CLIMB` | Manda el emote `climb_178`. El emote hace la aproximación final, se cuadra contra la pared y sube | Fin del emote: vuelve a `ALIGN_START` para el siguiente peldaño |
| `DONE` / `FAILED` | Robot parado. El motivo se publica en `/calleja/behavior_state` | — |

#### Por qué empieza la subida a 5 cm y no a 2 cm

- El HC-SR04 no mide por debajo de 2 cm (`-inf`). Los casters tocan la contrahuella cuando el sensor lee ≈ 1.8 cm.
- El emote ya hace la aproximación final y se cuadra contra la pared, así que basta con lanzarlo a unos centímetros.

### Topics y parámetros

| Topic | Tipo | Dirección |
|---|---|---|
| `/front_distance` | `sensor_msgs/Range` | Entrada: HC-SR04 real o simulado |
| `/cmd_vel` | `geometry_msgs/Twist` | Salida: el gateo (avanzar 0.05, retroceder −0.05, girar ±0.5) |
| `/stair_climber/execute_emote` | `lsrc_interfaces/action/ExecuteEmote` | Cliente: `climb_178` |
| `/calleja/behavior_state` (`~/state` remapeado en el launch) | `std_msgs/String` (transient local) | Salida: `ESTADO: motivo`. Lo muestran los LEDs ([contrato](../docs/estado_robot/README.md)) |

- Parámetros en `config/stairclimber_simple.yaml`, cada uno con su origen.
- Tiempo: el nodo usa el reloj de ROS, así que en simulación sigue el reloj simulado.
- `forward_speed` (0.0105 m/s) y `spin_rate_dps` (5.0°/s) se midieron en Gazebo, incluido lo que el gait sigue
  moviéndose después de parar. **Hay que medirlos otra vez en el robot real.**

### Resultados en simulación (2026-12-13)

**Hechos verificados en Gazebo:**

| Ensayo | Resultado |
|---|---|
| Tubo de Ø 10 cm a x = 0.40 (centrado en los 20 cm), rodeando por la derecha | 3 ensayos completos: rodea el tubo y sube los 3 primeros peldaños del Lab III en los 3 |
| Mismo ensayo con el tubo dinámico (0.5 kg, `obstacle_static:=false`) | El tubo no se movió: el robot no lo tocó |

- **Holgura:** la distancia mínima de `base_link` al centro del tubo fue 0.18 m (el semiancho de las piernas es
  0.185 y el radio del tubo de ese ensayo 0.05; el del tubo real es 0.055).
- **Rodeo:**
  - termina de rodearlo con un desplazamiento lateral de ≈ 0.33 m;
  - sube el primer peldaño a y ≈ −0.32 m del centro de la escalera (la escalera tiene 1.95 m de ancho).
- **Tiempos:**
  - del primer eco del tubo a la detección de la contrahuella: ≈ 4.5 min (la prueba pide ≤ 1 min; de momento no se
    ha optimizado el tiempo);
  - ≈ 2 min por peldaño (el emote).

**Ensayos fallidos (antes de la versión actual):**

1. Girar 90° sin retroceder: la pierna izquierda golpeó el tubo, que estaba a 5 cm, y el robot pivotó sobre él.
2. Buscar el tubo girando desde el frente:
   - con la velocidad de giro infravalorada (3.8 en vez de 5.0°/s), el robot giraba de más;
   - tomó un eco de la escalera de prueba (a 2.2 m) por el tubo;
   - el barrido de alineación encontró el tubo (a 0.39 m) más cerca que la contrahuella;
   - resultado: lanzó la subida contra el tubo.
3. Sin corregir el rumbo con la contrahuella entre tramos:
   - el error del rumbo estimado se acumulaba, y el tubo aparecía cada vez más cerca;
   - necesitó 3 desplazamientos laterales;
   - llegó a la escalera girado ≈ 20° (aun así subió 2 peldaños).

### Pendiente

- Medir en el robot real `forward_speed`, `spin_rate_dps` y el ángulo máximo de incidencia al que el HC-SR04 ve la
  pared (`look_min_yaw_deg`).
- Bajar el tiempo de la prueba 2 a ≤ 1 min:
  - menos tramos;
  - giros más rápidos;
  - empezar el rodeo sin retroceder si el tubo es más pequeño.
- Confirmar el tamaño del obstáculo. Probar con uno más pequeño y con el tubo desplazado a un lado.
- Botón o señal de inicio y parada (LEDs).

## Dependencias

`rclcpp`, `rclcpp_action`, `geometry_msgs`, `sensor_msgs`, `std_msgs`, `lsrc_interfaces`
(de [`legged_servo_robot_control`](https://github.com/JustoDario/legged_servo_robot_control)).
