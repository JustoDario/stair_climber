# Torneo de controllers de Calleja

Cada integrante, con su agente de IA y su simulación, desarrolla **su propia versión** del controller de la escalera.
Al final nos quedamos con la mejor. Nadie sustituye el trabajo de otro: cada versión vive en su carpeta, y la Pi solo
compila la que está **seleccionada**. Estas reglas son iguales para personas y agentes. Si una molesta, se cambia por
PR antes del cierre, no se ignora.

**Leyenda:** [V] verificado, [H] hipótesis, [R] recomendación. Valores marcados `estimado` = sin medir; se pueden
ajustar por PR antes del cierre.

## 1. Calendario

| Fecha | Qué |
|---|---|
| 2026-12-17 | Calibración del robot real y del URDF. **Modelo congelado: commit `2649e04`, hash del modelo `b939848`** (límites de los joints medidos en el robot real menos los trims, también en Gazebo). Punto de partida: la referencia saca **39.3 / 100** en la batería `oficial` (sección 6). |
| 17 al 19-dic | Desarrollo. Cada uno evalúa sus versiones con `evaluar.py` (batería `rapida` mientras itera, `oficial` antes de entregar). |
| **19-dic, 23:59** | **Cierre de entregas:** PR a `main` con el candidato (sección 6). |
| 20-dic, mañana | El árbitro (Justo) repite la batería `oficial` de todos los candidatos en una sola máquina, con el mismo commit. |
| 20-dic, tarde | Los **2 mejores** de cada categoría se prueban en la escalera real (sección 8). **Decide el real.** El ganador queda en `seleccion.txt` y se compila en la Pi. |
| 21-dic | Demo. |

## 2. Categorías

| Categoría | Prueba de la rúbrica | Qué hace el controller | Salida |
|---|---|---|---|
| `subida` | Prueba 1 (20 %) | Desde 20 cm de la primera contrahuella, mirando a la escalera: subir peldaños del Lab III (179/178/178 mm). Se valoran los peldaños, ≤ 1 min por peldaño y la estabilidad. | Hasta 3 peldaños |
| `autonomia` | Prueba 2 + 1 (20 % + 20 %) | Desde 20 cm de la contrahuella con el tubo (PVC gris de Ø 11 cm) delante: esquivarlo sin tocarlo, llegar a la contrahuella en ≤ 1 min y subir. | Contrahuella + hasta 3 peldaños |

Cada categoría tiene su ganador. Un controller de `autonomia` puede reutilizar la subida de otro (copiándola a su
carpeta, citando de quién es).

## 3. Organización de los ficheros

Todo va en **un solo paquete**, `stair_climber_controllers` (carpeta `controllers/`). Nadie crea paquetes nuevos.

```
controllers/
├── TORNEO.md               # estas reglas
├── README.md               # uso del paquete
├── seleccion.txt           # el controller elegido de cada categoría (lo cambia solo el árbitro)
├── CMakeLists.txt  package.xml
├── launch/seleccion.launch.py   # lanza el controller seleccionado de una categoría
├── torneo/
│   ├── evaluar.py          # EL evaluador: el mismo para todos
│   ├── escenarios.yaml     # escenarios y baterías
│   └── resultados/         # resultados oficiales del árbitro
├── referencia/climb_178/   # referencia de subida: el emote climb_178 actual, una vez por peldaño
├── erik/   justo/   juan/   rosi/
│   └── <controller>/       # una carpeta por versión, p. ej. justo/empuje_corto
│       ├── controller.cmake            # sus nodos (obligatorio)
│       ├── README.md                   # idea, cómo funciona, resultados (obligatorio)
│       ├── launch/<persona>_<controller>.launch.py   # (obligatorio, nombre único en el paquete)
│       ├── src/*.cpp                   # nodos C++
│       ├── config/                     # emotes, gait, parámetros
│       └── resultados/                 # JSON de evaluar.py (los de la entrega)
```

Nombres:

- Controller: `snake_case`, sin el nombre de la persona (`empuje_corto`, `subida_rapida_v2`).
- Ejecutables: `<persona>_<controller>_<nodo>` (los pone `controller_node()` en el `controller.cmake`).
- Nodos ROS: dentro del namespace `/stair_climber`, con nombre `<persona>_<controller>_<nodo>`.
- Topics propios: `/stair_climber/<persona>_<controller>/...`.

`controller.cmake` (ejemplo):

```cmake
# Nodos de justo/empuje_corto. Las rutas son relativas a esta carpeta.
controller_node(climb src/climb.cpp)          # ejecutable justo_empuje_corto_climb
```

Solo se compila lo que pide la variable `CONTROLLERS` (por defecto `seleccion`, lo de `seleccion.txt`):

