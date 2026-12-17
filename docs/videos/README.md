# Vídeos de la simulación y del robot real

## Simulación

Grabados en Gazebo Harmonic el 2026-12-13, con la cámara de un mundo de grabación (copia de `stairs.sdf` con una cámara
fija) y la locomoción del repo: parámetros de `stair_climber_locomotion.yaml` y emotes de
`stair_climber_emotes.yaml`. El vídeo va a x4; el contador de abajo es el tiempo de simulación.

Modelo: cabeza nueva (casters frontales, cámara y HC-SR04), tibia larga con el calcetín de TPU normal
(`foot:=normal`), servos DS3225 a su par de 5 V (2.40 N·m, valor por defecto), lastre frontal de 100 g y fricción
μ = 1. Robot en y = −0.7 m de la escalera del Lab III (contrahuellas de 179/178/178 mm).

| Vídeo | Qué muestra | Resultado |
|---|---|---|
| [`calleja_escalera_lab3_178mm_x4.mp4`](calleja_escalera_lab3_178mm_x4.mp4) | Casters a ≈ 14 cm de la contrahuella, `climb_178` enviado 3 veces | Sube los 3 peldaños; ≈ 122 s por peldaño |
| [`calleja_showcase_movimientos_x4.mp4`](calleja_showcase_movimientos_x4.mp4) | Con `/cmd_vel` como el teleop: avanzar 16 s, retroceder 16 s, girar a la izquierda y a la derecha hasta ≈ 90°; emote `lift_feet`; avanzar hasta la escalera y `climb_178` × 3 | Todos los movimientos y emotes terminan bien; empieza la subida girado ≈ 5° y sube los 3 peldaños (acaba con ≈ 12° de giro) |
| [`calleja_autonomia_evasion_subida_x8.mp4`](calleja_autonomia_evasion_subida_x8.mp4) (x8) | `autonomy_simulation.launch.py` con los valores por defecto: tubo de Ø 10 × 50 cm delante del robot, que arranca a 20 cm de la contrahuella (y = 0). En el centro, Gazebo; a la izquierda, la cámara en RViz; a la derecha, el modelo y el cono del HC-SR04 en RViz. Arriba, el estado de `stairclimber_simple`, la lectura del HC-SR04 y el tiempo de simulación | Rodea el tubo por la derecha sin tocarlo y sube los 3 peldaños (`DONE` a los 598 s de simulación) |
| [`calleja_autonomia_vision_x8.mp4`](calleja_autonomia_vision_x8.mp4) (x8, 2026-12-16) | `autonomy_simulation.launch.py behavior:=vision` con el tubo dinámico: `stairclimber_vision` usa el HC-SR04 y los ángulos de la cámara. A la izquierda, Gazebo; a la derecha, la imagen de depuración de `stair_vision_node`, los ángulos de las dos posturas que mide el nodo de visión, el estado y el HC-SR04. Versión actual: tubo gris de Ø 11 cm, escalera beige, visión de las PRs #5-#7 y `straight_after_first_step` | Rodea el tubo por la derecha sin tocarlo, manda la primera subida ≈ 130 s después de arrancar y sube los 3 peldaños (`DONE` ≈ 510 s después de arrancar) |

Los vídeos de la autonomía se grabaron en el mundo `stairs.sdf` normal, con una cámara añadida para el vídeo (y, en el de
`stairclimber_simple`, RViz con `stair_climber_bringup/rviz/sensors.rviz` en una pantalla virtual). Van a x8.

Para verlo en vivo, ver "Uso" en el [README raíz](../../README.md). Los vídeos del cubo de 25 cm están en
[`docs/envolvente/`](../envolvente/README.md).

## Robot real

Grabados con el móvil el 2026-12-16 en el taller: primer gateo del robot montado, con teleop por teclado
(`robot.launch.py sensors:=false` y `teleop_twist_keyboard` en la Raspberry por SSH, ver
[`docs/robot_real/`](../robot_real/README.md)). Servos calibrados ese día; parámetros de marcha los de
`stair_climber_locomotion.yaml`, sin cambios respecto a la simulación. Velocidad real, sin audio, 406 × 720.
El GIF de la README raíz (`docs/gifs/robot_real_gateo.gif`) junta los 4 a x4.

| Vídeo | Movimiento (tecla) | Duración |
|---|---|---|
| [`calleja_real_gateo_1.mp4`](calleja_real_gateo_1.mp4) | Retroceder (`,`) | 23 s |
| [`calleja_real_gateo_2.mp4`](calleja_real_gateo_2.mp4) | Avanzar (`i`) | 21 s |
| [`calleja_real_gateo_3.mp4`](calleja_real_gateo_3.mp4) | Girar a la derecha (`l`) | 15 s |
| [`calleja_real_gateo_4.mp4`](calleja_real_gateo_4.mp4) | Girar a la izquierda (`j`) | 25 s |

### Gait calibrado (2026-12-17)

Grabado con el móvil el 2026-12-17: gateo con teleop (`calleja start sensors:=false` + `calleja teleop`) después de la
post-calibración de los servos (`servo_ranges.yaml`) y de ajustar el gait en vivo con el gait tuner
(`stair_climber_gait_real.yaml`). Velocidad real, sin audio, 1024 × 576.

| Vídeo | Contenido | Duración |
|---|---|---|
| [`calleja_real_gait_calibrado.mp4`](calleja_real_gait_calibrado.mp4?raw=true) | Gateo con el gait calibrado | 58 s |

GitHub no previsualiza los MP4 del repo: el enlace lo descarga. En la README raíz va como GIF a x4
(`docs/gifs/robot_real_gait_calibrado.gif`).
