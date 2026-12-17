# referencia/climb_178

Referencia de la categoría `subida`: lo que había antes del torneo. Manda el emote `climb_178` del repo
(`stair_climber_locomotion/config/stair_climber_emotes.yaml`) una vez por peldaño: aproximación, alineación contra la
contrahuella, subida, piernas a la huella y unos ciclos de marcha. En Gazebo tarda ≈ 122 s por peldaño (CLAUDE.md,
2026-12-13). No es un baseline a batir obligatoriamente: es el punto de partida y la plantilla de un controller.

```bash
ros2 launch stair_climber_controllers referencia_climb_178.launch.py use_sim_time:=true
ros2 service call /stair_climber/start std_srvs/srv/Trigger
```

| Fichero | |
|---|---|
| `controller.cmake` | `controller_node(climb src/climb.cpp)` → ejecutable `referencia_climb_178_climb` |
| `src/climb.cpp` | Servicios `/stair_climber/start` y `/stair_climber/stop`, estado en `/stair_climber/controller_state` |
| `launch/referencia_climb_178.launch.py` | Locomoción (lsrc) + el nodo |

Parámetros del nodo: `climb_emote` (`climb_178`), `steps` (3).

## Resultados

| Fecha | Batería | Modelo | Resultado |
|---|---|---|---|
| 2026-12-17 | **`oficial`** (7 escenarios × 2, `--velocidad 0 --paralelo 4`, 24 min) | **`b939848`** (modelo congelado, commit `2649e04`: límites con los trims) | **39.3 / 100**, fiabilidad 86 %, 2.71 peldaños de media, 118.3 s por peldaño. Los mismos 12 de 14 con 3 peldaños (110.7 / 122.8 / 122.8 s); `resbala` sube 1 y vuelca en 2 de 2, los dos con roll > 20°. 2 intentos inválidos (el KT cortó un paso mientras arrancaban otras simulaciones), repetidos. RTF 1.11-1.51. JSON en `resultados/` |
| 2026-12-17 | `oficial` (igual) | `baf0606` (commit `df2a595`, antes de los trims) | 40.5 / 100, fiabilidad 86 %, 2.71 peldaños de media, 118.3 s por peldaño. 3 peldaños en 2 de 2 en `nominal`, `giro_izq`, `giro_der`, `lejos`, `par_bajo` y `lastre_50g` (≈ 1.53 / 3: 110.7 / 122.7 / 122.8 s, roll máx. 3.1°, yaw final 9-12°). `resbala` (μ 0.5): sube 1 y vuelca en 2 de 2 (roll 101° en uno, pitch 77° en el otro). RTF 1.19-1.58. sin JSON (lo sustituye el de arriba) |
| 2026-12-17 | `nominal` × 1 (prueba del evaluador; no es la oficial) | `824fa9b` + cambios sin commit (antes de calibrar el URDF) | 3 peldaños en 111.0 / 122.7 / 122.8 s → 1.53 / 3 puntos (**51 / 100**). Sin caída; roll máx. 3.1°, pitch máx. 36.4°, yaw final 11.7°, RTF 1.0, CPU del controller 15 % |

Este es el punto de partida del torneo. Con el modelo calibrado no hizo falta retocar `climb_178`: sus puntos quedan
a ≥ 8.3° de los límites nuevos (con los trims de `2649e04` también) (comprobado con la IK) y en Gazebo sube igual que antes de calibrar.
