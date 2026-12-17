# stair_climber_leds

**LEDs de estado** de Calleja en la Raspberry Pi 3B: verde, rojo y azul dicen qué hace el robot y, sobre todo, qué
falla, para depurar sin pantalla. Paquete aparte, con su propio driver de GPIO (`libgpiod` v1): no depende de
ningún otro paquete del repo, solo lee topics, el grafo de ROS y unos archivos de `/sys`, y nunca manda nada al
robot.

| Archivo | Qué es |
|---|---|
| `src/status_leds_node.cpp` | Nodo `status_leds`: hace las comprobaciones cada 0.5 s y actualiza los LEDs cada 20 ms |
| `include/stair_climber_leds/status_leds_logic.hpp` | Qué combinación toca en cada caso y la temporización de los patrones (sin ROS, con test) |
| `src/led_output.cpp` | Un LED en una línea GPIO (apagado al crearlo y al cerrar el nodo) |
| `config/status_leds.yaml` | Pines y tiempos |
| `launch/status_leds.launch.py` | Argumentos `sonar`, `servos`, `behavior` |
| `test/test_status_leds_logic.cpp` | gtest de la lógica (corre en la CI, no necesita la Pi) |

## Cableado y uso

LEDs de la cabeza (330 Ω cada uno, patas − a GND pin 39): **verde GPIO27 (pin 13)**, **rojo GPIO22 (pin 15)** y
**azul GPIO5 (pin 29)**; `docs/cableado` lo llama amarillo, pero el LED montado es azul (Juan, 2026-12-17).

- **Verde:** todo bien / el robot está en marcha.
- **Rojo:** algo para el robot o hay que mirarlo. Nunca se enciende si todo va bien.
- **Azul:** información extra: la red (en reposo), qué está haciendo (en marcha), los peldaños subidos o el motivo
  del fallo.

```bash
# En la Pi, con robot.launch.py en marcha (otra terminal)
ros2 launch stair_climber_leds status_leds.launch.py                     # autonomía con cámara (vision)
ros2 launch stair_climber_leds status_leds.launch.py behavior:=simple    # sin cámara
ros2 launch stair_climber_leds status_leds.launch.py sonar:=false        # robot.launch.py sensors:=false (teleop)
ros2 launch stair_climber_leds status_leds.launch.py servos:=false behavior:=none   # solo el HC-SR04 en banco
```

No lanzar a la vez con `hc_sr04.launch.py leds:=true` (de `stair_climber_sensors`): los dos usan GPIO22/27 y el segundo en arrancar falla
("cannot request output line"). Cada cambio de combinación se escribe en el log con su código (`[L04] listo, ...`),
así que `ros2 launch ...` sirve también para leer qué significa lo que se ve.

## Patrones

| Patrón | Cómo es |
|---|---|
| fijo | encendido todo el rato |
| lento | 1 Hz (0.5 s / 0.5 s) |
| rápido | 4 Hz (0.125 s / 0.125 s) |
| alternando | como lento, pero encendido cuando el verde está apagado |
| N× | N parpadeos de 0.25 s y una pausa de 1.5 s, en bucle (se cuentan) |
| aviso k | k destellos rojos de 0.1 s al principio de cada periodo de 2 s, encima de lo que haya |

Si pasan varias cosas a la vez manda la primera de la lista: error de hardware (E) → estado del manager (D) →
reposo (B). Los avisos (F) se suman a cualquiera.

## A. Encendido

| # | Verde | Rojo | Azul | Significa |
|---|---|---|---|---|
| L01 | — | — | — | El nodo no está corriendo (al cerrarse apaga los LEDs). Mirar el LED de la placa: ¿la Pi está encendida? |
| L02 | V → R → A, 0.3 s cada uno, dos vueltas | | | Prueba de LEDs al arrancar el nodo. Si uno no se enciende: ese LED, su resistencia o su pin |
| L03 | — | — | lento | Arrancando: falta algo de la sección E (máx. `startup_timeout_s`, 60 s; después, su código) |

## B. Reposo (sin manager en marcha)

| # | Verde | Rojo | Azul | Significa | De dónde sale |
|---|---|---|---|---|---|
| L04 | fijo | — | fijo | Listo y **conectado**: Wi-Fi y Tailscale, se entra con `ssh root@calleja` | `/sys/class/net/wlan0/operstate` = `up` y `tailscale0` con IPv4 |
| L05 | fijo | — | lento | Listo, Wi-Fi sin Tailscale: solo se entra desde la misma red | `tailscale0` sin IPv4 (`tailscale status`) |
| L06 | fijo | — | rápido | Listo, **sin Wi-Fi**: no se puede entrar (el robot funciona igual) | `wlan0` no está `up` (`journalctl -u calleja-netwatch`) |
| L07 | lento | — | rápido | Movimiento manual (teleop) sin el manager | `/cmd_vel` ≠ 0 en el último segundo |

## D. En marcha (estado del manager)

