# stair_climber_sim_sensors

Sensores simulados de Calleja. Convierten lo que mide Gazebo en **los mismos topics y mensajes que publican los
drivers del robot real**. Así los nodos de alto nivel (autonomía, detección de la contrahuella) funcionan igual en
simulación y en el robot, y solo cambia el launch:

| Sensor | Topic (sim y real) | En simulación | En el robot real |
|---|---|---|---|
| HC-SR04 | `/front_distance` (`sensor_msgs/Range`, frame `ultrasonic_link`, ≈ 15 Hz) | Gazebo (rejilla de rayos) + `hc_sr04_sim` (este paquete) | `stair_climber_sensors`, nodo `hc_sr04` (GPIO de la Raspberry) |
| Raspberry Pi Camera v1.3 | `/camera/image_raw`, `/camera/camera_info` (frame `camera_optical_frame`) | Cámara de Gazebo + bridge (no hace falta nodo) | `camera_ros` (libcamera) |

- **Simulación:** `ros2 launch stair_climber_bringup simulation.launch.py` (con `sensors:=false` no se lanza este nodo).
- **Robot real:** `ros2 launch stair_climber_bringup robot_sensors.launch.py`.

Los nodos de alto nivel **solo** deben usar estos topics, nunca `/ultrasonic/sim_points`, que es interno de la
simulación.

## Uso

```bash
# Normalmente lo lanza simulation.launch.py. A mano (con la simulación ya en marcha):
ros2 launch stair_climber_sim_sensors sim_sensors.launch.py
ros2 topic echo /front_distance --field range     # distancia en metros (+inf: nada delante; -inf: < 2 cm)
```

## `hc_sr04_sim`

Entrada: `/ultrasonic/sim_points` (`sensor_msgs/PointCloud2`). Es una rejilla de 15 × 15 rayos que cubre el cono
del sensor, generada por un `gpu_lidar` de Gazebo a 15 Hz (`stair_climber_description/urdf/sensors.urdf.xacro`).
Salida: `/front_distance` (`sensor_msgs/Range`).

Cada nube de puntos es una medida:

1. **Cono:** solo cuentan los rayos dentro de los 15° del datasheet.
2. **Eco según el ángulo de incidencia:** un rayo solo da eco si choca con la superficie cerca de su normal
   (`max_incidence_deg`). La normal se estima con los impactos de los rayos vecinos de la rejilla.
   - Por qué: el ultrasonido se refleja "de rebote" en superficies lisas. Un suelo liso visto de forma rasante
     devuelve el sonido hacia delante y no hacia el sensor. El datasheet pide superficies planas, lisas y de al
     menos 0.5 m².
   - El sensor está a ≈ 19 mm de la base de la cabeza: con un cono de 15°, un raycast puro vería siempre el suelo a
     ≤ 14 cm.
3. **Primer eco:** la distancia es la del rayo aceptado más cercano, más ruido gaussiano.
4. **Igual que el nodo real:** < 2 cm → `-inf`; sin eco hasta 4 m → `+inf`; mediana de las 5 últimas medidas;
   `radiation_type` ULTRASOUND, `field_of_view` 0.2618, `min_range` 0.02, `max_range` 4.0, `variance` 0.

Diferencia con el robot real: el nodo real no publica si el sensor no contesta (fallo de cableado); el simulado
siempre contesta.

### Parámetros (`config/hc_sr04_sim.yaml`)

| Parámetro | Valor | Origen |
|---|---|---|
| `input_topic` / `output_topic` | `ultrasonic/sim_points` / `front_distance` | — |
| `frame_id` | `ultrasonic_link` | Igual que el nodo real |
| `field_of_view` | 0.2618 rad (15°) | Datasheet (Elecfreaks HC-SR04) |
| `min_range` / `max_range` | 0.02 / 4.0 m | Datasheet |
| `median_window` | 5 | Igual que el nodo real |
| `max_incidence_deg` | 35° | **Estimado**: validar con el sensor real (ver abajo) |
| `noise_stddev` | 0.003 m | **Estimado**: el datasheet dice que la precisión "puede llegar a 3 mm" |

La frecuencia (15 Hz) la fija el sensor de Gazebo (`update_rate`). Es la misma que la del nodo real, y cumple los
> 60 ms entre medidas que pide el datasheet.

### Resultados en Gazebo (2026-12-13)

| Prueba | Resultado |
|---|---|
| Robot recto frente a la contrahuella del Lab III, a 3 distancias | 0.168 / 0.267 / 0.368 m, estable (±2 mm), 15.3 Hz |
| Suelo libre delante, parado y gateando | `+inf` en todas las medidas: el suelo no da eco |
| Robot 21° morro abajo (postura inicial sin locomoción) | `+inf`: los rayos tocan el suelo a 61-76° de incidencia y se descartan. Un raycast puro mediría 4-8 cm |

### Pendiente de validar con el sensor real

- **Suelo:** con el robot en el suelo de la prueba y nada delante, el real debería dar `+inf` como el simulado. Si
  ve el suelo, bajar `max_incidence_deg` no basta: habría que modelar el suelo, o subir/inclinar el sensor.
- **Ángulo máximo:** medir una pared girando el robot (0°, 15°, 30°, 45°) para ajustar `max_incidence_deg`.
- **Ruido:** desviación de 50 medidas a 20 cm de la contrahuella, para ajustar `noise_stddev`.

## Dependencias

`rclcpp`, `sensor_msgs`. En ejecución: Gazebo con el robot de `stair_climber_description` y el bridge de
`stair_climber_bringup`.
