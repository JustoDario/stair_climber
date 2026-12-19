# stair_climber_locomotion

Gateo (F0) de Calleja con [legged_servo_robot_control](https://github.com/JustoDario/legged_servo_robot_control)
(`lsrc`): la configuración del robot para el framework, sus emotes y la **IK de la pierna** como plugin.

```
/cmd_vel ──► foot_trajectory_generator ──► kinematic_translator ──► /legs_controller (JointTrajectoryController)
             (lsrc: gait CPG, emotes)       (lsrc + StairClimberLegIK)
```

El paquete se creó con `ros2 run lsrc_mov_control create_robot_package stair_climber --configuration biped`.

## Uso

```bash
# Simulación + controladores + gateo (locomotion:=false para no lanzar el gateo). Los valores por defecto del launch
# (servo_effort 2.40 N m del DS3225, front_ballast_kg 0.1) son con los que se calibró el YAML
ros2 launch stair_climber_bringup simulation.launch.py

# Teleoperación con el teclado (teclas: ver la tabla de abajo)
ros2 run teleop_twist_keyboard teleop_twist_keyboard

# Emote de prueba: levantar los dos pies 30 mm y bajarlos
ros2 action send_goal /stair_climber/execute_emote lsrc_interfaces/action/ExecuteEmote "{emote_name: lift_feet}"

# Subida de un peldaño de la escalera del Lab III (178-179 mm, ver "Subida"): casters a ≈ 14 cm de la contrahuella
ros2 launch stair_climber_bringup simulation.launch.py x:=0.30
ros2 action send_goal --feedback /stair_climber/execute_emote lsrc_interfaces/action/ExecuteEmote "{emote_name: climb_178}"
# Lo mismo en la escalera de prueba de 150 mm (y = 2 m): x:=0.30 y:=2.0 ... y emote climb_150

# En el robot real la lanza stair_climber_bringup robot.launch.py (locomotion:=false para no lanzarla), con gait:=real
# Solo la locomoción (con la simulación o el robot ya en marcha)
ros2 launch stair_climber_locomotion stair_climber_locomotion.launch.py use_sim_time:=true
```

## Velocidad regulable

La velocidad que se pide en `/cmd_vel` cambia la **frecuencia** del gait. Lo hace el FTG de lsrc con `speed.*` de
`config/stair_climber_locomotion.yaml`. La longitud de paso y la postura no cambian, así que los pies siguen apoyando
donde se calibraron.

- A 0.5 m/s (giros: 1 rad/s), el gait va tal cual se calibró (factor 1). Es la velocidad con la que arranca
  `teleop_twist_keyboard`: **`q`/`z` suben o bajan la velocidad un 10 %** (`w`/`x` solo la lineal, `e`/`c` la de giro).
- Límites (estimados, 2026-12-17): factor entre 0.5 y 2.5, nunca más de 2 Hz.
- Cambio gradual: al arrancar empieza a 0.6 como mucho y sube 0.6 por segundo; los cambios de velocidad andando se
  notan en el paso siguiente.
- Freno de seguridad: el KT estira cualquier paso que haría girar un servo a más del 90 % de su velocidad del URDF
  (DS3225 a 5 V: 6.54 rad/s) y avisa con `Step slowed down`.

Ensayo en Gazebo (2026-12-17, gait de simulación, avanzar, medido en los 12 s finales de 22 s):

| `linear.x` (m/s) | Factor | Frecuencia | Avance | Rumbo |
|---|---|---|---|---|
| 0.25 | 0.5 | 0.35 Hz | 7.1 mm/s | −0.5° |
| 0.5 | 1.0 | 0.7 Hz | 11.6 mm/s | +0.9° |
| 1.0 | 2.0 | 1.4 Hz | 18.7 mm/s | +4.6° |
| 1.25 | 2.5 | 1.75 Hz | 19.0 mm/s | +9.2° |

En Gazebo, más allá de 1.4 Hz casi no se gana velocidad y el robot gira más. En el robot real hay que medirlo.

## Calibrar el gait en el robot real (gait tuner)

El gait de `config/stair_climber_locomotion.yaml` se ajustó en Gazebo. En el suelo del laboratorio los pies
resbalan y el gateo es lento. El **gait tuner** (de lsrc, basado en el `cpg_params_tester` de COCO) mantiene el robot
haciendo un movimiento mientras cambias su gait desde una GUI en el portátil. Cada cambio se aplica en el paso
siguiente, así que se ve en el suelo real. Al guardar, el gait va a `config/stair_climber_gait_real.yaml`, que solo carga
el robot real (`robot.launch.py`, `gait:=real`). La simulación sigue con el gait del YAML principal.

```bash
# 1. En la Pi (ssh root@calleja): robot en modo calibración. gait_tuner + KT en vez de la locomoción, sin sensores
calleja tune
# 2. En el portátil (repo compilado, con lsrc_gait_tuner_gui): la GUI
ros2 launch stair_climber_locomotion gait_tuner_gui.launch.py robot_ip:=<IP de Tailscale de la Pi>
# 3. Calibra (ver abajo), pulsa Guardar, y vuelve al robot normal con el gait nuevo
calleja stop && calleja start
```

![GUI del gait tuner](doc/gait_tuner_gui.png)

- **Movimiento:** los botones `1`-`4` (Avanzar, Retroceder, Girar izq., Girar der.) lo arrancan y el robot lo repite
  sin parar. **Espacio** lo para. Si la GUI se cierra o se corta la red, el robot se para solo en 1 s.
- **Parámetros** del movimiento en pantalla (teclas o `−`/`+`, Mayúsculas = x5):
  - duty factor, frecuencia, longitud y altura de paso, apertura en el swing;
  - postura: pies delante/detrás (x), abiertos (|y|) y altura (z). Bajar z carga más los pies, que empujan más y
    resbalan menos;
  - escala de paso por pierna, para corregir el rumbo.
- El robot rechaza los valores fuera de rango (en rojo). Ejemplo: frecuencia por encima de 2 Hz.
- **Guardar (Ctrl+S):** la Pi escribe `config/stair_climber_gait_real.yaml` en su repo y la GUI escribe el mismo fichero
  en el repo del portátil, listo para hacer commit.
- **Avisos del robot:** pies que la IK no alcanza, pasos frenados por la velocidad de los servos...
- Sin GUI: `ros2 topic pub -r 5 /stair_climber/gait_tuner/command std_msgs/msg/String "{data: forward}"` y
  `ros2 param set /stair_climber/gait_tuner movement.forward.frequency_hz 1.0` (ver el README de lsrc_mov_control).

La GUI necesita ver la Pi por DDS. El launch pone, solo para la GUI, `ROS_DOMAIN_ID=42`, descubrimiento por subred y
`ROS_STATIC_PEERS=<robot_ip>`. La Pi tiene que conocer la IP del portátil (`CALLEJA_PEERS` en `/etc/calleja.env`).

Probado en Gazebo (2026-12-17): el robot anda con el tuner como con el FTG (+152 mm en 16 s). Los cambios se aplican
andando (0.7 → 1.4 Hz: de 12.4 a 14.2 mm/s), los valores fuera de rango se rechazan y se guardan en el robot. La GUI se
probó con teclas en una pantalla virtual. Al matar la GUI andando, el robot se para en 1 s. Falta probarlo en el robot
real.

## Calibrar la subida en el robot real (climb tuner)

En el robot real `climb_178` no sube ni el primer peldaño (2026-12-17). La fase 1 (aproximación) se hace larga, y en
la fase 2 la cabeza se separa de la pared y el robot cae hacia atrás. Además, al recoger las piernas la tibia no se
pliega tanto como en simulación y empuja contra la contrahuella. El **climb tuner** parte la subida en fases. Cada fase
tiene unos pocos parámetros físicos y empieza en la postura en la que acaba la anterior. Así se puede ajustar una fase,
repetirla hasta que salga y pasar a la siguiente. Con los valores por defecto, la subida es **exactamente `climb_178`**
(lo comprueba el test `test_climb_recipe`, punto a punto).

```bash
# 1. En la Pi (ssh root@calleja): robot en modo calibración de la subida. climb_tuner + KT en vez de la locomoción
calleja climb
# 2. En el portátil (repo compilado, con stair_climber_climb_tuner_gui): GUI (rviz:=true añade el gemelo en RViz,
#    pero en el robot real carga la Pi: mejor sin él)
ros2 launch stair_climber_climb_tuner_gui climb_tuner_gui.launch.py robot_ip:=<IP de Tailscale de la Pi>
# 3. Ajusta fase a fase (README de stair_climber_climb_tuner_gui), pulsa Guardar y vuelve al robot normal
calleja stop && calleja start && calleja emote climb_178_real
```

Fases y parámetros (mm respecto al eje de la coxa, como los emotes; apertura = dy sobre la cadera cerrada; las dos
piernas hacen lo mismo):

| Fase | Qué hace | Parámetros |
|---|---|---|
| 1. Aproximación | Ciclos de marcha hasta la contrahuella; los últimos cuadran la cabeza contra ella | `ciclos` (16), posiciones del ciclo, tiempos (`t_empuje` = velocidad del empuje) |
| 2a. Adelantar los pies | Cada pie sube, se adelanta con la cadera abierta y apoya | `x` (12), `apertura` (80), `z_aire`, `z_apoyo`, tiempos |
| 2b. Empujar cerrando la cadera | Los pies empujan hacia abajo mientras la cadera se cierra | `x` (−50), listas `aperturas`, `z`, `tiempos` (un punto por elemento) |
| 2c. Empuje a fondo | Las piernas se estiran: la cabeza sube por encima de la huella | `z_fondo` (−239), **`deriva_x`** (0; negativo = los pies van hacia atrás y empujan el cuerpo hacia delante, contra la pared), `duracion` (7.31) |
| 3. Avanzar y bajar la cabeza | Pies hacia atrás (el cuerpo avanza) y la cabeza baja plana sobre la huella | `x_avance`, `z_avance`, `s_por_mm`, `x_bajo`, `z_bajo`, `t_bajar`, `t_espera` |
| 4. Re-pisar y empujar | Cada pie se adelanta; luego los dos empujan hacia atrás | **`empujes`** (3), **`s_por_mm`** (0.08 s/mm = velocidad del empuje), `x_repisar`, `x_empuje`, `x_fin`, cotas z, tiempos |
| 5. Recoger las piernas | El cuerpo baja; cada pierna pasa por encima de la arista y apoya arriba | `z_cuerpo`, `apertura_subir`, `z_aire`, `x_colocar`, `apertura_colocar`, `z_apoyo`, tiempos |
| 6. Ciclos finales | Marcha sobre la huella y vuelta al standby | como la fase 1 (`ciclos` = 4) |

Además, `comun.*` (standby, y de referencia de los pies y `dt`) y `editados.<fase>` (keyframes cambiados a mano en la GUI,
en grupos de 8: índice, t, x/apertura/z izquierda y derecha).

- **Cómo se mueve el robot:** el climb tuner sustituye al FTG (como el gait tuner): el KT le pide pasos de ≤ 1 s, así
  que PARAR actúa en menos de 1 s y el watchdog del KT no corta las fases largas. El KT hace la IK, recorta a los
  límites del URDF y frena los tramos que pasarían de la velocidad de los servos.
- **Antes de mover:** cada punto de la fase se comprueba con la IK y con los límites de `/robot_description` (los del
  `servo_ranges.yaml` calibrado). Si un punto no se alcanza o se sale de un límite, la fase no se ejecuta y el mensaje
  dice cuál y cuándo. Una fase solo se ejecuta si los pies están en su postura de inicio (±2 mm); si no, «Ir al inicio»
  los lleva despacio (20 mm/s, coseno).
- **Velocidad global:** `velocidad` (0.2-1.0) estira los tiempos de todas las fases solo al ejecutar; la receta
  guardada no cambia.
- **Guardar:** la Pi escribe `config/climb_178_real.yaml` (la receta: se carga al arrancar `calleja climb` y se sigue
  ajustando) y el emote **`climb_178_real`** al final de `config/stair_climber_emotes.yaml` (bloque marcado con
  `# [climb_tuner]`; los demás emotes no se tocan). La GUI escribe los mismos ficheros en el repo del portátil. La
  simulación no cambia: `climb_178` sigue igual.
- **Notas de los intentos:** «Salió bien»/«Falló» + texto se añaden en la Pi a `config/climb_178_real_intentos.yaml`
  con los parámetros de la última fase hecha. Pasarlos a [`docs/ensayos.md`](../docs/ensayos.md) al acabar.
- Sin GUI: `ros2 topic pub --once /stair_climber/climb_tuner/command std_msgs/msg/String "{data: 'ejecutar 0'}"`
  (`ir_inicio K`, `ejecutar K`, `ejecutar_desde K [pausa]`, `continuar`, `parar`) y
  `ros2 param set /stair_climber/climb_tuner fase.empuje_fondo.deriva_x -20.0`.
- En Gazebo: `ros2 launch stair_climber_locomotion climb_tuner.launch.py recipe:=sim use_sim_time:=true` con
  `simulation.launch.py locomotion:=false`, y la GUI con `domain_id:=<el de la simulación> recipe:=sim`.

Probado en Gazebo (2026-12-17): las 8 fases ejecutadas una a una suben el primer peldaño (base de z 0.048 a 0.22 m). Una
fase lanzada sin estar en su inicio se rechaza, y el emote guardado es idéntico a `climb_178` (1222 puntos). La GUI se
probó en una pantalla virtual: lee los parámetros del robot, los cambia (también `deriva_x` y un keyframe, simétrico),
ejecuta fases y muestra el margen a los límites. Falta probarlo en el robot real.

### Subida rápida `climb_178_real_rapido` (2026-12-19, sin probar con el robot)

Copia de `climb_178_real` con los tiempos divididos entre 1.5 (84.6 → 56.4 s, para acercarse al ≤ 1 min por peldaño):
mismas posiciones de los pies, sin calibrar aparte. La genera `tools/acelerar_emote.py` en su propio bloque del YAML
de emotes (`# [acelerar_emote] ...`), así que `climb_178_real` no cambia y el climb tuner no la borra al guardar. Si se
recalibra `climb_178_real`, hay que volver a generarla:

```bash
python3 stair_climber_locomotion/tools/acelerar_emote.py stair_climber_locomotion/config/stair_climber_emotes.yaml \
  climb_178_real climb_178_real_rapido 1.5
```

[H] Más rápido puede resbalar o caer hacia atrás: la subida se calibró casi en estático (empujes de 2 s, esperas de 1 s).
El KT frena los pasos que pasen del 90 % de la velocidad del servo, así que puede durar algo más de 56.4 s.

## Calibraciones del robot real protegidas

La subida del robot real quedó calibrada en la escalera del Lab III el **2026-12-18** (Justo: sube la escalera con
`climb_178_real`). Estas calibraciones **no se pisan sin querer**:

| Calibración | Fichero |
|---|---|
| Receta de la subida | `config/climb_178_real.yaml` |
| Emote de la subida | `climb_178_real` en `config/stair_climber_emotes.yaml` (los demás emotes no cuentan) |
| Gait del robot real | `config/stair_climber_gait_real.yaml` (recalibrado con los pesos el 2026-12-18) |
| Servos | `stair_climber_description/config/servos.yaml` y `servo_ranges.yaml` |

- **La CI falla** si alguna cambia y no coincide con su huella en `config/calibracion_protegida.yaml` (SHA-256 del
  contenido; los comentarios, como la fecha de guardado, no cuentan). Lo comprueba
  [`tools/calibracion_protegida.py`](tools/calibracion_protegida.py). En la Pi, `calleja status` avisa si una no coincide.
- **CODEOWNERS:** los cambios en esos ficheros piden la revisión de Justo.
- **Versión buena marcada con un tag:** `calibracion-real-2026-12-18`. Para recuperar un fichero:
  `git checkout calibracion-real-2026-12-18 -- stair_climber_locomotion/config/climb_178_real.yaml`.

**Recalibrar** (p. ej. el gait con los pesos) es lo normal y no está bloqueado: el tuner guarda como siempre; tras probarlo
en el robot, en el mismo commit:

```bash
python3 stair_climber_locomotion/tools/calibracion_protegida.py --actualizar "gait real recalibrado con los pesos"
```

Agentes de IA: no toquéis estos ficheros ni actualicéis las huellas sin que Justo lo pida.

## Topics e interfaces

Los nodos van en el namespace `/stair_climber` (argumento `robot_name`).

| Interfaz | Tipo |
|---|---|
| `/cmd_vel` (sub) | `geometry_msgs/Twist`: avanzar, retroceder, avanzar en arco y girar sobre sí mismo. Otros movimientos se ignoran. |
| `/stair_climber/execute_emote` (action) | `lsrc_interfaces/ExecuteEmote` |
| `/stair_climber/shutdown` (srv) | `std_srvs/Trigger`: vuelve al standby y deja de mover |
| `/stair_climber/gait_tuner/command`, `/state`, `/save` | Solo en modo calibración (gait tuner, ver arriba) |
| `/stair_climber/climb_tuner/command`, `/state`, `/nota`, `/guardar` | Solo en modo calibración de la subida (climb tuner, ver arriba) |
| `/legs_controller/follow_joint_trajectory` (action client) | Trayectorias de los 6 joints |
| `/robot_description` (sub) | Límites de los joints (del URDF) |

## Archivos

| Archivo | Contenido |
|---|---|
| `config/stair_climber_locomotion.yaml` | Patas, joints, origen de cada pata (eje de la cadera), postura de standby, parámetros de la IK y del gait (simulación), velocidad (`speed.*`) y gait tuner (`tuner.*`) |
| `config/stair_climber_gait_real.yaml` | Gait del robot real: se carga encima del anterior en `robot.launch.py`. Lo escribe el gait tuner al guardar. Calibrado con los pesos el 2026-12-18; protegido (ver arriba) |
| `launch/stair_climber_locomotion.launch.py` | FTG + KT (`gait:=sim` por defecto, `gait:=real` en el robot real) |
| `launch/gait_tuner.launch.py` | gait_tuner + KT, para calibrar (`calleja tune`; `gait:=sim use_sim_time:=true` para probarlo en Gazebo) |
| `launch/gait_tuner_gui.launch.py` | GUI del gait tuner en el portátil (`robot_ip:=`) |
| `launch/climb_tuner.launch.py` | climb_tuner + KT, para calibrar la subida (`calleja climb`; `recipe:=sim use_sim_time:=true` en Gazebo) |
| `config/climb_178_real.yaml` | Receta de la subida del robot real (la escribe el climb tuner al guardar; si no existe, se parte de `climb_178`). Calibrada el 2026-12-18; protegida |
| `config/calibracion_protegida.yaml`, `tools/calibracion_protegida.py` | Huellas de las calibraciones del robot real y su comprobación (CI) |
| `src/climb_recipe.cpp`, `include/.../climb_recipe.hpp` | La subida partida en fases con sus parámetros (librería `climb_recipe`, también la usa la GUI) |
| `src/climb_tuner.cpp` | Nodo `climb_tuner` |
| `test/test_climb_recipe.cpp` | La receta por defecto reproduce `climb_178` punto a punto; escritura de la receta y del emote |
| `config/stair_climber_emotes.yaml` | Emotes (trayectorias de los pies). Aquí irá la subida F1-F6 |
| `src/stair_climber_leg_ik.cpp` | IK analítica de la pierna (cadera + fémur + tibia) |

## IK de la pierna

- **Cadera:** gira el plano de la pierna alrededor del eje x hasta que el pie queda en ese plano (a
  `lateral_offset_mm` del eje de la cadera, con el pie por debajo).
- **Fémur y tibia:** cadena plana de 2 eslabones desde el eje del fémur (`femur_pivot_mm`) hasta la punta de
  la tibia. Se elige la solución con la rodilla hacia arriba (`knee_sign`).
- Devuelve los ángulos con la convención del URDF (ángulo del servo en [0, π]; π/2 = pierna en el plano
  sagital). El KT los recorta a los límites del URDF.
- Los parámetros (`ik.left.*`, `ik.right.*`) se midieron sobre el URDF con cinemática directa (2026-12-07; la
  tibia, otra vez el 2026-12-09 para la tibia larga con el calcetín normal: `tibia_length_mm` 115.1 → 154.5,
  `lateral_offset_mm` 37.6 → 36.2, `tibia_zero_rad` +0.014 rad). El "pie" es el vértice de la malla del calcetín
  más alejado del eje de la tibia. Izquierda y derecha difieren un poco
  por el CAD. **Comprobación [verificado]:** en 4000 posturas aleatorias dentro de los límites,
  FK(IK(p)) = p con un error máximo de 0.003 mm. En Gazebo, el standby da la postura de gateo con un error
  < 1e-4 rad.
- **Si cambia la malla de la tibia, el calcetín (`foot:=large`) o el CAD, hay que volver a medir estos parámetros.**
  Con el calcetín grande saldrían `tibia_length_mm` 164.5 / 164.3, `lateral_offset_mm` 36.1 / −36.9 y
  `tibia_zero_rad` 0.71589 / −2.42775 (izq. / der.), pero ni la marcha ni la subida se han probado con él.
- **Zona muerta:** con fémur de 116 mm y tibia de 154.5 mm, el pie no llega a menos de ≈ 38 mm del eje del fémur
  (p. ej. x = −52 con la coxa cerrada y el pie a la altura del suelo, la antigua postura plegada de gateo).

## Gait de gateo (estimado: ajustado en simulación el 2026-12-08)

Desde el 2026-12-07 el robot **no lleva casters bajo la cabeza** (los de la cabeza nueva, del 2026-12-13, van en la
cara frontal y no tocan el suelo): la placa inferior de la cabeza apoya en el suelo (z = −41.9 mm
respecto al eje de la cadera). Lleva además un **lastre frontal de 100 g** (`front_ballast_kg:=0.1`), que la
subida necesita (ver "Subida"). Las pruebas de esta sección se hicieron así y con `servo_effort:=5.0`.

- Las dos piernas empujan a la vez (`gait_phases: [0, 0]`), con **trayectorias simétricas**: no hay trim por
  pierna (`leg_step_scale`). Un trim ajustado en simulación compensa el reparto de masas del modelo, que no será
  el del robot real.
- **Principio:** el stance solo usa la parte de la zancada que queda por delante del centro de masas, con el pie
  de x = +15 a x = −10 mm respecto al eje de la cadera. Así los pies cargan el peso (la cabeza casi se levanta) y
  empujan sin resbalar.
  - Con zancadas largas (pie hasta x = −95), al final del stance la cabeza carga casi todo el peso y su fricción
    frena. El avance depende entonces del deslizamiento, y cualquier asimetría del modelo se convierte en giro.
  - Para poner el pie en x = +15 el fémur necesita la coxa abierta: los pies van 80 mm más hacia fuera
    (y = ±117.6 mm).
- **Standby = postura de marcha** (`leg.<name>.standby_mm`: x = 2.5, coxa abierta, z = −45.4; era −42.5 hasta la
  cabeza nueva, cuya base queda 2.9 mm más abajo respecto a las caderas). Con un standby
  distinto al de la marcha, el primer paso arrastra los pies por el suelo y el robot gira ≈ 12° al arrancar.
- **Resultados en Gazebo** (`cmd_vel` vx = 0.05 m/s, suelo μ = 1, lastre 100 g, mismas trayectorias en las dos
  piernas):

| Stance (x del pie) | Parámetros (forward) | Avance | Giro |
|---|---|---|---|
| +5 → −95 mm (coxa abierta todo el ciclo) | duty 0.75, 0.6 Hz, paso 100, altura 35 | +146 mm/12 s | +50° |
| +5 → −95 mm, la coxa se abre solo en el swing (`step_out_mm: 80`) | ídem | +143 mm/12 s | +88° (sin lastre) |
| Gait anterior: −22 → −82 mm (coxa cerrada) | duty 0.9, 0.8 Hz, paso 60, altura 12 | +25 mm/12 s | +16° |
| **+15 → −10 mm (elegido), standby = postura de marcha** | duty 0.4, 0.7 Hz, paso 25, altura 27 | **+161 mm/16 s** | **+1.1°** (lateral 0.2 mm) |
| ídem, standby con la coxa cerrada | ídem | +84 mm/12 s | −11° (todo en el primer paso) |
| +15 → −10 mm con ciclos de emote (sin `cmd_vel`) | 2 s por ciclo | ≈ 23 mm por ciclo | +2.2° en 8 ciclos |

### Retroceder y girar sobre sí mismo (2026-12-08, con la tapa inferior de la cabeza)

Mismo principio que al avanzar: stance corto alrededor del standby (por delante del centro de masas) y swing de
27 mm. Los parámetros anteriores (duty 0.75, 0.8 Hz, paso 40, altura 20) eran los de la postura de gateo antigua.

| Movimiento (`cmd_vel`) | Parámetros | Resultado |
|---|---|---|
| Avanzar (vx = 0.05), con tapa | duty 0.4, 0.7 Hz, paso 25, altura 27 | +323 mm/30 s, −2.0°, lateral 3.6 mm |
| Retroceder (vx = −0.05), parámetros anteriores | duty 0.75, 0.8 Hz, paso 40, altura 20 | −189 mm/16 s, +6.4°, lateral 10.6 mm |
| Retroceder, variantes probadas | duty 0.4-0.75, paso 25-35, altura 27 | −142 a −212 mm/16 s, giro ≤ 0.7°, lateral ≤ 2.3 mm |
| Retroceder, paso 45 | duty 0.5, 0.7 Hz, paso 45, altura 27 | −568 mm/30 s, pero +3.3° y 17 mm de lateral |
| **Retroceder (elegido)** | duty 0.4, 0.7 Hz, paso 35, altura 27 | **−449 mm/30 s, +0.4° a +0.9°, lateral 4-4.5 mm** |
| Girar a la izquierda (wz = 0.5), parámetros anteriores | duty 0.75, 0.8 Hz, paso 40, altura 20 | +54° en 16 s |
| **Girar (elegido)**, izquierda / derecha | duty 0.5, 0.7 Hz, paso 35, altura 27 | **+80 a +87° / −79° en 20 s** |

- **Giros:** el robot gira siempre alrededor del mismo punto, unos 20 mm por delante de `base_link` (≈ 18 mm por
  detrás de la cara frontal). Por eso `base_link` se desplaza 15-25 mm en un giro de 90°: es un giro sobre sí
  mismo, no deriva.
- **Avanzar en curva** (vx y wz a la vez, arco `v + ω × r` del framework): gira ≈ 3 veces menos de lo pedido.
  Con wz/vx = 3 m⁻¹ (radio pedido de 333 mm) sale un radio de ≈ 1 m (+10.6° en 186 mm; −11.2° en 192 mm a la
  derecha). Corregirlo necesita un cambio en el framework (ganancia del arco), no en estos parámetros.

- **Pendiente:**
  - probar la sensibilidad a un centro de masas distinto (sin lastre o con el lastre desplazado).

### Con la tibia larga y el calcetín normal (2026-12-09)

Con los mismos parámetros del gait y el mismo standby (solo cambia la IK), en Gazebo, en suelo plano:

| Movimiento | Resultado | Con la tibia antigua |
|---|---|---|
| Avanzar (vx = 0.05), 16 s | +138 mm, yaw 1.9° | +161 mm, 1.1° |
| Retroceder (vx = −0.05), 28 s | −416 mm, yaw 0.9° | −449 mm/30 s, 0.4° |
| Girar sobre sí mismo (wz = ±0.5), 20 s | +77° / −75° (≈ 3.8°/s) | 4-4.5°/s |
| Avanzar en arco (vx = 0.05, wz = 0.15), 20 s | +166 mm, yaw 12° | Gira ≈ 3 veces menos de lo pedido |

### Con la cabeza nueva y los servos DS3225 (2026-12-13)

Cabeza nueva (casters frontales que no tocan el suelo, cámara, HC-SR04), DS3225 a 2.40 N·m, 848 g + 100 g de lastre.
Solo cambia el standby (z = −45.4, la base de la cabeza queda 2.9 mm más abajo); los parámetros del gait son los mismos.
En Gazebo, en suelo plano:

| Movimiento | Resultado | Con la cabeza anterior y 5 N·m |
|---|---|---|
| Avanzar (vx = 0.05), 20 s | +184 mm, yaw 0.7°, lateral 4.7 mm | +138 mm/16 s, 1.9° |
| Retroceder (vx = −0.05), 18 s | −222 mm, yaw 0.0° | −416 mm/28 s, 0.9° |
| Girar sobre sí mismo (wz = ±0.5), 16 s | +62° / −60° (≈ 3.8°/s) | ≈ 3.8°/s |

Al avanzar, la cabeza cabecea hasta 12° morro arriba en cada empuje (las piernas pesan más que antes) y vuelve a
apoyar plana.

## Subida (emotes `climb_178` y `climb_150`, estimado: calibrado en simulación el 2026-12-13)

Con la cabeza nueva, los DS3225 a 2.40 N·m y el lastre de 100 g, el robot sube los 3 primeros peldaños de la
**escalera medida del Lab III** (179/178/178 mm) con `climb_178` × 3, y la escalera de prueba de 150 mm con
`climb_150` × 3. Cambios respecto a la versión del 2026-12-09 (las fases son las mismas, ver
`config/stair_climber_emotes.yaml`):

- **Los casters ruedan por la contrahuella.** Ya no es la cara de la cabeza la que desliza con fricción por la pared.
  La pared solo empuja en horizontal y no sujeta la cabeza, así que el centro de masas tiene que quedar más por
  delante de los pies. Con la elevación de antes (pies en x = −18) el robot cae hacia atrás; con **x = −35 también**.
  Con **x = −50** sube.
- **Avance más largo sobre la huella** antes de re-apoyar las piernas (`x_adv` −75 → −90, `x_low` −100 → −115). Con el
  avance de antes la base solo pasaba 9 mm de la arista. Al levantar el primer pie, el robot cabeceaba hacia atrás y
  volcaba en 2 de 5 pruebas.
- **Todas las cotas 2.9 mm más hondas** (la base de la cabeza queda más abajo respecto a las caderas), sin pasar del
  alcance de la pierna.
- **`climb_150`:** el empuje se queda 28 mm por encima del máximo alcance. Si llega al máximo, la cabeza sube 45 mm
  por encima de la huella, con 17° morro abajo, y su frontal se apoya antes de avanzar: se cae hacia atrás al
  re-apoyar. Con 20 mm también cae; con 28 y 34 mm sube.

```bash
# Escalera del Lab III (3 primeros peldaños): casters a ≈ 14 cm de la contrahuella
ros2 launch stair_climber_bringup simulation.launch.py x:=0.30
for i in 1 2 3; do
  ros2 action send_goal --feedback /stair_climber/execute_emote lsrc_interfaces/action/ExecuteEmote "{emote_name: climb_178}"
done
```

Vídeos: [subida de 3 peldaños](../docs/videos/calleja_escalera_lab3_178mm_x4.mp4) y
[showcase de movimientos](../docs/videos/calleja_showcase_movimientos_x4.mp4) (x4, ver [`docs/videos/`](../docs/videos/README.md)).

Resultados (2.40 N·m, lastre de 100 g, μ = 1; giro inicial positivo = robot girado a la izquierda):

| Prueba | Resultado |
|---|---|
| Elevación con x = −18 y x = −35 | Cae hacia atrás al subir (pitch hasta −37°) |
| `climb_178` × 1 con x = −50, avance anterior | Sube; 164 mm dentro de la huella, yaw 12° |
| `climb_178` × 3 con x = −50, avance anterior, a 0° / −10° | Sube los 3 / vuelca al re-apoyar en el peldaño 1 |
| **`climb_178` × 3 (elegido)**, arrancando a 0° (prueba, 2 grabaciones del vídeo), −10° y +5° (showcase) | **Sube los 3 peldaños en 5 de 5**; acaba en el tercero con yaw ≈ 12° |
| `climb_178` arrancando a +10° (6 pruebas, distintas variantes) | Se cuadra contra la contrahuella en 1 de 6. En las demás, los casters ruedan a lo largo de la pared, el robot se desliza de lado y gira más (de 10° a ≈ 19°), y cae hacia atrás al subir |
| `climb_150` × 3 (empuje 28 mm por encima del máximo) | Sube los 3 peldaños de la escalera de prueba |

- **Alineación:** antes, la fricción de la cara de la cabeza contra la contrahuella cuadraba el robot desde 10-28°.
  Ahora las bolas ruedan sin fricción y la alineación depende de cómo empujan los pies: funciona girado a la derecha
  (−10°) y hasta +5° a la izquierda, pero no a +10°. **[Hipótesis]** El modelo es algo asimétrico (CAD e IK
  izquierda/derecha distintas). Para la demo conviene arrancar recto, o que la autonomía (cámara/HC-SR04) cuadre el
  robot antes de subir.
- **Duración:** 122 s por peldaño, más del minuto que pide la prueba 1.
- Sin probar con la cabeza nueva: el calcetín grande, μ 0.4, otro lastre, 2.75 N·m (DS3225 a 6.8 V).

### Historial: subida con la tibia larga y la cabeza anterior (2026-12-09)

Con la tibia larga y el calcetín normal (2026-12-09), el robot sube la **escalera medida del Lab III** (contrahuellas de
179/178/178 mm) con `climb_178`. `climb_150` es el mismo emote para la escalera de prueba de 150 mm. Los dos se generan
con las mismas fases que el emote anterior (ver abajo y `config/stair_climber_emotes.yaml`), con dos cambios:

- **Elevación con los pies en x = −18** (antes x = 0). La pierna larga pesa más (estimado) y apoya ≈ 3 mm más atrás.
  Con x = −8, el robot se levanta morro arriba y vuelca hacia atrás. Con x = −14 y x = −18 sube.
- **Sin la postura plegada de gateo:** con la tibia larga no es alcanzable (ver "Zona muerta"). Antes de empujar,
  cada pie va directamente desde la marcha a x = +12 con la coxa abierta.
- **Profundidades:** las cotas con los pies en el suelo de abajo bajan 178 − 150 = 28 mm (re-paso a z = −218, empuje
  a z = −224). El pie llega hasta z ≈ −239 (antes ≈ −216), así que en la elevación la cabeza sube ≈ 25 mm más.

Resultados con la tibia larga y el calcetín normal (servos de 5 N·m, lastre de 100 g, μ = 1):

| Prueba | Resultado |
|---|---|
| Emote anterior (`climb_150` de la tibia antigua) | No arranca: tiene puntos fuera del alcance de la IK nueva |
| 1 peldaño de 179 mm con los pies a x = −8 en la elevación | Vuelca hacia atrás al subir (pitch hasta −34°) |
| 1 peldaño de 179 mm con x = −14 / x = −18 | Sube; acaba 171 / 182 mm dentro de la huella, yaw 17° / 12° |
| `climb_178` × 3 (x = −18), arrancando a 0° y a +10° | Sube los 3 peldaños en las dos pruebas; acaba en el tercer peldaño con yaw 17° |
| `climb_178` × 3, grabación del vídeo y showcase (arrancando a 0° y a ≈ 8°) | Sube los 3 en los dos |
| `climb_150` × 1 (x = −18), escalera de prueba | Sube; 169 mm dentro de la huella, yaw 18° |

Sin probar todavía con la tibia larga: el calcetín grande (`foot:=large`), μ 0.4, otro lastre y la escalera de 150 mm
completa. Cada peldaño tarda 124 s, más del minuto que pide la prueba 1.

### Historial: subida de 150 mm con la tibia antigua (2026-12-08)

Calibrado con la cabeza **con tapa inferior** (fondo liso, ver el README de `stair_climber_description`).

Sube **un** peldaño de 150 mm (`test_stairs_150` de `stairs.sdf`). Es en lazo abierto, sin sensores, y las dos
piernas hacen siempre lo mismo.
- **Arranque y final:** empieza y acaba en la postura de marcha.
- **Escalera entera:** se manda una vez por peldaño. Antes de subir, el propio emote anda hasta la contrahuella y
  se cuadra contra ella. Funciona partiendo hasta ≈ 250 mm de la contrahuella y hasta ≈ 30° torcido.
- **Duración:** 131 s por peldaño.

Las fases están comentadas en `config/stair_climber_emotes.yaml`:

1. **Aproximación y alineación (idea de Justo):**
   - 16 ciclos de la marcha;
   - cuando la cabeza toca la contrahuella, los ciclos que sobran solo la empujan contra ella y la ponen recta;
   - así todas las subidas empiezan desde la misma postura.
2. **Elevación:**
   - cada pierna se adelanta con la coxa abierta (pie a x = +12 mm);
   - con los pies en x = 0, las dos empujan hacia abajo cerrando la coxa;
   - la cabeza sube pegada a la contrahuella hasta quedar por encima de la huella.
3. **Avance:** el frente entra en la huella; la cabeza se baja plana sobre la huella con los pies en el suelo de abajo.
4. **Tres ciclos de re-paso + empuje:**
   - cada pie se adelanta por turnos a x = −15 mm (z = −190);
   - los dos empujan hasta x = −100 mm con los pies 6 mm más hondos (z = −196). Así la parte trasera de la cabeza
     se levanta de la arista y solo arrastra su parte delantera sobre la huella.
5. **Piernas arriba:**
   - el cuerpo baja sobre la huella;
   - cada pierna sube a la huella con la coxa abierta, en la postura de inicio de stance de la marcha (x = +15);
   - 4 ciclos de marcha meten el robot en la huella.

```bash
# Escalera de prueba entera (3 peldaños): robot delante de la escalera, lastre de 100 g
ros2 launch stair_climber_bringup simulation.launch.py x:=0.30 y:=2.0 servo_effort:=5.0 front_ballast_kg:=0.1
for i in 1 2 3; do
  ros2 action send_goal /stair_climber/execute_emote lsrc_interfaces/action/ExecuteEmote "{emote_name: climb_150}"
done
```

Resultados (servos de 5 N·m, es decir, sin límite de par):

| Prueba | Resultado |
|---|---|
| Alineación sola (4 ciclos), arrancando a 0°, +10° y −15° | Yaw final 0.6-0.8°, esquinas frontales a ≤ 2 mm de la contrahuella |
| Aproximación de 12 ciclos pegado a la contrahuella | Se queda cuadrado, sin trepar por la pared |
| 1 peldaño, μ escalera 1.0, desde +10° y −15° (versión anterior con arrastre final) | Sube entera |
| 1 peldaño, μ escalera 0.4, desde −15° a ≈ 120 mm | Se cuadra (0.6°), sube y anda sobre la huella (yaw 13°) |
| 3 peldaños seguidos, μ 1.0, arrancando a +10° (versión final, 2 veces: registro y vídeo) | Sube los 3; en cada contrahuella se vuelve a cuadrar (0.6°); acaba 133-150 mm dentro de la meseta, yaw 9-10° |
| 1 peldaño, versión final | Pie izquierdo en la huella con 33 mm de margen; yaw 8° al acabar |
| Lastre 0 o 50 g, μ 1.0 | Cae hacia atrás (en la elevación o en el re-paso) |
| **Con tapa**, versión anterior (empuje a z = −190), 1 peldaño desde +10° y 0° | Cae: el giro sube a 16-40° y solo entra 35-60 mm en la huella |
| **Con tapa**, empuje a z = −196 / −200 / −204, 1 peldaño desde 0° | Acaba 170 / 163 / 161 mm dentro de la huella, yaw 11-12° |
| **Con tapa**, 3 peldaños (z = −196 desde +10° y 0°; z = −200 desde +10°) | Sube los 3 en las tres pruebas; se cuadra en cada contrahuella (0.0-0.2°); acaba 159-162 mm dentro de la meseta, yaw 14-15° |
| **Con tapa**, 3 peldaños con el emote del repo, desde +10° (vídeo) | Sube los 3; 131 mm dentro de la meseta, yaw 12.7° |

Las filas sin "con tapa" son de la versión con el fondo de la cabeza abierto (antes del 2026-12-08, tarde).
Pendiente de repetir con tapa: μ 0.4 y lastre de 0 o 50 g.

- **Clave:** el centro de masas tiene que quedar por delante de los pies (elevación) y por delante de la arista
  (re-paso con un solo pie apoyado). De ahí el lastre en la pared frontal.
- Durante el re-paso, los pies tienen que estar casi verticales (x = −15). Con x = +10, la reacción de la pierna
  empuja el cuerpo hacia atrás: con μ = 0.4 la cabeza resbala y cae.
- **Arrastre final:** la versión anterior acababa arrastrando las piernas a la postura de gateo mientras cerraba
  la coxa con los pies apoyados. Eso añadía ≈ 20° de giro y dejaba el pie izquierdo fuera de la huella, y el robot
  caía en el segundo peldaño. Por eso se quitó.
- **Piernas arriba:** con dos ciclos de empuje y las piernas en x = −10, el robot quedaba más atrás y ≈ 15°
  torcido. El pie izquierdo (abierto 180 mm del centro) caía en la arista. En el tercer peldaño se quedó fuera de
  la huella, solo empujaba el pie derecho y el robot giró hasta 39°. Con tres empujes y las piernas en x = +15,
  cae con 33 mm de margen.
- **Tapa inferior:** con el fondo abierto, la cabeza solo tocaba la arista con dos nervios internos. Con el fondo
  liso, si el robot va torcido, el lado más retrasado de la tapa roza la arista y lo tuerce más en cada empuje
  (hipótesis). La versión con el empuje a z = −190 fallaba en 5 de 5 pruebas con tapa (con masas de 7 y 40 g,
  con una malla más fina y con una `box`), y la versión sin tapa subía. Con los pies 6 mm más hondos, la parte
  trasera no toca la arista mientras empuja.
- **Giro residual:** la subida acaba ≈ 10-15° torcida, por el deslizamiento al pasar la arista y en los empujes.
  La alineación del siguiente peldaño lo corrige.

## Teleoperación con el teclado (`teleop_twist_keyboard`)

| Tecla | Movimiento |
|---|---|
| `i` | Avanzar recto |
| `u` / `o` | Avanzar girando a la izquierda / derecha (arco) |
| `j` / `l` | Girar sobre sí mismo a la izquierda / derecha |
| `,` | Retroceder (recto desde el 2026-12-08, ver "Retroceder y girar") |
| `k` o soltar | Parar (standby a los 0.6 s sin teclas) |

La velocidad (`q`/`z`) no cambia la del robot: el gait usa los parámetros del YAML. Sí cambia la curvatura del
arco (`angular / linear`).

## Dependencias

`lsrc_mov_control` y `lsrc_interfaces` (repositorio `legged_servo_robot_control`, se importa con
`thirdparty.repos`), `pluginlib`, `rclcpp`, `std_msgs`, `std_srvs`, `urdf`; para los tests, `ament_cmake_gtest` y
`yaml-cpp`.
