# Robot real: de la Raspberry encendida a gatear con el teclado

<img src="../gifs/robot_real_gateo.gif" alt="Calleja gateando con teleop en el robot real" width="216">

Primer gateo del robot montado (2026-12-16, GIF a x4: retroceder, avanzar, girar a la derecha y a la izquierda; vídeos en [`docs/videos/`](../videos/README.md#robot-real)).

Guía paso a paso para poner en marcha Calleja con los servos reales. Los pasos van **en orden**: hasta que los
servos no están calibrados, el robot no debe arrancar con la locomoción.

| Paso | Qué | Dónde se explica |
|---|---|---|
| 0 | Red y SSH (`ssh root@calleja`) | [`docs/red_pi/`](../red_pi/README.md) |
| 1 | Workspace compilado en la Pi | [Abajo](#1-workspace-en-la-pi) |
| 2 | Permisos (I2C, GPIO) | [README raíz, "En la Raspberry Pi"](../../README.md#en-la-raspberry-pi-robot-real) |
| 3 | Cableado (potencia, PCA9685, sensores) | [`docs/cableado/`](../cableado/README.md) |
| 4 | **Calibrar los servos** (una vez, y cada vez que se desmonte un horn) | [Abajo](#4-calibrar-los-servos) |
| 5 | Instalar el lanzador `calleja` (una vez) y arrancar el robot | [Abajo](#5-arrancar-el-robot) |
| 6 | Teleoperar con el teclado | [Abajo](#6-teleoperar-con-el-teclado) |
| 7 | Sensores: HC-SR04 y cámara | [Abajo](#7-sensores) |

> **Seguridad.** Al arrancar, el driver manda **de golpe** todos los servos a su postura inicial (90° en la
> calibración, la postura de gateo con el robot completo), sin rampa. Antes de lanzar nada: robot sobre un soporte
> con las piernas en el aire (calibración) o en el suelo sujeto con la mano (primer arranque), y la mano cerca del
> interruptor de la batería.

## 1. Workspace en la Pi

Instalación completa en el [README raíz](../../README.md#en-la-raspberry-pi-robot-real). Con 1 GB de RAM la Pi
compila muy despacio y, si se compila todo a la vez, se queda sin memoria. Para el robot real sin visión basta con
estos paquetes (medido el 2026-12-16 en la Pi 3B: `lsrc_interfaces` 8 min, `lsrc_hardware` 2 min,
`stair_climber_bringup` 3 min; `lsrc_mov_control` es el más pesado):

```bash
cd ~/calleja_ws && source /opt/ros/jazzy/setup.bash
MAKEFLAGS=-j1 colcon build --symlink-install --parallel-workers 1 \
  --packages-select lsrc_interfaces lsrc_hardware lsrc_mov_control \
                    stair_climber_description stair_climber_locomotion stair_climber_bringup \
  --packages-ignore stair_climber_sim_sensors stair_climber_vision stair_climber_manager
```

- `--packages-ignore` hace falta porque `stair_climber_bringup` declara como dependencias los paquetes de la
  simulación y de la autonomía, y colcon se niega a compilarlo si no están compilados.
- Para la calibración basta con `lsrc_interfaces lsrc_hardware stair_climber_description stair_climber_bringup`.
- Si la compilación falla con `failed to create symbolic link ... Is a directory`, quedan restos de una compilación
  sin `--symlink-install`: borra `build/<paquete>` e `install/<paquete>` y vuelve a compilar.
- Dependencias de sistema (si no se usa `rosdep`): `sudo apt install qtbase5-dev i2c-tools libi2c-dev
  ros-jazzy-ros2-control ros-jazzy-ros2-controllers ros-jazzy-xacro ros-jazzy-teleop-twist-keyboard`.

**Actualizar el repo en la Pi.** Si el repo es privado, la Pi no puede hacer `git pull` sin credenciales. Se puede
empujar desde el portátil por SSH, sin dejar ninguna clave en la Pi (en la Pi, una vez:
`git -C ~/calleja_ws/src/stair_climber config receive.denyCurrentBranch updateInstead`):

```bash
# En el portátil, desde el repo
git push root@calleja:/root/calleja_ws/src/stair_climber main
```

## 4. Calibrar los servos

Va **después del cableado**: la GUI mueve cada servo por el canal de la PCA9685 que dice
[`servos.yaml`](../../stair_climber_description/config/servos.yaml). Si los servos están enchufados en otro orden,
primero se cambia el `channel` de cada joint en el YAML. Cableado actual (2026-12-16): **canales 0-2 pierna derecha
(cadera, fémur, tibia), 3-5 pierna izquierda**.

La Pi no tiene escritorio: la ventana se abre en el portátil con X11 por SSH y todo lo demás corre en la Pi:

```bash
# En el portátil
ssh -X root@calleja
# Ya dentro de la Pi
source ~/calleja_ws/install/setup.bash
ros2 launch stair_climber_bringup servo_calibration.launch.py
```

Otras formas (GUI en el portátil por ROS 2, o con una Arduino Mega en vez de la Pi): ver
[`stair_climber_bringup`](../../stair_climber_bringup/README.md#calibración-de-los-servos-robot-real).

### La secuencia, pantalla a pantalla

Capturas de la GUI (2026-12-16; hechas en el PC con `dry_run:=true`, la ventana es la misma que en la Pi).

**Inicio.** Arriba, en verde, **● Conectado al robot**: la GUI habla con el driver de los servos. Si sale en rojo,
el robot no está lanzado. Al abrirse, todos los servos se ponen a 90°. El botón rojo **PARAR** congela el
movimiento en cualquier momento.

![Inicio de la calibración](img/calibracion_00_bienvenida.png)

**1/4 Montaje.** El título dice qué servo es y en qué canal está. El servo está a 90°: se monta el horn para que la
pieza naranja quede como en la imagen (a la izquierda, el robot en perspectiva; a la derecha, mirando a lo largo del
eje). Si los dientes del eje no dejan ponerlo justo, se deja lo más cerca posible.

![Paso 1: montaje del horn](img/calibracion_01_montaje.png)

**2/4 Sentido de giro.** El servo va despacio de 90° a un ángulo mayor y vuelve rápido, en bucle. Si gira como la
flecha azul, **Sí**; si gira al revés, **No** (el servo queda marcado como `inverted`).

![Paso 2: sentido de giro](img/calibracion_02_sentido.png)

**3/4 Ajuste fino.** Con los botones de ±0.5° y ±2° se corrige hasta que la pieza queda exactamente como en la
imagen. Esa corrección es el `offset_rad` del servo. Si pasa de 10°, es mejor recolocar el horn un diente.

![Paso 3: ajuste fino del offset](img/calibracion_03_ajuste_fino.png)

**4/4 Recorrido.** Ya con la calibración aplicada, el joint va despacio a su límite mínimo y al máximo del URDF y
vuelve a 90°. Hay que comprobar que llega a las dos posiciones de la imagen sin chocar; si va a chocar, **PARAR** y
**Repetir este servo**.

![Paso 4: recorrido entre límites](img/calibracion_04_recorrido.png)

Los pasos 1-4 se repiten con los 6 servos.

**Resumen y guardar.** Tabla con el canal, el sentido y el offset de cada servo (en la captura, valores de ejemplo).
**Guardar en el YAML** escribe `offset_rad`, `inverted`, `calibrated: true` y la fecha en `servos.yaml` de la Pi.

![Resumen de la calibración](img/calibracion_05_resumen.png)

Después de guardar: copiar el YAML al portátil y subirlo al repo, porque es la calibración de **este** robot.

```bash
# En el portátil, desde el repo
scp root@calleja:/root/calleja_ws/src/stair_climber/stair_climber_description/config/servos.yaml \
    stair_climber_description/config/servos.yaml
```

## 5. Arrancar el robot

Con la calibración guardada, en una terminal SSH en la Pi, **siempre con el lanzador `calleja`** (instalado con
[`stair_climber_bringup/robot/install.sh`](../../stair_climber_bringup/robot/README.md)), nunca con `ros2 launch` a
mano. Impide los fallos del ensayo en la escalera del 2026-12-16: dos stacks de `ros2_control` a la vez, la cámara
colgada por cargar la libcamera de apt y la Pi saturada por el rosbag.

```bash
ssh root@calleja
calleja start                  # con cámara y HC-SR04; sin sensores: calleja start sensors:=false
calleja status                 # en cualquier momento
calleja stop                   # al acabar
```

Lanza `robot_state_publisher`, `ros2_control` con la PCA9685 (`lsrc_hardware`), `joint_state_broadcaster`,
`legs_controller` y la locomoción (`lsrc_mov_control` con la configuración de `stair_climber_locomotion`).

- `sensors:=false` no arranca la cámara ni el HC-SR04: así el gateo se prueba aunque los sensores aún no estén
  listos. Con los sensores hace falta la libcamera compilada en la Pi con
  [`build_libcamera_pi.sh`](../../stair_climber_bringup/tools/build_libcamera_pi.sh) (paso 1b del
  [README principal](../../README.md#en-la-raspberry-pi-robot-real); con la de ROS la cámara no da imágenes):
  `calleja` la carga la última y comprueba con `ldd` que es la que va a usar la cámara. La imagen se gira 180° en
  el sensor (`camera_orientation`), porque la cámara va boca abajo.
- Para comprobar el launch en un PC sin servos: `dry_run:=true`.
- Al activarse el driver, el log (`calleja logs`) dice `Activated: 6 servos on 1 board(s)` y los dos spawners terminan con
  `Configured and activated`.

## 6. Teleoperar con el teclado

**Opción A, recomendada: el teclado también en la Pi.** Una segunda terminal SSH:

```bash
ssh root@calleja
calleja teleop
```

Con el foco en esa terminal: `i` avanzar, `,` retroceder, `j`/`l` girar en el sitio, `k` parar. El gateo solo hace
esos 4 movimientos (`movements_enabled` en `stair_climber_locomotion.yaml`). Si deja de recibir comandos durante
0.6 s (`twist_timeout_s`), se para: si se cae el SSH, el robot se detiene solo. Así la red no forma parte del lazo
de control.

**Opción B: el teclado (o la autonomía) en el portátil, por ROS 2.** El portátil y la Pi tienen que verse por DDS:
mismo `ROS_DOMAIN_ID`, sin `ROS_LOCALHOST_ONLY=1` y con `ROS_AUTOMATIC_DISCOVERY_RANGE=SUBNET`. En la red del taller
**el descubrimiento por multicast no funciona** entre la Pi (SSID `Robotech`, 2.4 GHz) y un portátil en
`Robotech_5G` (comprobado el 2026-12-16): hay que darle a cada uno la IP del otro con `ROS_STATIC_PEERS`. Con las
IP de Tailscale (`tailscale ip -4` en cada máquina) funciona en cualquier red:

```bash
# En la Pi y en el portátil, antes de lanzar nada (en cada terminal)
unset ROS_LOCALHOST_ONLY
export ROS_DOMAIN_ID=42 ROS_AUTOMATIC_DISCOVERY_RANGE=SUBNET
export ROS_STATIC_PEERS=<IP de Tailscale de la otra máquina>
# Comprobación: en una máquina
ros2 topic pub -r 2 /calleja_ping std_msgs/msg/String "{data: hola}"
# en la otra
ros2 topic echo --once /calleja_ping
```

Con esa red, la locomoción también puede correr en el portátil (si la Pi no la tiene compilada):
`robot.launch.py sensors:=false locomotion:=false` en la Pi y
`ros2 launch stair_climber_locomotion stair_climber_locomotion.launch.py` en el portátil. Las trayectorias van con
stamp 0, así que el controlador las ejecuta al recibirlas y una diferencia de reloj no afecta.

## 7. Sensores

Con el robot en marcha (`robot.launch.py` sin `sensors:=false`) arrancan los dos. Para probarlos por separado, en la Pi:

```bash
# HC-SR04: en crudo (sin ROS) y con el nodo
ros2 run stair_climber_sensors hc_sr04_probe
ros2 launch stair_climber_sensors hc_sr04.launch.py
ros2 run stair_climber_sensors range_stats.py 50      # media y desviación de 50 lecturas

# Cámara: camera_ros (apt) con la libcamera v0.8 compilada en la Pi (rpi/vc4, IPA firmados)
source /root/libcamera_ws/setup.bash                  # después de /opt/ros/jazzy/setup.bash
cam -l                                                # debe listar 'ov5647'
ros2 launch stair_climber_bringup robot_sensors.launch.py ultrasonic:=false
ros2 topic hz /camera/image_raw
```

- La libcamera de la Pi está en `/root/libcamera_ws` (v0.8.0), compilada con
  [`build_libcamera_pi.sh`](../../stair_climber_bringup/tools/build_libcamera_pi.sh). Su `setup.bash` solo añade su
  `lib` a `LD_LIBRARY_PATH`; hay que cargarlo **también antes de `robot.launch.py`** si se lanza con la cámara.
- `camera_ros` avisa de que no hay `format` y elige `XRGB8888` (publica `bgra8`); `cv_bridge` lo convierte a `bgr8`
  en `stair_climber_vision`, así que no hace falta cambiarlo.
- Calibración: [`stair_climber_bringup/tools/calibracion_camara`](../../stair_climber_bringup/tools/calibracion_camara/README.md)
  (intrínsecos con un tablero en una tablet y postura de reposo del robot). Con el fichero calibrado,
  `camera_node` publica en `/camera/camera_info` sus intrínsecos y su distorsión, sin aviso de nombre (comprobado
  con `camera_node` y `camera_info_url` en la Pi, 2026-12-16).
- La visión en el robot real se lanza con `real_robot:=true`: postura medida en lugar de la de Gazebo.
- En la prueba del 2026-12-16 había un cable de servo delante del objetivo: hay que apartarlo para la visión.

## Estado (2026-12-16)

| | Estado |
|---|---|
| PCA9685 en `/dev/i2c-1`, dirección 0x40 | **Verificado** con `i2cdetect -y 1` en la Pi |
| Driver + controladores en la Pi | **Verificado**: 6 servos activados, `legs_position_controller` activo |
| Calibración de los 6 servos | **Hecha** con el robot montado (ver [`docs/ensayos.md`](../ensayos.md)) |
| Descubrimiento ROS 2 portátil ↔ Pi | Multicast **falla** en el taller; `ROS_STATIC_PEERS` por Tailscale **funciona** |
| Gateo con los servos reales (teleop por teclado en la Pi) | **Funciona** (probado por Justo: "va perfecta"). Mismos parámetros que en Gazebo. [Vídeos](../videos/README.md#robot-real) |
| HC-SR04 (`hc_sr04.launch.py`) | **Funciona**: `/front_distance` a 15.0 Hz; pared a 27.6 cm medida con 0.01 cm de desviación (50 lecturas), distancia confirmada por Justo |
| Cámara v1.3 (`robot_sensors.launch.py ultrasonic:=false`) | **Funciona**: `/camera/image_raw` 640 × 480 `bgra8` en `camera_optical_frame`, imagen correcta y derecha con `camera_orientation` 180 (por defecto). Necesita la libcamera compilada en la Pi ([abajo](#7-sensores)) |
| Calibración de la cámara (intrínsecos) | **Hecha** (2026-12-16): RMS 0.17 px, en `config/camera_info/rpi_camera_v13.yaml`. [Guía](../../stair_climber_bringup/tools/calibracion_camara/README.md) |
| Postura de reposo para la visión | **Medida** (2026-12-16): una sola postura, cuerpo plano en el suelo; `base_link` a 3.4 cm (CAD) y cámara 3° hacia abajo (`real_robot:=true`). Falta probar la visión con la escalera real |
| Pulsos de 500-2500 µs para 180° | `estimado`: falta comprobarlo con el servo real |