```bash
colcon build --packages-select stair_climber_controllers --cmake-args -DCONTROLLERS=justo          # todos los míos
colcon build --packages-select stair_climber_controllers --cmake-args -DCONTROLLERS=justo/empuje_corto
colcon build --packages-select stair_climber_controllers --cmake-args -DCONTROLLERS=all            # todos (la CI)
```

Ojo: CMake recuerda el valor; para volver a la selección, `-DCONTROLLERS=seleccion`.

## 4. Contrato de un controller

Un controller es lo que arranca su launch file. El evaluador (y el robot real) levantan antes la simulación o el robot
**con los controladores de `ros2_control` y los sensores, pero sin locomoción** (`locomotion:=false`). El launch del
controller pone todo lo demás.

1. **Launch:** `launch/<persona>_<controller>.launch.py` con el argumento `use_sim_time` (por defecto `false`).
2. **Locomoción propia:** si usa el gateo y los emotes, incluye `lsrc_mov_control/launch/lsrc_movement.launch.py` con:
   - `params_file` = `stair_climber_locomotion/config/stair_climber_locomotion.yaml` (el robot: patas, IK, standby).
     **No se cambia.**
   - `gait_file` = el suyo (solo `movement.*`, `speed.*`, `movements_enabled`);
   - `emotes_file` = los suyos (`config/emotes.yaml`).

   El ejemplo está en `referencia/climb_178/launch/`. También puede mandar trayectorias directamente a
   `/legs_controller/follow_joint_trajectory`.
3. **Inicio:** ofrece el servicio `/stair_climber/start` (`std_srvs/Trigger`). Responde en seguida (`success: true`) y
   arranca. **No se mueve antes.** El cronómetro empieza en esa llamada. En el robot real, el botón o la orden de inicio
   llaman a ese servicio.
4. **Parada (recomendado):** `/stair_climber/stop` (`std_srvs/Trigger`) para y deja el robot quieto.
5. **Estado (recomendado):** `/stair_climber/controller_state` (`std_msgs/String`), p. ej. `CLIMB 2/3`, `DONE`,
   `FAILED: <motivo>`.

### Qué puede usar (lo que existe en el robot real)

`/front_distance`, `/camera/image_raw`, `/camera/camera_info`, `/vision/*` (lanzando `stair_climber_vision` desde su
launch), `/joint_states`, `/legs_controller/*`, `/stair_climber/*` (FTG, KT, emotes) y `/clock`.

### Qué está prohibido (descalifica)

- Usar la verdad de Gazebo: topics o servicios de `gz` (`/world/...`, poses, `set_pose`), el CLI `gz` o cualquier dato
  que el robot real no tenga.
- Cambiar el modelo, el mundo, la física o el `servo_effort`: el URDF/xacro, `worlds/`, `stair_climber_controllers.yaml`.
- Tocar `torneo/`, `seleccion.txt`, `referencia/` o la carpeta de otra persona.
- Cambiar el código compartido (`stair_climber_*`, `legged_servo_robot_control`) desde el torneo. Si hace falta algo
  nuevo (p. ej. una función del FTG), va en un PR aparte, avisando a todos. Hasta que entre en `main`, no vale para el
  torneo.
- Dependencias nuevas en `package.xml` sin acordarlo (todos compilan el mismo paquete).

### Lo que tiene que aguantar el robot real

- Nodos en **C++**. Python solo para launch files.
- La Pi 3B es ≈ 10 veces más lenta que un portátil. El evaluador mide la CPU del controller: si pasa del 25 % de un
  núcleo del PC (`estimado`), hay que justificarlo en el README.
- Sin rutas absolutas. Lo que se lea, desde el `share` del paquete.

## 5. Métricas y puntuación (las calcula `torneo/evaluar.py`)

El evaluador lanza cada escenario en Gazebo sin GUI. Para medir usa la verdad de Gazebo, que el controller no puede
usar. Mide en **tiempo de simulación** desde la llamada a `/stair_climber/start`.

Geometría (escalera del Lab III, `worlds/stairs.sdf`): contrahuella k en x_k = 0.500 + 0.2982 (k − 1) m; huella k a
H_k = 0.179, 0.357, 0.535 m. El frente del robot (casters) está 0.058 m por delante de `base_link`.

**Peldaño k subido** en t_k: primer instante desde el que, durante 3 s seguidos,

- `base_link` está a z ≥ z0 + H_k − 0.015 (z0 = altura en el suelo antes de empezar);
- `base_link` está a x ≥ x_k + 0.04 (la cabeza ha pasado la arista);
- los dos pies (puntas de las tibias) están a z ≥ H_k − 0.010 (todo el robot encima);
- y |roll| ≤ 30°.

Tiempo del peldaño: Δt_1 = t_1 − t_0 (incluye acercarse desde 20 cm) y Δt_k = t_k − t_(k−1).

**Puntos de un peldaño** (rúbrica: ≤ 1 min por peldaño):

