# erik/autonomia_lateral

**Candidato: autonomia**

Controller de la categoría `autonomia` ([`TORNEO.md`](../../TORNEO.md)): rodea el tubo **desplazándose de lado, sin
girar**, llega a la contrahuella en ≈ 40-50 s y sube los 3 peldaños con la subida de
[`erik/subida_rapida`](../subida_rapida/) (≈ 54 s por peldaño).

## Idea: en qué se diferencia de lo que había

`stairclimber_vision` (`stair_climber_manager`) retrocede, gira 90°, se desplaza y vuelve a girar: 120-138 s hasta
la subida. Girar en el sitio es lento (≈ 4-5°/s) y con el tubo a 4.5 cm la pierna lo golpearía. Este controller:

1. **De lado.** El gait de esta carpeta (`config/gait.yaml`) habilita `side_left`/`side_right` del framework (las
   caderas abren y cierran: el robot se desplaza sin girar). Va a la **derecha** `clearance_m` = 0.37 m: la pierna del
   lado del tubo (los pies van a ±0.18 m del centro, justo por detrás de la cabeza) tiene que pasar por fuera del tubo
   (radio 0.055 m) incluso si está desplazado 8 cm hacia la derecha. Distancia por tiempo: 15 mm/s medidos en Gazebo con
   `side_cmd` 1.0.
2. **Giro compensador.** De lado el robot se tuerce hacia donde va (≈ −17° en 0.43 m; con μ = 0.5, ≈ −33°): al acabar
   gira hacia el otro lado `side_turn_s_per_m` × distancia (9 s/m → 3.3 s).
3. **Subida igual que `erik/subida_rapida`:** gatea hacia la contrahuella con `/front_distance`, empuja 1 s para
   cuadrarse, emote `erik_climb_b` (copia de `config/emotes.yaml` de `subida_rapida`), y entre peldaños un giro a la
   derecha de 2.5 s.

El nodo también mira el tubo con la visión (`side:=auto`, `/vision/obstacle/angle`) para ir al lado contrario y
desplazarse menos, pero **no funciona**: a 10 cm el tubo llena toda la imagen y la visión no da ángulo (0 de 61
imágenes en `tubo_centro`). Por eso el lado por defecto es fijo (`side:=right`) y la visión no se lanza (`vision:=false`; con ella la CPU
sube del 7 al 40 %).

No usa la verdad de Gazebo ni toca el modelo.

## Cómo se lanza

```bash
colcon build --symlink-install --packages-select stair_climber_controllers --cmake-args -DCONTROLLERS=erik/autonomia_lateral
ros2 launch stair_climber_controllers erik_autonomia_lateral.launch.py use_sim_time:=true   # sim con locomotion:=false
ros2 service call /stair_climber/start std_srvs/srv/Trigger
ros2 topic echo /stair_climber/controller_state   # SENSE, SIDE right, APPROACH k/3, CLIMB k/3, TURN k/3, DONE
```

| Fichero | |
|---|---|
| `controller.cmake` | `controller_node(autonomy src/autonomy.cpp)` → `erik_autonomia_lateral_autonomy` |
| `src/autonomy.cpp` | `SENSE` → `SIDE` → `SIDE_TURN` → `APPROACH` → `PUSH` → `SETTLE` → `CLIMB` → (`TURN`) ... → `DONE` |
| `launch/erik_autonomia_lateral.launch.py` | Locomoción (YAML del robot sin cambiar + `config/gait.yaml` + `config/emotes.yaml`), el nodo y, con `vision:=true`, `stair_climber_vision` |
| `config/gait.yaml` | `movements_enabled` + `side_left`/`side_right` (estimado, ajustado en Gazebo) |
| `config/emotes.yaml` | Copia de los emotes de `erik/subida_rapida` |

Argumentos del launch: `vision` (`false`), y los parámetros del nodo `side` (`right`; `left`, `auto` necesita `vision:=true`), `clearance_m` (0.37), `side_cmd` (1.0),
`side_speed_mps` (0.015), `side_turn_s_per_m` (9.0) y los de `erik/subida_rapida` (`climb_emote`, `approach_speed`,
`stop_distance_m`, `push_s`, `turn_after_climb_s`).

## Resultados

### Batería oficial

