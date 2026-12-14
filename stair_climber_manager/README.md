# stair_climber_manager

Comportamiento de alto nivel de Calleja. Por ahora solo un nodo, `stairclimber_simple`, para la **prueba 2** (esquivar
el obstáculo y detectar la contrahuella) seguida de la **prueba 1** (subir peldaños).

Supone un **escenario fijo**:

- el robot arranca mirando a la escalera, con los casters a 20 cm de la primera contrahuella;
- delante tiene un obstáculo (de momento, un tubo de Ø 10 cm y 50 cm de alto, tamaño sin confirmar).

Usa solo el contrato de sensores del robot, así que el mismo nodo vale en simulación y en el robot real:

- **sensor:** el HC-SR04 (`/front_distance`);
- **movimiento:** el gateo (`/cmd_vel`) y el emote de subida (`climb_178`).

![Evasión del tubo y subida de 3 peldaños](../docs/gifs/autonomia_evasion_subida.gif)

[Vídeo completo (x8)](../docs/videos/calleja_autonomia_evasion_subida_x8.mp4).

- **Centro:** Gazebo.
- **Izquierda:** la cámara en RViz.
- **Derecha:** el modelo y el cono del HC-SR04 en RViz (`base_link` fijo).

## Uso

```bash
# Simulación completa: Gazebo + escalera del Lab III + tubo + gateo + stairclimber_simple
ros2 launch stair_climber_bringup autonomy_simulation.launch.py

# Solo el comportamiento, con la simulación ya lanzada
ros2 launch stair_climber_manager stairclimber_simple.launch.py use_sim_time:=true avoid_side:=right

# En el robot real (con stair_climber_bringup robot.launch.py en marcha; use_sim_time es false por defecto)
ros2 launch stair_climber_manager stairclimber_simple.launch.py

# Ver qué hace
ros2 topic echo /stairclimber_simple/state
```

Argumentos de `autonomy_simulation.launch.py`:

| Argumento | Por defecto | Qué hace |
|---|---|---|
| `obstacle_diameter` | `0.10` | Diámetro del tubo, en m (estimado) |
| `obstacle_height` | `0.50` | Altura del tubo, en m (estimado) |
| `obstacle_x` | `0.40` | Posición del tubo: centrado en los 20 cm libres |
| `obstacle_y` | `0.0` | Posición lateral del tubo |
| `obstacle_static` | `true` | Con `false`, el tubo pesa 0.5 kg y se mueve si el robot lo toca (sirve para comprobar la holgura) |
| `avoid_side` | `right` | Lado por el que rodea el tubo: `right` o `left` |
| `manager` | `true` | Con `false` no lanza el comportamiento |
| `gui` | `true` | Ventana de Gazebo |
| `x`, `y`, `yaw` | `0.242`, `0`, `0` | Pose inicial del robot |

## Qué hace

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
| `DONE` / `FAILED` | Robot parado. El motivo se publica en `~/state` | — |

### Por qué empieza la subida a 5 cm y no a 2 cm

- El HC-SR04 no mide por debajo de 2 cm (`-inf`). Los casters tocan la contrahuella cuando el sensor lee ≈ 1.8 cm.
- El emote ya hace la aproximación final y se cuadra contra la pared, así que basta con lanzarlo a unos centímetros.

## Topics y parámetros

| Topic | Tipo | Dirección |
|---|---|---|
| `/front_distance` | `sensor_msgs/Range` | Entrada: HC-SR04 real o simulado |
| `/cmd_vel` | `geometry_msgs/Twist` | Salida: el gateo (avanzar 0.05, retroceder −0.05, girar ±0.5) |
| `/stair_climber/execute_emote` | `lsrc_interfaces/action/ExecuteEmote` | Cliente: `climb_178` |
| `/stairclimber_simple/state` | `std_msgs/String` (transient local) | Salida: `ESTADO: motivo` |

- Parámetros en `config/stairclimber_simple.yaml`, cada uno con su origen.
- Tiempo: el nodo usa el reloj de ROS, así que en simulación sigue el reloj simulado.
- `forward_speed` (0.0105 m/s) y `spin_rate_dps` (5.0°/s) se midieron en Gazebo, incluido lo que el gait sigue
  moviéndose después de parar. **Hay que medirlos otra vez en el robot real.**

## Resultados en simulación (2026-12-13)

**Hechos verificados en Gazebo:**

| Ensayo | Resultado |
|---|---|
| Tubo de Ø 10 cm a x = 0.40 (centrado en los 20 cm), rodeando por la derecha | 3 ensayos completos: rodea el tubo y sube los 3 primeros peldaños del Lab III en los 3 |
| Mismo ensayo con el tubo dinámico (0.5 kg, `obstacle_static:=false`) | El tubo no se movió: el robot no lo tocó |

- **Holgura:** la distancia mínima de `base_link` al centro del tubo fue 0.18 m (el semiancho de las piernas es
  0.185 y el radio del tubo 0.05).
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

## Pendiente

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
