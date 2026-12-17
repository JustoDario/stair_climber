# erik/subida_rapida

**Candidato: subida**

Controller de la categoría `subida` ([`TORNEO.md`](../../TORNEO.md)). Sube los peldaños del Lab III en ≈ 54 s cada uno
(la referencia tarda ≈ 119 s), con las mismas trayectorias de pies que `climb_178`.

## Idea: en qué se diferencia de la referencia

La referencia manda `climb_178` una vez por peldaño: 16 ciclos fijos de marcha (32 s) para llegar a la contrahuella y
cuadrarse, y luego la subida (≈ 90 s con sus esperas). Este controller:

1. **Aproximación con el HC-SR04.** Gatea con `/cmd_vel` (`approach_speed` 1.0, el doble de la frecuencia nominal del
   gait) hasta que `/front_distance` baja de `stop_distance_m` (3.5 cm) en 2 lecturas seguidas, y sigue empujando
   `push_s` (1 s). Así no anda ciclos de más ni de menos, empiece a 20 o a 30 cm.
2. **Emote de subida re-temporizado** (`erik_climb_b`, 40 s): las mismas trayectorias que `climb_178`, sin inventar
   puntos, con otros tiempos:

   | Fase de `climb_178` | Original | `erik_climb_b` |
   |---|---|---|
   | Alineación contra la contrahuella | 16 ciclos de marcha (32 s) | 5 ciclos al 50 % (5 s) |
   | Elevación, avance | 27.8 s | movimiento al 50 %, esperas al 30 % |
   | 3 ciclos de re-paso + empuje | 43.2 s | movimiento al 40 %, esperas al 20 % |
   | Piernas a la huella | 10 s | movimiento al 40 %, esperas al 30 % |
   | 4 ciclos de marcha final | 9.2 s | quitados (los hace la aproximación siguiente) |

   Lo genera [`tools/generar_emotes.py`](tools/generar_emotes.py) a partir del YAML del repo (`config/emotes.yaml`
   no se edita a mano). El KT separa los puntos si algún servo fuera a pasar del 90 % de su velocidad.
3. **Vigilante de la aproximación.** Si gateando la distancia no baja 1.5 cm en `stall_s` (8 s), para `kick_s` (1 s)
   y vuelve a andar: al parar, el FTG pasa a standby y el pipeline de la locomoción arranca de nuevo (ver ensayos).
4. **Giro corrector entre peldaños.** Tras cada subida el robot queda girado ≈ 10-12° a la izquierda (lo deja así el
   último empuje del re-paso). Con μ = 0.5 empujar contra la siguiente contrahuella no lo endereza y vuelca al subir
   el 2.º peldaño. Antes de la siguiente aproximación gira a la derecha 2.5 s en lazo abierto (`turn_after_climb_s`).

No usa la verdad de Gazebo, ni la cámara, ni toca el modelo: solo `/front_distance`, `/cmd_vel` y los emotes.

## Cómo se lanza

```bash
colcon build --symlink-install --packages-select stair_climber_controllers --cmake-args -DCONTROLLERS=erik/subida_rapida
ros2 launch stair_climber_controllers erik_subida_rapida.launch.py use_sim_time:=true   # con la sim con locomotion:=false
ros2 service call /stair_climber/start std_srvs/srv/Trigger
ros2 topic echo /stair_climber/controller_state      # APPROACH k/3, CLIMB k/3, TURN k/3, DONE
```

| Fichero | |
|---|---|
| `controller.cmake` | `controller_node(climb src/climb.cpp)` → `erik_subida_rapida_climb` |
| `src/climb.cpp` | Máquina de estados: `APPROACH` (→ `KICK` si no avanza) → `PUSH` → `SETTLE` → `CLIMB` → (`TURN`) → ... → `DONE` |
| `launch/erik_subida_rapida.launch.py` | Locomoción (lsrc, YAML del robot sin cambiar + `config/emotes.yaml`) + el nodo |
| `config/emotes.yaml` | Emotes generados (`erik_climb_x10`/`x07`/`x05`/`a`/`b`) |
| `tools/generar_emotes.py` | Generador (herramienta, no se instala) |