`evaluar.py erik/autonomia_lateral autonomia --bateria oficial` (evaluador sin cambios), 2026-12-17, en el portátil de Erik (Docker `osrf/ros:jazzy-desktop-full` + `gz_ros2_control`, 24 núcleos), commit `df2a595`, **modelo `baf0606`** (URDF con la calibración de servos del 2026-12-17), sin visión (`vision:=false`). JSON: [`resultados/`](resultados/).

**Puntuación 100.0 / 100**, fiabilidad 100 %, 3.0 peldaños de media, 50.3 s por peldaño (el 1.º desde la contrahuella), 0 caídas, 10 intentos válidos (RTF 1.0). Nunca toca el tubo.

| Escenario | Intento | Contrahuella [s] | Toca el tubo | Peldaños | Tiempo por peldaño [s] | Puntos | Yaw final [°] | CPU [%] |
|---|---|---|---|---|---|---|---|---|
| `tubo_centro` | 1 | 45.6 | no | 3 | 42.1 / 54.2 / 54.5 | 2.5 | 8.4 | 7.0 |
| `tubo_izq` | 1 | 45.6 | no | 3 | 42.0 / 54.2 / 54.2 | 2.5 | 10.3 | 6.9 |
| `tubo_der` | 1 | 45.1 | no | 3 | 42.5 / 54.1 / 54.1 | 2.5 | 11.6 | 6.8 |
| `girado` | 1 | 42.8 | no | 3 | 42.5 / 54.0 / 54.1 | 2.5 | 11.3 | 6.9 |
| `tubo_resbala` | 1 | 50.4 | no | 3 | 42.1 / 54.5 / 54.9 | 2.5 | 11.6 | 6.9 |
| `tubo_centro` | 2 | 45.2 | no | 3 | 42.0 / 54.2 / 53.7 | 2.5 | 8.5 | 7.0 |
| `tubo_izq` | 2 | 45.9 | no | 3 | 41.9 / 54.0 / 54.2 | 2.5 | 11.6 | 6.9 |
| `tubo_der` | 2 | 45.0 | no | 3 | 42.6 / 54.2 / 54.1 | 2.5 | 8.9 | 6.9 |
| `girado` | 2 | 43.5 | no | 3 | 42.0 / 54.3 / 54.1 | 2.5 | 11.5 | 6.9 |
| `tubo_resbala` | 2 | 50.6 | no | 3 | 42.2 / 54.6 / 55.8 | 2.5 | 11.9 | 6.9 |

Con la visión lanzada (versión anterior del launch, misma batería y modelo) también salió 100 / 100, pero con la CPU del controller al 39-42 % (> 25 %): la visión procesa todas las imágenes sin aportar nada (no ve el tubo). Por eso va desactivada por defecto.

### Ensayos de desarrollo (copia de `evaluar.py` con traza de la pose, 1 intento por escenario)

Portátil (Docker `osrf/ros:jazzy-desktop-full` + `gz_ros2_control`, RTF 1.0), modelo `824fa9b` (antes de la calibración
de servos).

| Versión | Escenarios | Resultado |
|---|---|---|
| `side:=auto`, 0.29 m supuestos a 10 mm/s | tubo_centro | La visión no ve el tubo → derecha por defecto; se desplaza 0.47 m (va a 15 mm/s), −17° de yaw, contrahuella a 48 s, 3 peldaños → 100 |
| `side:=right`, 0.37 m a 15 mm/s | tubo_centro, tubo_izq, tubo_der, girado | Sin tocar el tubo, contrahuella a 34-52 s, 3 peldaños en los 4 → 100 |
| ídem | tubo_resbala | Se tuerce −33° de lado, llega a la contrahuella con −12° y vuelca al subir |
| + giro compensador 9 s/m (**versión entregada**) | tubo_resbala, tubo_centro | 3 peldaños en los 2, contrahuella a 51 / 45 s → 100 |

## Limitaciones

- **Todo el rodeo es en lazo abierto** (distancia por tiempo, giro compensador por tiempo), calibrado en Gazebo. En el
  suelo real (los pies resbalan) la velocidad lateral y la deriva serán otras: hay que medirlas en el robot y ajustar
  `side_speed_mps` y `side_turn_s_per_m` sin recompilar.
- Lado fijo (derecha): con el tubo desplazado a la derecha se desplaza lo mismo que si estuviera a la izquierda (8 cm
  de más en el mejor caso).
- La visión no detecta el tubo a 10 cm; la autonomía real del rodeo se limita a no tocarlo por construcción.
- Sin probar en el robot real.
