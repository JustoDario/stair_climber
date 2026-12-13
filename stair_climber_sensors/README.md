# stair_climber_sensors

Sensores de Calleja que corren en la Raspberry Pi 3B. De momento, el **HC-SR04** (tarea 5): lee la distancia
frontal por GPIO con `libgpiod` y la publica como `sensor_msgs/msg/Range` en `/front_distance`, para el
orquestador (tarea 8). La simulación (tarea 7) debe publicar el mismo topic, tipo y frame (regla 4.3).

Guía rápida en PDF (uso, mensaje publicado, nodo y driver): [`doc/HC-SR04_guia_rapida.pdf`](doc/HC-SR04_guia_rapida.pdf).

```
HC-SR04 ──GPIO23/24──► hc_sr04_node ──► /front_distance ──► front_distance_monitor (log + LEDs, prueba)
          (driver GPIO:            (sensor_msgs/Range,  └──► orquestador (tarea 8)
           src/gpio.cpp)            ~15 Hz)
```

| Ejecutable | Qué hace |
|---|---|
| `hc_sr04_node` | Mide con el **driver GPIO** (`src/gpio.cpp`, clase `HcSr04Gpio`) y publica `/front_distance` |
| `front_distance_monitor` | **Lee** `/front_distance`: escribe la distancia en el log, enciende los LEDs (opcional) y avisa si dejan de llegar datos. Es el ejemplo de cómo debe leer el topic el orquestador |
| `hc_sr04_probe` | Prueba del cableado **sin ROS** (usa el mismo driver) |
| `range_stats.py` | Media y desviación de N lecturas, para la tabla de ensayos |

Por qué el lector va **fuera** del nodo del sensor: el nodo del sensor solo mide y publica, igual que hará el
sensor simulado de la tarea 7. Todo lo que use la distancia (el monitor, el orquestador) se suscribe al topic y
funciona igual en simulación y en el robot real. Además, los LEDs son de la interfaz de inicio/parada: no deben
depender del nodo del sensor.

## Cableado

Pines del esquema eléctrico (`esquema_conexiones`, versión del 9-dic-2026). Numeración BCM = offset de la
línea en `gpiochip0`.

| HC-SR04 | Pi (pin físico) | Notas |
|---|---|---|
| VCC | 5V (pin 2) | El sensor necesita 5 V [V: datasheet] |
| GND | GND (pin 14) | |
| Trig | GPIO23 (pin 16) | Directo. [H] El HC-SR04 suele aceptar 3.3 V como nivel alto; comprobarlo con el nuestro (si el probe da "NO ECHO" con todo bien cableado, es lo primero que mirar) |
| Echo | GPIO24 (pin 18) **a través del divisor** | **Nunca directo**: el ECHO sale a 5 V y el GPIO de la Pi es de 3.3 V |

Divisor de tensión del ECHO:

```
Echo (5 V) ──[ 1 kΩ ]──┬──► GPIO24 (pin 18)
                       │
                    [ 2 kΩ ]
                       │
                      GND
```

`V_GPIO = 5 V · 2 kΩ / (1 kΩ + 2 kΩ) = 3.33 V`. Si no hay de 2 kΩ, valen **dos de 1 kΩ en serie**. No usar
una relación que dé más de 3.3 V (p. ej. 1 kΩ + 2.2 kΩ da 3.44 V).

LEDs de la prueba en banco (opcional, `leds:=true`, los maneja `front_distance_monitor`), con los pines del
esquema: GPIO22 (pin 15) → 330 Ω → LED rojo, GPIO27 (pin 13) → 330 Ω → LED verde, patas cortas (−) a GND
(pin 39). Esos pines son de la interfaz de inicio/parada: en el robot no se lanzan con `leds:=true`.

## Instalación (en la Raspberry, Ubuntu 24.04 + ROS 2 Jazzy)

```bash
cd ~/calleja_ws
rosdep install --from-paths src/stair_climber/stair_climber_sensors --ignore-src -y   # instala libgpiod-dev
colcon build --packages-select stair_climber_sensors
source install/setup.bash
```

Si tu `colcon` no tiene `--packages-select`, usa `MAKEFLAGS=-j1 colcon build` a secas.

**Sin red en la Pi:** los `.deb` de `libgpiod` (Ubuntu 24.04, arm64) se pueden copiar en la partición `system-boot`
de la SD desde otro PC (en la Pi queda en `/boot/firmware`) e instalar con `sudo dpkg -i /boot/firmware/arm64/*.deb`.
Para que ROS 2 solo hable dentro de la Pi: `export ROS_AUTOMATIC_DISCOVERY_RANGE=LOCALHOST` (en `~/.bashrc`).

Usa la API **v1** de libgpiod (1.6.3 en Ubuntu 24.04 y en Raspberry Pi OS Bookworm). Con libgpiod 2.x
(distribuciones más nuevas) el CMake da un error claro: la API v2 es distinta.

### Permisos

Sin root, el usuario necesita acceso a `/dev/gpiochip0`:

```bash
ls -l /dev/gpiochip0                 # mira el grupo (en Ubuntu para Raspberry suele ser dialout)
sudo usermod -aG <grupo> $USER       # y cerrar sesión / volver a entrar
```

## Uso

**El HC-SR04 necesita 5 V en VCC** (a 3.3 V no responde: el probe da `NO ECHO`, comprobado el 2026-12-12). Por eso
el divisor del ECHO es obligatorio antes de conectarlo al pin 18.

