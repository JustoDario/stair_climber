# stair_climber_leds

**LEDs de estado** de Calleja en la Raspberry Pi 3B: verde, rojo y azul dicen qué hace el robot y, sobre todo, qué
falla, para depurar sin pantalla. El nodo **`status_leds`** solo **muestra**:

- lo que comprueba **`robot_supervisor`** ([`stair_climber_supervisor`](../stair_climber_supervisor/README.md)),
  por `/diagnostics`;
- lo que está haciendo el **controller**, por `/calleja/behavior_state` (contrato en
  [`docs/estado_robot`](../docs/estado_robot/README.md); también lee `/stairclimber_vision/state` y
  `/stairclimber_simple/state`).

Tiene su propio driver de GPIO (`libgpiod` v1) y nunca manda nada al robot.

| Archivo | Qué es |
|---|---|
| `src/status_leds_node.cpp` | Nodo: lee los topics cada 0.25 s y actualiza los LEDs cada 20 ms |
| `include/stair_climber_leds/status_leds_logic.hpp` | Qué combinación toca en cada caso y los patrones (sin ROS, con test) |
| `src/led_output.cpp` | Un LED en una línea GPIO (apagado al crearlo y al cerrar el nodo) |
| `config/status_leds.yaml` | Pines, tiempos y topics del controller |
| `test/test_status_leds_logic.cpp` | gtest de la lógica (corre en la CI, no necesita la Pi) |

## Cableado y uso

330 Ω en cada LED, patas − a GND (pin 39): **verde GPIO27 (pin 13)**, **rojo GPIO22 (pin 15)**, **azul GPIO5
(pin 29)** (`docs/cableado` lo llama amarillo, pero el LED montado es azul; Juan, 2026-12-17).

**En la Pi no se lanza a mano:** el servicio `calleja-status` (lo instala `stair_climber_bringup/robot/install.sh`)
arranca `robot_supervisor` y `status_leds` en cada encendido de la Pi, con o sin robot, y los reinicia si se caen.
`calleja leds` dice su estado, `calleja leds log -f` muestra el log (cada cambio de LEDs, con su código) y
`calleja leds restart` los reinicia. Ver [`robot/README.md`](../stair_climber_bringup/robot/README.md).

A mano (en un PC, o en la Pi con el servicio parado):

```bash
ros2 launch stair_climber_supervisor robot_supervisor.launch.py
ros2 launch stair_climber_leds status_leds.launch.py
```

No lanzar a la vez que `hc_sr04.launch.py leds:=true` (de `stair_climber_sensors`): usan GPIO22/27 y el segundo
en arrancar falla ("cannot request output line"). Cada cambio se escribe en el log con su código
(`[L04] listo, ...`).

- **Verde:** todo bien / en marcha. **Rojo:** algo para el robot o hay que mirarlo (nunca si todo va bien).
  **Azul:** información extra (red, actividad, peldaños, motivo del fallo).

## Patrones

| Patrón | Cómo es |
|---|---|
| fijo | encendido todo el rato |
| lento | 1 Hz (0.5 s / 0.5 s) |
| rápido | 4 Hz (0.125 s / 0.125 s) |
| alternando | como lento, pero encendido cuando el verde está apagado |
| N× | N parpadeos de 0.25 s y una pausa de 1.5 s, en bucle (se cuentan) |
| latido | dos destellos cortos (0.1 s) seguidos y una pausa, cada 1.5 s, como un latido. Solo el azul, solo para la red de rescate |
| aviso k | k destellos rojos de 0.1 s al principio de cada periodo de 2 s, encima de lo que haya |

Si pasan varias cosas a la vez manda la primera: error (E) → estado del controller (D) → arranque → reposo (B).
Los avisos (F) se suman a cualquiera.

## A. Encendido

| # | Verde | Rojo | Azul | Significa |
|---|---|---|---|---|
| L01 | — | — | — | El nodo no corre (al cerrarse apaga los LEDs). ¿La Pi está encendida? (LED de la placa) |
| L02 | V → R → A, 0.3 s cada uno, dos vueltas | | | Prueba de LEDs. Si uno no se enciende: ese LED, su resistencia o su pin |
| L03 | — | — | lento | Arrancando: el supervisor dice "esperando" (STALE) algo, o aún no ha llegado `/diagnostics` |

## B0. Robot parado (solo con el servicio `calleja-status`)

Con el robot parado (`calleja stop`, o sin arrancar desde que se encendió la Pi) el verde va apagado y el azul dice la
red, igual que en B. Si los tres LEDs están apagados, ni siquiera corre el servicio (ver L01).

| # | Verde | Rojo | Azul | Significa | De dónde sale |
|---|---|---|---|---|---|
| L10 | — | — | fijo | Robot parado, Pi **conectada**: `ssh root@calleja` | `calleja/robot` = parado, Wi-Fi + Tailscale |
| L11 | — | — | lento | Robot parado, Wi-Fi sin Tailscale: solo desde la misma red | `calleja/tailscale` sin `ip` |
| L12 | — | — | rápido | Robot parado, **sin conexión** (sin Wi-Fi): no se puede entrar por SSH | `calleja/wifi` sin `ip` |
| L08 | rápido | — | rápido | **Pi ocupada: compilando** (`calleja build`). No arranca el robot hasta que acabe | `calleja/actividad` |
| L20 | — | — | **latido** | Robot parado, Pi en su **red de rescate `Calleja-AP`**: portátil a esa red y `ssh root@10.42.0.1` | `calleja/wifi` con `ap` = `si` |