Parámetros (argumentos del launch): `climb_emote` (`erik_climb_b`), `approach_speed` (1.0), `stop_distance_m`
(0.035), `push_s` (1.0), `turn_after_climb_s` (2.5); del nodo además `steps` (3), `approach_max_s` (30: si el sensor no
ve nada, sube igual), `settle_s` (0.8), `turn_speed` (−1.0), `stall_s` (8.0), `kick_s` (1.0).

## Resultados

### Batería oficial

`evaluar.py erik/subida_rapida subida --bateria oficial --velocidad 0 --paralelo 2` (evaluador sin cambios), 2026-12-17, en el portátil de Erik (Docker `osrf/ros:jazzy-desktop-full` + `gz_ros2_control`, 24 núcleos), commit `6c05f79` sin cambios, **modelo congelado `b939848`**. JSON: [`resultados/`](resultados/).

**Puntuación 100.0 / 100**, fiabilidad 100 %, 3.0 peldaños de media, 54.8 s por peldaño, 0 caídas, 14 intentos válidos y 0 inválidos (RTF ≥ 2.27). CPU del controller ≤ 18.8 % (a RTF ≈ 2; a tiempo real, ≈ 7 %).

| Escenario | Intento | Peldaños | Tiempo por peldaño [s] | Puntos | Roll / pitch máx. [°] | Yaw final [°] | CPU [%] |
|---|---|---|---|---|---|---|---|
| `nominal` | 1 | 3 | 54.5 / 54.5 / 54.7 | 3.0 | 3.1 / 36.0 | 10.9 | 18.3 |
| `giro_izq` | 1 | 3 | 54.6 / 54.8 / 54.7 | 3.0 | 3.1 / 36.0 | 11.1 | 18.4 |
| `giro_der` | 1 | 3 | 54.5 / 54.1 / 54.9 | 3.0 | 3.1 / 36.0 | 10.8 | 18.5 |
| `lejos` | 1 | 3 | 60.3 / 54.4 / 54.3 | 2.997 | 3.1 / 35.9 | 11.1 | 18.7 |
| `par_bajo` | 1 | 3 | 54.2 / 54.2 / 54.6 | 3.0 | 3.1 / 35.9 | 9.4 | 18.7 |
| `lastre_50g` | 1 | 3 | 54.3 / 54.6 / 53.7 | 3.0 | 3.1 / 36.0 | 9.8 | 18.8 |
| `resbala` | 1 | 3 | 57.7 / 55.4 / 54.3 | 3.0 | 3.1 / 36.0 | 9.3 | 17.9 |
| `nominal` | 2 | 3 | 54.2 / 54.7 / 54.7 | 3.0 | 3.1 / 36.0 | 8.2 | 18.4 |
| `giro_izq` | 2 | 3 | 54.0 / 54.7 / 55.3 | 3.0 | 3.1 / 36.0 | 11.8 | 18.5 |
| `giro_der` | 2 | 3 | 53.9 / 54.8 / 54.6 | 3.0 | 3.1 / 35.9 | 11.2 | 18.5 |
| `lejos` | 2 | 3 | 60.1 / 54.3 / 54.3 | 2.999 | 3.1 / 35.9 | 9.3 | 18.6 |
| `par_bajo` | 2 | 3 | 53.9 / 54.8 / 53.8 | 3.0 | 3.1 / 35.8 | 11.1 | 18.1 |
| `lastre_50g` | 2 | 3 | 54.3 / 54.4 / 54.7 | 3.0 | 3.1 / 36.0 | 10.6 | 18.5 |
| `resbala` | 2 | 3 | 53.9 / 56.0 / 54.8 | 3.0 | 3.1 / 36.0 | 10.0 | 18.3 |