```
p(Δt) = 1                               si Δt ≤ 60 s
      = max(0.25, 1 − (Δt − 60) / 120)  si Δt > 60 s      (90 s → 0.75, 120 s → 0.5, ≥ 150 s → 0.25)
```

**Caída**, que acaba el intento con −1: |roll| > 60°, |pitch| > 75°, `base_link` por debajo de z0 + H_kmax − 0.08 tras
haber subido kmax peldaños (se cae un peldaño), o |y| > 0.9 m (se sale por el lateral).

**Estabilidad** (rúbrica: "se valora la estabilidad"): −0.25 si en algún momento |roll| > 20°; −0.25 si acaba con
|yaw| > 25°.

### Categoría `subida`

```
intento = Σ p(Δt_k) (k = 1..3)  − caída − estabilidad       máx. 3, mín. −1.5
puntuación = 100 · media(intentos) / 3
```

Límite: 450 s de simulación desde `start`. Lo que no ha subido en ese tiempo no cuenta.

### Categoría `autonomia`

El tubo es móvil (0.5 kg, `obstacle_static:=false`). Se cuenta **contacto** si se mueve > 1 cm o se inclina > 3°.

- **Contrahuella alcanzada** en t_r: el frente del robot está a x ≥ 0.47 (a ≤ 3 cm de la contrahuella), con |y| ≤ 0.8 m
  y |yaw| ≤ 20°. Puntos: `1` si t_r ≤ 60 s; si no, `max(0.25, 1 − (t_r − 60) / 240)`.
- **Subida:** 0.5 · Σ p(Δt_k), con Δt_1 = t_1 − t_r.

```
intento = contrahuella + subida − 1 · contacto − caída − estabilidad       máx. 2.5
puntuación = 100 · media(intentos) / 2.5
```

Límite: 600 s de simulación.

### Lo que se informa además (no puntúa, sirve para desempatar y para el real)

- **Fiabilidad:** % de intentos con al menos 1 peldaño y sin caída.
- Tiempo medio por peldaño, |roll| y |pitch| máximos, yaw final y deriva lateral.
- CPU del controller (% de un núcleo).
- Factor de tiempo real de la simulación (RTF).

**Orden:** puntuación. Si hay menos de 2 puntos de diferencia, decide la fiabilidad; después, el tiempo medio por
peldaño.

**Intento inválido** (se repite, no puntúa): RTF medio < 0.5, el KT cortó un paso por tiempo, el controller no ofrece
`start` en 120 s, o Gazebo o los controladores no arrancan. La lección de la escalera simulada: con el ordenador
saturado la subida falla incluso con código que funciona, porque la simulación baja de tiempo real y el watchdog del KT
(en tiempo de pared) corta el emote. **Evalúa con el ordenador libre** y sin pasar de `--paralelo` núcleos / 4
(sección 6).

## 6. Escenarios y baterías (`torneo/escenarios.yaml`)

Las perturbaciones buscan lo que separa la simulación del robot real (sim-to-real). Sus valores son `estimado`.

| Escenario | Categoría | Cambio respecto al nominal |
|---|---|---|
| `nominal` | subida | Frente a 20 cm de la contrahuella, recto |
| `giro_izq` / `giro_der` | subida | Girado +10° / −10° |
| `lejos` | subida | A 30 cm |
| `par_bajo` | subida | `servo_effort` 2.0 N·m (servos más flojos que en el datasheet o batería baja) |
| `lastre_50g` | subida | `front_ballast_kg` 0.05 (masa repartida distinta del modelo) |
| `resbala` | subida | μ = 0.5 en el suelo y la escalera (en el laboratorio los pies resbalan) |
| `tubo_centro` | autonomía | Tubo centrado en el hueco de 20 cm |
| `tubo_izq` / `tubo_der` | autonomía | Tubo desplazado 8 cm a la izquierda / derecha |
| `girado` | autonomía | Robot girado +10° |
| `tubo_resbala` | autonomía | Tubo centrado y μ = 0.5 |

| Batería | Qué | Duración a tiempo real | Con `--velocidad 0 --paralelo 4` [V, PC de 16 núcleos] |
|---|---|---|---|
| `rapida` | subida: `nominal` + `giro_der`; autonomía: `tubo_centro`. 1 vez | 15-20 min por categoría | ≈ 5 min (subida) |
| `oficial` | Todos los escenarios de la categoría, **2 veces** | ≈ 2 h subida, ≈ 1.5 h autonomía | **21-24 min** (subida) |

```bash
# Desde la raíz del workspace, con el paquete compilado (CONTROLLERS que incluya el tuyo)
ros2 run stair_climber_controllers evaluar.py justo/empuje_corto subida --bateria rapida --velocidad 0 --paralelo 4
ros2 run stair_climber_controllers evaluar.py justo/empuje_corto subida --bateria oficial --velocidad 0 --paralelo 4 \
  --salida src/stair_climber/controllers/justo/empuje_corto/resultados/
```