## B. Reposo (robot en marcha, sin controller)

| # | Verde | Rojo | Azul | Significa | De dónde sale |
|---|---|---|---|---|---|
| L04 | fijo | — | fijo | Listo y **conectado**: `ssh root@calleja` | `calleja/wifi` y `calleja/tailscale` con `ip` |
| L05 | fijo | — | lento | Listo, Wi-Fi sin Tailscale: solo desde la misma red | `calleja/tailscale` sin `ip` |
| L06 | fijo | — | rápido | Listo, **sin Wi-Fi** (el robot funciona igual) | `calleja/wifi` sin `ip` |
| L07 | lento | — | rápido | Movimiento manual (teleop) sin controller | `/cmd_vel` ≠ 0 en el último segundo |
| L21 | fijo | — | **latido** | Listo, Pi en su **red de rescate `Calleja-AP`** (`ssh root@10.42.0.1`, GUIs con `robot_ip:=10.42.0.1`) | `calleja/wifi` con `ap` = `si` |

## D. Controller en marcha

| # | Verde | Rojo | Azul | Estado (`"ESTADO: motivo"`) |
|---|---|---|---|---|
| L13 | rápido | — | — | `WAIT_START` |
| L14 | lento | — | — | Cualquier otro: avanzar, retroceder (`APPROACH`, `BACKOFF`, `SIDESTEP`...) |
| L15 | lento | — | alternando | Girar: nombre con `TURN`, `ALIGN` o `LOOK`, que empiece por `FACE`, o `CORRECT` |
| L16 | lento | — | fijo | `MEASURE` |
| L17 | rápido | — | fijo | Empieza por `CLIMB` (`CLIMB`, `CLIMB_WAIT`) |
| L09 | — | lento | — | `STOPPED` (parado por el usuario) |
| L18 | fijo | — | N× | `DONE` / `DONE(n)`: N = peldaños subidos |
| L19 | — | fijo | N× | `FAILED` / `FAILED(n)`: N = motivo |

| N (L19) | Motivo |
|---|---|
| 1 | Obstáculo: no lo encuentra o no puede retroceder |
| 2 | Lado bloqueado |
| 3 | No consigue rodear el tubo |
| 4 | Contrahuella: no la alcanza o no la ve |
| 5 | Subida (emote) |
| 6 | Huella |
| 7 | Otro / sin código |
| 8-9 | Libres para controllers nuevos |

Sin `(n)`, el número sale del texto de `stairclimber_vision` / `stairclimber_simple` (`failed_code()`).

## E. Errores (rojo N×, verde y azul apagados)

| N | Qué falla | De dónde sale | Qué mirar |
|---|---|---|---|
| 1 | HC-SR04 | `calleja/sonar` en ERROR | `hc_sr04_probe`, divisor del ECHO, 5 V en el pin 2 |
| 2 | Servos / PCA9685 | `calleja/servos` en ERROR | `i2cdetect -y 1` → `40`; UBEC a 5 V |
| 3 | Locomoción | `calleja/locomocion` en ERROR | `ros2 action list`, `ros2 node list` |
| 4 | Cámara (antes de arrancar el controller) | `calleja/camara` en ERROR | `cam -l` → `ov5647` |
| 5 | **El supervisor no corre** | `/diagnostics` sin mensajes > 3 s (tras 10 s de margen) | `calleja leds log` (servicio `calleja-status`) |
| 6 | **El robot se ha caído**: `calleja-robot` terminó sin un `calleja stop` | `calleja/robot` en ERROR | `calleja logs`; `calleja stop` borra el aviso |

El detalle de cada error está en `ros2 topic echo /robot_status`.

## F. Avisos (no paran nada)

| k | Aviso | De dónde sale |
|---|---|---|
| 1 | Bajo voltaje en la Pi. **Desactivado** (Justo, 2026-12-17: salía con la batería cargada); queda libre | `calleja/alimentacion` (desactivada en el supervisor) |
| 2 | CPU > 80 °C | `calleja/temperatura` |
| 3 | Controller en marcha sin cámara (sigue solo con el sonar) | `calleja/camara` no OK |
| 4 | Otro aviso del supervisor: nodo caído, error en `/rosout`, CPU, memoria, disco, visión | `ros2 topic echo /robot_status` |

## Pendiente

- **Botón de inicio/parada (GPIO17)**: cuenta atrás, parada, modo diagnóstico, apagado seguro. Los controllers ya
  pueden publicar `STOPPED` (L09).
- Sin probar en la Pi (2026-12-17): solo la lógica, con el test.

## Instalación y tests

```bash
cd ~/calleja_ws && source /opt/ros/jazzy/setup.bash
MAKEFLAGS=-j1 colcon build --symlink-install --parallel-workers 1 --packages-select stair_climber_leds
colcon test --packages-select stair_climber_leds && colcon test-result --verbose
```

Dependencias: `rclcpp`, `diagnostic_msgs`, `std_msgs`, `geometry_msgs`, `libgpiod-dev` (v1), `pkg-config` (ya
instaladas en la Pi para `stair_climber_sensors`).