```bash
# 1) Comprobar el cableado sin ROS: una lectura cada 100 ms (Ctrl+C para salir)
ros2 run stair_climber_sensors hc_sr04_probe            # TRIG 23, ECHO 24, gpiochip0
ros2 run stair_climber_sensors hc_sr04_probe 23 24 gpiochip0

# 2) Nodo del sensor (en el robot, solo esto)
ros2 launch stair_climber_sensors hc_sr04.launch.py
# Sensor + lector que escribe la distancia
ros2 launch stair_climber_sensors hc_sr04.launch.py monitor:=true
# Sensor + lector con LEDs (prueba en banco): rojo < 20 cm, verde si no, rojo parpadeando si no llegan datos
ros2 launch stair_climber_sensors hc_sr04.launch.py leds:=true
# Solo el lector (p. ej. con la simulación)
ros2 run stair_climber_sensors front_distance_monitor

# 3) Ver la distancia
ros2 topic echo /front_distance --field range
ros2 topic hz /front_distance

# 4) Estadística de N lecturas (para la tabla de ensayos)
ros2 run stair_climber_sensors range_stats.py 50
```

## Topic

| Topic | Tipo | QoS | Contenido |
|---|---|---|---|
| `/front_distance` | `sensor_msgs/msg/Range` | reliable, depth 10 | `range` en m (mediana de las últimas lecturas), `radiation_type = ULTRASOUND`, `header.frame_id = ultrasonic_link` |

- Más cerca de `min_range`: `range = -inf`. Nada dentro de `max_range`: `range = +inf` (definición del mensaje).
- Si el sensor no responde (sin alimentación, cable suelto) **no se publica nada** y sale un aviso cada 2 s. Quien
  use el topic debe tratar la falta de mensajes (timeout) como fallo del sensor.

El mensaje `sensor_msgs/msg/Range` tiene estos campos (`ros2 interface show sensor_msgs/msg/Range`):

| Campo | Tipo | Valor |
|---|---|---|
| `header.stamp` / `header.frame_id` | tiempo / texto | hora de la medida / `ultrasonic_link` |
| `radiation_type` | uint8 | 0 = `ULTRASOUND` |
| `field_of_view` | float32 (rad) | 0.2618 |
| `min_range` / `max_range` | float32 (m) | 0.02 / 4.0 |
| `range` | float32 (m) | la distancia; `-inf` / `+inf` fuera de rango |

## Parámetros de `hc_sr04` (`config/hc_sr04.yaml`)

| Parámetro | Defecto | Origen / notas |
|---|---|---|
| `gpio_chip` | `gpiochip0` | Chip del GPIO de la cabecera en la Pi 3B |
| `trig_gpio` / `echo_gpio` | 23 / 24 | Esquema eléctrico |
| `rate_hz` | 15.0 | Máx. 16.7: ≥ 60 ms entre disparos [V: datasheet] |
| `median_window` | 5 | Filtro de mediana [R: tareas.pdf, 3-5 muestras] |
| `speed_of_sound` | 343.0 m/s | Aire a ≈ 20 °C |
| `min_range` / `max_range` | 0.02 / 4.0 m | [V: datasheet]; el alcance útil real sale de la prueba |
| `field_of_view` | 0.2618 rad | 15° [V: datasheet] |
| `frame_id` | `ultrasonic_link` | A acordar con la tarea 7 (link del sensor en el URDF) |

## Parámetros de `front_distance_monitor`

| Parámetro | Defecto | Notas |
|---|---|---|
| `near_distance` | 0.20 m | Por debajo: `[NEAR]` y LED rojo |
| `timeout` | 0.5 s | Sin mensajes durante este tiempo = fallo del sensor (LED rojo parpadea) |
| `print_period` | 0.5 s | Cada cuánto escribe la distancia |
| `gpio_chip` | `gpiochip0` | |
| `led_near_gpio` / `led_far_gpio` | -1 / -1 | -1 = sin LEDs. `leds:=true` en el launch los pone en 22 / 27 |

## Cómo mide

Pulso de 10 µs en TRIG; el ECHO se pone a 1 el tiempo que tarda el sonido en ir y volver:
`distancia = t · 343 m/s / 2`. El ancho del pulso se mide con las **marcas de tiempo del kernel** de los eventos
de flanco (subida y bajada) de `libgpiod`, no con un bucle del programa, así que no depende de la carga de la Pi.
Si el ECHO sigue a 1 pasado el tiempo de `max_range` (+2 ms), la lectura es `+inf`.

## Tests

```bash
colcon test --packages-select stair_climber_sensors && colcon test-result --verbose
```

`test/test_hc_sr04_math.cpp` (gtest) comprueba la conversión tiempo → distancia, los `±inf` y el filtro de
mediana. Corre en la CI (no necesita la Pi).

## Ensayo con distancias conocidas (robot real)

Sensor fijo y perpendicular a una pared lisa; distancia medida con cinta o calibre desde la cara de los
transductores. Para cada distancia: `ros2 run stair_climber_sensors range_stats.py 50`.

| Real (cm) | Media (cm) | Error (cm) | Desv. típica (cm) | Fuera de rango | Notas |
|---|---|---|---|---|---|
| 5 | | | | | |
| 10 | | | | | |
| 20 | | | | | |
| 50 | | | | | |
| 100 | | | | | |

Fecha, temperatura y montaje: _rellenar_. Registrar también el resumen en `docs/ensayos.md`.

## Dependencias

`rclcpp`, `sensor_msgs`, `libgpiod-dev` (v1), `pkg-config`; `rclpy` para `range_stats.py`.
