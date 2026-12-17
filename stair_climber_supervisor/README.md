# stair_climber_supervisor

Nodo **`robot_supervisor`**: vigila el **estado general** de Calleja y lo dice en un solo sitio. Si está corriendo,
la Pi está encendida y ROS funciona. Cada segundo comprueba los sensores, los servos, la locomoción, la red, la
salud de la Pi y ROS (nodos que desaparecen y errores en `/rosout`), y publica:

| Topic | Tipo | Qué es |
|---|---|---|
| `/diagnostics` | `diagnostic_msgs/msg/DiagnosticArray`, 1 Hz | Una entrada por comprobación (`calleja/sonar`, `calleja/wifi`...), con nivel, mensaje y valores |
| `/robot_status` | `std_msgs/msg/String`, transient local, solo al cambiar | Resumen en una línea: `OK`, o `ARRANCANDO: ... \| ERROR: sonar (...) \| AVISO: wifi (...)` |

Además escribe en el log **cada cambio** de cada comprobación (`[sonar] sin /front_distance desde hace 3.2 s`) y
del resumen. Solo lee: nunca manda nada al robot. `status_leds` ([`stair_climber_leds`](../stair_climber_leds/README.md))
muestra lo que dice con los LEDs. Qué tiene que publicar un controller: [`docs/estado_robot`](../docs/estado_robot/README.md).

```bash
# En la Pi, después de robot.launch.py
ros2 launch stair_climber_supervisor robot_supervisor.launch.py                     # autonomía con cámara
ros2 launch stair_climber_supervisor robot_supervisor.launch.py behavior:=simple    # sin cámara
ros2 launch stair_climber_supervisor robot_supervisor.launch.py sonar:=false        # robot.launch.py sensors:=false
ros2 launch stair_climber_supervisor robot_supervisor.launch.py servos:=false behavior:=none   # solo el HC-SR04

ros2 topic echo /robot_status
ros2 topic echo /diagnostics
```

## Comprobaciones

Niveles de `DiagnosticStatus`: **OK**, **WARN** (aviso), **ERROR** y **STALE** (aquí: "arrancando, todavía
esperando"; pasados `startup_timeout_s`, 60 s, se convierte en ERROR). Lo no requerido sale siempre OK
("no requerido").

| `calleja/...` | Qué mira | ERROR / WARN cuando |
|---|---|---|
| `sonar` | `/front_distance` | ERROR: sin mensajes > 0.5 s |
| `servos` | `/joint_states` (sin driver activo no hay broadcaster) | ERROR: sin mensajes > 1 s. Si además no existe `/dev/i2c-1`, lo dice |
| `locomocion` | alguien suscrito a `/cmd_vel` y la acción `/stair_climber/execute_emote` | ERROR: falta alguno |
| `camara` | `/camera/camera_info` (llega con cada imagen y es pequeño) | ERROR: sin mensajes > 2 s (solo `behavior:=vision`) |
| `vision` | `/vision/stairs/angle` | WARN: el nodo de visión existe pero no publica > 1 s. Si no está lanzado, OK (arranca con el manager) |
| `wifi` | `/sys/class/net/wlan0/operstate`, IP, señal de `/proc/net/wireless` | WARN: sin Wi-Fi o señal < −75 dBm. Valores `ip`, `senal_dbm` |
| `tailscale` | IPv4 de `tailscale0` | WARN: sin IP (Tailscale caído). Valor `ip` |
| `alimentacion` | `in0_lcrit_alarm` del hwmon `rpi_volt` | WARN: bajo voltaje en la Pi (pista de batería baja) |
| `temperatura` | `/sys/class/thermal/thermal_zone0/temp` | WARN: > 80 °C |
| `cpu` | `/proc/loadavg` | WARN: carga > 4 |
| `memoria` | `MemAvailable` de `/proc/meminfo` | WARN: < 100 MB |
| `disco` | espacio libre en `/` | WARN: < 500 MB |
| `nodos` | nodos de ROS que estaban y ya no están | WARN durante 60 s, con sus nombres (se ignoran `spawner*`, `_ros2cli*`...) |
| `errores_ros` | mensajes ERROR / FATAL en `/rosout` de cualquier nodo | WARN durante 30 s, con el último mensaje |

Todos los límites están en [`config/robot_supervisor.yaml`](config/robot_supervisor.yaml).

**Lo que no puede ver:** la batería de los servos (no hay sensor; solo el bajo voltaje de la propia Pi) y por qué
ha terminado un proceso de `ros2 launch` (el código de salida lo escribe `launch` en su terminal, no en ROS). Un
nodo que se cae sí se ve (`nodos`) y, si escribió un error antes, también (`errores_ros`).

## Instalación y tests

```bash
cd ~/calleja_ws && source /opt/ros/jazzy/setup.bash
MAKEFLAGS=-j1 colcon build --symlink-install --parallel-workers 1 --packages-select stair_climber_supervisor
colcon test --packages-select stair_climber_supervisor && colcon test-result --verbose
```

Dependencias: `rclcpp`, `diagnostic_msgs`, `rcl_interfaces`, `sensor_msgs`, `std_msgs` (todas vienen con ROS 2
Jazzy). El test (`test/test_checks.cpp`) comprueba los niveles, el resumen y la lectura de los archivos de `/proc`.
Sin probar en la Pi todavía (2026-12-17).
