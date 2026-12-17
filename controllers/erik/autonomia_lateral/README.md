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
3. **Subida igual que `erik/subida_rapida`:** gatea hacia la contrahuella con `/front_distance` (con el mismo vigilante:
   si en 8 s no avanza, para 1 s y vuelve a andar), empuja 1 s para cuadrarse, emote `erik_climb_b` (copia de `config/emotes.yaml` de `subida_rapida`), y entre peldaños un giro a la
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
`stop_distance_m`, `push_s`, `turn_after_climb_s`; del nodo `stall_s`, `kick_s`).

## Resultados

### Batería oficial

`evaluar.py erik/autonomia_lateral autonomia --bateria oficial --velocidad 0 --paralelo 2` (evaluador sin cambios), 2026-12-17, en el portátil de Erik (Docker `osrf/ros:jazzy-desktop-full` + `gz_ros2_control`, 24 núcleos), commit `6c05f79` sin cambios, **modelo congelado `b939848`**. JSON: [`resultados/`](resultados/).

**Puntuación 100.0 / 100**, fiabilidad 100 %, 3.0 peldaños de media, 50.4 s por peldaño (el 1.º desde la contrahuella), 0 caídas, 10 intentos válidos y 0 inválidos (RTF ≥ 2.07). CPU del controller ≤ 17.1 % (a RTF ≈ 2; a tiempo real, ≈ 7 %). Nunca toca el tubo.

| Escenario | Intento | Contrahuella [s] | Toca el tubo | Peldaños | Tiempo por peldaño [s] | Puntos | Yaw final [°] | CPU [%] |
|---|---|---|---|---|---|---|---|---|
| `tubo_centro` | 1 | 44.8 | no | 3 | 41.8 / 54.8 / 53.9 | 2.5 | 9.1 | 16.9 |
| `tubo_izq` | 1 | 45.7 | no | 3 | 42.0 / 54.4 / 54.2 | 2.5 | 10.6 | 17.1 |
| `tubo_der` | 1 | 45.2 | no | 3 | 42.0 / 54.4 / 54.3 | 2.5 | 8.5 | 16.7 |
| `girado` | 1 | 43.7 | no | 3 | 42.3 / 54.4 / 54.4 | 2.5 | 8.5 | 16.7 |
| `tubo_resbala` | 1 | 49.6 | no | 3 | 42.2 / 54.3 / 54.4 | 2.5 | 11.8 | 16.6 |
| `tubo_centro` | 2 | 45.5 | no | 3 | 42.7 / 53.9 / 54.5 | 2.5 | 9.9 | 16.8 |
| `tubo_izq` | 2 | 45.4 | no | 3 | 42.2 / 54.4 / 54.5 | 2.5 | 9.1 | 16.7 |
| `tubo_der` | 2 | 45.4 | no | 3 | 42.8 / 54.2 / 54.1 | 2.5 | 10.7 | 16.5 |
| `girado` | 2 | 43.9 | no | 3 | 42.3 / 54.5 / 53.9 | 2.5 | 10.6 | 16.7 |
| `tubo_resbala` | 2 | 50.2 | no | 3 | 41.7 / 55.9 / 55.2 | 2.5 | 11.4 | 16.4 |

### Ensayos de desarrollo (copia de `evaluar.py` con traza de la pose, 1 intento por escenario)

Portátil (Docker `osrf/ros:jazzy-desktop-full` + `gz_ros2_control`, RTF 1.0), modelo `824fa9b` (antes de la calibración
de servos).

| Versión | Escenarios | Resultado |
|---|---|---|
| `side:=auto`, 0.29 m supuestos a 10 mm/s | tubo_centro | La visión no ve el tubo → derecha por defecto; se desplaza 0.47 m (va a 15 mm/s), −17° de yaw, contrahuella a 48 s, 3 peldaños → 100 |
| `side:=right`, 0.37 m a 15 mm/s | tubo_centro, tubo_izq, tubo_der, girado | Sin tocar el tubo, contrahuella a 34-52 s, 3 peldaños en los 4 → 100 |
| ídem | tubo_resbala | Se tuerce −33° de lado, llega a la contrahuella con −12° y vuelca al subir |
| + giro compensador 9 s/m | tubo_resbala, tubo_centro | 3 peldaños en los 2, contrahuella a 51 / 45 s → 100 |
| Ídem, batería oficial (×2) con el modelo `baf0606`, a tiempo real, **con la visión lanzada** | los 5 × 2 | 100 / 100, pero CPU del controller 39-42 % (> 25 %): la visión procesa todas las imágenes sin aportar nada. Desde aquí `vision:=false` por defecto |
| Ídem sin visión | los 5 × 2 | 100 / 100, contrahuella a 43-51 s, CPU 7 % |
| Modelo congelado `b939848`, `--velocidad 0 --paralelo 4` / `--paralelo 2` | los 5 × 2 | 100 / 100; con 4 a la vez, 2 intentos inválidos (no arrancan) |
| + vigilante de la aproximación (**versión entregada**) | tubo_centro; luego la batería oficial de arriba | 3 peldaños |

## Limitaciones

- **Todo el rodeo es en lazo abierto** (distancia por tiempo, giro compensador por tiempo), calibrado en Gazebo. En el
  suelo real (los pies resbalan) la velocidad lateral y la deriva serán otras: hay que medirlas en el robot y ajustar
  `side_speed_mps` y `side_turn_s_per_m` sin recompilar.
- Lado fijo (derecha): con el tubo desplazado a la derecha se desplaza lo mismo que si estuviera a la izquierda (8 cm
  de más en el mejor caso).
- La visión no detecta el tubo a 10 cm; la autonomía real del rodeo se limita a no tocarlo por construcción.
- Sin probar en el robot real.