Lee `/stairclimber_vision/state` y `/stairclimber_simple/state` (`"ESTADO: motivo"`). Si el manager se cierra,
vuelve a reposo.

| # | Verde | Rojo | Azul | Estados |
|---|---|---|---|---|
| L13 | rápido | — | — | `WAIT_START` |
| L14 | lento | — | — | Avanzar o retroceder: `APPROACH`, `BACKOFF`, `SIDESTEP`, `ON_TREAD`, `APPROACH_OBSTACLE`, `AVOID_BACKOFF`, `AVOID_SIDESTEP`, `AVOID_FORWARD`, `APPROACH_STEP` |
| L15 | lento | — | alternando | Girar: `TURN_AWAY`, `FACE_STAIRS`, `CORRECT`, `ALIGN_*`, `AVOID_TURN_AWAY`, `AVOID_FACE_STAIRS`, `AVOID_LOOK`, `AVOID_LOOK_BACK` |
| L16 | lento | — | fijo | `MEASURE` (parado, mirando con la cámara) |
| L17 | rápido | — | fijo | `CLIMB_WAIT`, `CLIMB` (subiendo un peldaño, ≈ 2 min) |
| L18 | fijo | — | N× | `DONE`: N = peldaños subidos (primer número del motivo) |
| L19 | — | fijo | N× | `FAILED`: N = motivo (tabla de abajo) |

| N (L19) | Motivo | Texto en `~/state` |
|---|---|---|
| 1 | Obstáculo | `no obstacle found`, `could not back off ...` |
| 2 | Lado bloqueado | `... cannot go around`, `something in the way while going to the side` |
| 3 | No consigue rodear el tubo | `still too close to the obstacle ...`, `still in front of the obstacle ...` |
| 4 | Contrahuella | `riser not reached`, `no riser in front` |
| 5 | Subida (emote) | cualquier motivo con `emote` |
| 6 | Huella | `could not move onto the tread` |
| 7 | Otro | cualquier otro texto |

## E. Errores (rojo N×, verde y azul apagados)

| N | Qué falla | Cómo lo detecta | Qué mirar |
|---|---|---|---|
| 1 | HC-SR04 | `/front_distance` sin mensajes > 0.5 s | `hc_sr04_probe`, divisor del ECHO, 5 V en el pin 2 |
| 2 | Servos / PCA9685 | `/joint_states` sin mensajes > 1 s (sin driver activo no hay broadcaster) | `i2cdetect -y 1` → `40`; UBEC a 5 V; log `Activated: 6 servos` |
| 3 | Locomoción | nadie suscrito a `/cmd_vel` o no existe la acción `/stair_climber/execute_emote` | `ros2 action list`, `ros2 node list` |
| 4 | Cámara (solo `behavior:=vision`, antes de arrancar) | `/camera/camera_info` sin mensajes > 2 s (llega con cada imagen y es pequeño) | `cam -l` → `ov5647`; `source ~/libcamera_ws/setup.bash` |

Lo que no se pide (`sonar:=false`, `servos:=false`, `behavior:=simple|none`) nunca da error.

## F. Avisos (no paran nada)

| k | Aviso | De dónde sale |
|---|---|---|
| 1 | Bajo voltaje en la Pi (pista de batería baja) | `/sys/class/hwmon/*/in0_lcrit_alarm` del hwmon `rpi_volt` |
| 2 | CPU > 80 °C | `/sys/class/thermal/thermal_zone0/temp` |
| 3 | En marcha sin cámara o sin visión (el manager sigue solo con el sonar) | `/camera/camera_info` o `/vision/stairs/angle` sin mensajes (solo `behavior:=vision`) |

## Pendiente

- **Botón de inicio/parada (GPIO17)** y lo que depende de él (cuenta atrás, parada, modo diagnóstico, apagado
  seguro, botón atascado; filas L08-L12, E6 y E7 de la tabla de diseño). Necesita que el manager espere la orden
  de inicio: de momento no se toca.
- No hay ningún dato de la batería de los servos: solo el bajo voltaje de la propia Pi (aviso 1).
- Los motivos de `FAILED` se sacan del texto de `~/state`: si cambian los textos del manager, revisar
  `failed_code()` en `status_leds_logic.hpp` (lo comprueba el test).
- Sin probar en la Pi (2026-12-17): solo la lógica, con el test.

## Instalación (en la Pi)

```bash
cd ~/calleja_ws && source /opt/ros/jazzy/setup.bash
MAKEFLAGS=-j1 colcon build --symlink-install --parallel-workers 1 --packages-select stair_climber_leds
source install/setup.bash
```

Dependencias: `rclcpp`, `sensor_msgs`, `std_msgs`, `geometry_msgs`, `libgpiod-dev` (v1), `pkg-config` (las
mismas que `stair_climber_sensors`, ya instaladas en la Pi).

## Tests

```bash
colcon test --packages-select stair_climber_leds && colcon test-result --verbose
```

Comprueba los patrones (cuenta los parpadeos de cada código), la lectura de los mensajes del manager y qué
combinación sale en cada caso.