**Velocidad.** No hace falta simular a tiempo real: el evaluador y los controllers van en tiempo de simulación.

- `--velocidad 0` deja a Gazebo ir todo lo rápido que pueda (1.9× con una sola simulación).
- `--paralelo N` corre N intentos a la vez, cada uno con su `ROS_DOMAIN_ID` y su `GZ_PARTITION`. Con 4 a la vez cada
  uno va a ≈ 1.2×.
- [V] La referencia da los mismos tiempos por peldaño a 1×, 1.2× y 1.9× (± 0.3 s).
- **Nunca por debajo de 1×:** el watchdog del KT de lsrc cuenta en tiempo de pared y un emote es un solo paso. Con la
  simulación más lenta que el tiempo real corta el emote a mitad de la subida. El evaluador lo detecta ("el KT cortó un
  paso por tiempo"), da el intento por inválido y lo repite. [V] Con 4 a la vez en 16 núcleos pasó en 2 de 16 intentos,
  mientras arrancaban otras simulaciones. Si te pasa a menudo, baja `--paralelo`. Regla práctica: `--paralelo` ≤
  núcleos / 4, y mira el RTF de cada intento (debe ser ≥ 1).

**Punto de partida (referencia `climb_178`, modelo `b939848`, 2026-12-17) [V]:** **39.3 / 100**, fiabilidad 86 %,
2.71 peldaños de media, 118.3 s por peldaño. Sube los 3 peldaños en 12 de 14 intentos: `nominal`, `giro_izq`,
`giro_der`, `lejos`, `par_bajo` y `lastre_50g` en 2 de 2 (≈ 1.53 / 3 puntos: 110.7 / 122.8 / 122.8 s). En `resbala`
sube el primero y vuelca en los 2 (con roll > 20°: −0.25 más). Lo que hay que mejorar: el tiempo (> 1 min por peldaño) y la fricción baja. JSON en
`referencia/climb_178/resultados/`.

El resultado es un JSON por batería, con:

- cada intento y sus métricas;
- la puntuación;
- el commit del repo y si había cambios sin commit;
- el **hash del modelo** (`git rev-parse HEAD:stair_climber_description`);
- la máquina.

Solo se comparan resultados con el mismo hash del modelo.

## 7. Entrega (antes del 19-dic, 23:59)

1. Rama `torneo/<persona>`. PR a `main` que **solo** toca `controllers/<persona>/`. Pasa la CI (`colcon build` con
   `CONTROLLERS=all`). Sin atribución a IA (`CONTRIBUTING.md`).
2. **Máximo 2 candidatos por persona y categoría.** Cada uno marcado en su README con `Candidato: subida` o
   `Candidato: autonomia`. El resto de versiones pueden quedarse en la carpeta (no se compilan en la Pi).
3. README del controller con:
   - la idea y en qué se diferencia de la referencia;
   - cómo lanzarlo;
   - la tabla de la batería `oficial` (su JSON en `resultados/`) con el hash del modelo congelado;
   - limitaciones conocidas.
4. Apuntar el trabajo en `docs/contribuciones.md` (cuenta para la autoevaluación de cada uno).

## 8. Final en el robot real (20-dic)

- Los 2 mejores de cada categoría según la batería `oficial` del árbitro. El árbitro los selecciona uno a uno en
  `seleccion.txt` y los compila en la Pi (`calleja build`).
- 3 intentos por controller en la escalera del Lab III, desde 20 cm (y con el tubo en `autonomia`).
- Se puntúa con las mismas fórmulas, midiendo con vídeo y cronómetro:
  - "caída" = alguien tiene que sujetar el robot;
  - "contacto" = toca el tubo.
- Gana la mejor media del real. Si empatan, la del simulador.
- Se registra en `docs/ensayos.md`, con vídeo.

## 9. Reglas para los agentes de IA

Además de `CLAUDE.md` y `CONTRIBUTING.md`:

- Trabaja **solo** en `controllers/<tu persona>/`. Si crees que hace falta tocar otra cosa, pregunta a tu persona.
- Evalúa siempre con `torneo/evaluar.py` y sin cambiarlo. Si encuentras un fallo del evaluador, avisa (issue o PR
  aparte) en vez de arreglarlo en tu rama.
- Simulaciones de prueba: sin GUI, con `ROS_DOMAIN_ID` y `GZ_PARTITION` propios (el evaluador ya lo hace), **una cada
  vez**, y al acabar no deja ningún proceso vivo.
- Nada en la Pi salvo lo que tu persona pida, y respetando `/root/CLAUDE.md` (`calleja status` antes de nada).
- Apunta los ensayos que hagas (también los fallidos) en el README de tu controller.