### Ensayos de desarrollo (copia de `evaluar.py` con traza de la pose, 1 intento por escenario)

Todos en el portátil (Docker `osrf/ros:jazzy-desktop-full` + `gz_ros2_control`, RTF 1.0), con el modelo `824fa9b` (antes
de la calibración de servos), salvo la última fila de nominal con `baf0606` (3 en 53.3 / 54.1 / 53.7 s).

| Versión | Escenarios | Resultado |
|---|---|---|
| Referencia `climb_178` (comprobar el entorno) | nominal | 3 peldaños en 110.6 / 122.8 / 122.8 s → 51.1 (igual que en el README de la referencia) |
| `erik_climb_x07` (todo al 70 %, 3 ciclos de alineación), aproximación a 0.5 hasta 5 cm | nominal | 1.er peldaño en 75.6 s; en el 2.º llega a la contrahuella girado 14° (3 ciclos no lo cuadran) y vuelca hacia atrás (pitch 84°) |
| `erik_climb_a` (5 ciclos de alineación, ≈ 50-60 %), aproximación a 1.0 hasta 3.5 cm | nominal | 3 peldaños en 60.8 / 59.3 / 59.2 s → 99.8 |
| `erik_climb_b` (≈ 40-50 %) | nominal | 3 en 52.7 / 50.9 / 50.9 s → 100 |
| `erik_climb_b` | giro_izq, giro_der, lejos, par_bajo, lastre_50g | 3 peldaños en todos, 50.8-58.4 s |
| `erik_climb_b` | resbala | **Vuelca en el 2.º peldaño:** llega girado 17° y 1 cm corto; empujar resbala y no lo cuadra |
| + `push_s` 4 s | resbala / nominal | Igual (vuelca) / 3 en ≈ 55 s: el empuje largo no ayuda |
| + giro a la derecha 2.5 s tras cada subida | los 7 | **3 peldaños en los 7**, 53.1-59.0 s por peldaño → 100 |
| Ídem, batería oficial (×2) con el modelo `baf0606` (calibración de servos previa a la congelada), a tiempo real | los 7 × 2 | 100 / 100, 14 de 14, 54.2 s por peldaño |
| Ídem, modelo congelado `b939848`, `--velocidad 0 --paralelo 4` | los 7 × 2 | 100 / 100 en los válidos, pero 3 intentos inválidos (Gazebo y los controladores no arrancan en 180 s con 4 simulaciones a la vez): batería incompleta |
| Ídem, `--paralelo 2` | los 7 × 2 | 96.7: en `lejos` (2), tras un intento invalidado por el watchdog del KT, la repetición **no anda en la aproximación** (el KT recibió tarde el `robot_description` y el gateo ignoró `/cmd_vel`); a los 30 s sube igual desde 20 cm, 1.er peldaño en 103.9 s y solo 2 peldaños |
| + vigilante de la aproximación (**versión entregada**) | lejos, nominal | 3 + 3 peldaños; luego la batería oficial de arriba |

## Limitaciones

- **Lazo abierto calibrado en Gazebo.** El giro corrector (2.5 s) y los factores de tiempo del emote dependen del modelo
  y del rozamiento simulados. En el robot real puede quedar torcido hacia el otro lado o las piernas pueden no seguir el
  ritmo (servos reales más flojos, batería baja). Ajuste rápido sin recompilar: `climb_emote:=erik_climb_a` (más lento,
  ≈ 60 s/peldaño) o `erik_climb_x10` (mismos tiempos que `climb_178` salvo la aproximación), y `turn_after_climb_s`.
- **HC-SR04:** para a 3.5 cm de la contrahuella; si el sensor real no da lecturas a esa distancia, sube igual a los 30 s
  (`approach_max_s`) con los ciclos de alineación del emote.
- Margen de tiempo pequeño en `lejos` (59.1-59.2 s en el 1.er peldaño de la batería oficial).
- Sin probar en el robot real.
