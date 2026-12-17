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
| 2026-12-17 | `nominal` × 1 (prueba del evaluador; no es la oficial) | `824fa9b` + cambios sin commit (antes de calibrar el URDF) | 3 peldaños en 111.0 / 122.7 / 122.8 s → 1.53 / 3 puntos (**51 / 100**). Sin caída; roll máx. 3.1°, pitch máx. 36.4°, yaw final 11.7°, RTF 1.0, CPU del controller 15 % |

La batería oficial de la referencia la pasa el árbitro con el modelo congelado.
