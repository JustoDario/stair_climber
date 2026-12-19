# `calleja`: lanzador del robot real (Raspberry Pi)

Único punto de arranque y parada del robot real. El robot (`robot.launch.py`) corre como servicio de systemd
(`calleja-robot`) y no se lanza a mano con `ros2 launch`.

Por qué existe (ensayo en la escalera del 2026-12-16; nada de esto se puede repetir con `calleja`):

| Fallo de aquel día | Qué lo impide ahora |
|---|---|
| Dos stacks de `ros2_control` a la vez sobre la misma PCA9685 (397 trayectorias `preempted`) | Una sola instancia: es un servicio de systemd. `calleja start` con el robot ya en marcha no lanza otro, y no arranca si queda vivo algún proceso del robot lanzado a mano (`ros2_control_node`, `kinematic_translator`, `camera_node`, `hc_sr04_node`, ...) |
| Al parar el duplicado, el HC-SR04 se fue con él | `calleja stop` para todo el grupo de procesos del servicio (systemd: SIGINT y, a los 20 s, SIGKILL) y mata los procesos del robot que queden sueltos; acaba comprobando que no queda ninguno |
| Cámara colgada: `calleja_env.sh` se cargó después de `libcamera_ws` y la tapó la libcamera de apt | `calleja_env.sh` carga siempre ROS → workspace → libcamera de la Pi (la última). Antes de arrancar, `ldd` comprueba que `camera_ros` va a cargar la libcamera de `libcamera_ws`; si no, no arranca |
| Pi saturada (carga 21) por grabar la imagen en bruto (≈ 7 MB/s) | `calleja bag` graba todo menos las imágenes (`/camera/image_raw*`, `*/debug_image`) y las estadísticas de `ros2_control` (`/controller_manager/statistics*`, `introspection_data*`, `/dynamic_joint_states`, `*/controller_state`) (≈ 0.3 MB/s), con prioridad baja de CPU y disco, y no arranca con < 2 GB libres |

Además, el robot sigue en marcha aunque se caiga el SSH, y el log queda en el journal (`calleja logs`).

## Uso (en la Pi, como root)

```bash
calleja start                      # robot + gateo + cámara + HC-SR04; espera a que todo esté listo (≈ 2 min)
calleja start sensors:=false       # cualquier argumento de robot.launch.py: sensors:=, camera:=, dry_run:=, ...
calleja status                     # servicio, procesos del robot (avisa si hay duplicados o sueltos), LEDs, carga
calleja leds [restart|log -f]      # supervisor + LEDs (servicio calleja-status, siempre activo)
calleja check                      # controladores activos, /front_distance y /camera publicando, nodos duplicados
calleja teleop                     # teclado (i, ',', j, l, k; q/z más o menos velocidad); solo uno a la vez
calleja tune                       # modo calibración del gait (gait_tuner en vez del gateo, sin sensores);
                                   # la GUI va en el portátil: README de stair_climber_locomotion
calleja climb                      # calibrar la subida fase a fase (climb_tuner en vez del gateo, sin sensores);
                                   # la GUI va en el portátil: README de stair_climber_climb_tuner_gui
calleja calib                      # post-calibración de servos: comandos en µs (pulse_mode), sin gateo ni sensores;
                                   # la GUI va en el portátil
calleja emote climb_178_real       # manda un emote y espera a que acabe; solo uno a la vez
calleja auto                       # autonomía (cámara + sonar, sube con climb_178_real) sobre 'calleja start'
calleja auto stop                  # la para y deja el robot quieto ('calleja stop' también la para); NO para una
                                   # subida ya empezada: para eso, calleja stop (servos congelados en su postura)
calleja auto log -f                # log de la autonomía (estados: también en /calleja/behavior_state)
calleja grabar evasion_1           # teleop que GRABA tus comandos y la subida (e); f guarda. Ver stair_climber_macro
calleja play [evasion_1]           # sin nombre: lista; con nombre: la reproduce tramo a tramo
calleja play full_stairs           # demo: esquiva el tubo y sube los 11 peldaños (macros: stair_climber_macro)
calleja play stop                  # para la macro, también a mitad de una subida (pausa | continuar | log -f)
calleja bag start escalera_1       # graba en /root/bags/escalera_1 (sin la imagen en bruto)
calleja bag start escalera_1 imagenes   # igual, más la cámara en JPEG (/camera/image_raw/compressed); ≈ 19 MB/min
calleja bag stop
calleja logs -f                    # log del robot en directo
calleja restart sensors:=false     # cambiar de argumentos
calleja stop                       # para la grabación y el robot, y comprueba que no queda nada
calleja build lsrc_mov_control     # compila en segundo plano (o 'all'); nunca con el robot en marcha
calleja build -j1 lsrc_mov_control # igual, un fichero cada vez: si la compilación se atasca sin RAM (swap)
calleja build log -f               # progreso de la compilación ('calleja build stop' para pararla)
calleja busy                       # qué ocupa la Pi ahora (vacío = libre)
calleja ap                         # red de rescate Calleja-AP YA (corta el SSH); 'calleja ap off' para volver
```

### Sin red buena: `calleja ap` (red de rescate a mano)

Donde eduroam no llega bien (p. ej. la escalera del Lab III), conviene no esperar a que la Pi levante sola su red:

1. Por SSH, en cualquier red: `calleja ap`. Dice qué hacer y a los 4 s la Pi deja su red actual y levanta `Calleja-AP`
   (10.42.0.1). **La conexión SSH se corta**; el robot, si está en marcha, sigue igual (no hace falta relanzarlo).
2. Portátil a la red `Calleja-AP` (aparece en ≈ 10 s; la clave está con las demás, fuera del repo) y
   `ssh root@10.42.0.1`. GUIs con `robot_ip:=10.42.0.1`. LED azul en **latido** (L20/L21 en
   [`stair_climber_leds`](../../stair_climber_leds/README.md)).
3. Para volver: `calleja ap off` (también corta el SSH) y en ≈ 1 min `ssh root@calleja` por la red de siempre. Si nadie
   se conecta a `Calleja-AP` en 10 min, la Pi vuelve sola a sus redes.

Mientras el portátil esté en `Calleja-AP` no tiene internet. `calleja status` dice en qué red está la Pi (`red:`).
Detalle, modo automático y ensayos: [`docs/red_pi`](../../docs/red_pi/README.md).

### Varias personas o agentes en la Pi

Reglas en [`reglas_pi.md`](reglas_pi.md), que `install.sh` instala como `/root/CLAUDE.md`. Resumen: antes de lanzar
nada, `calleja status`; el robot, las compilaciones y la calibración de servos se excluyen entre sí. El lanzador lo
impone:

- `calleja start`/`tune` no arranca mientras se compila;
- `calleja build` no compila con el robot en marcha, con la GUI de calibración abierta, con otro `colcon` o con otra
  compilación (es el servicio `calleja-build`: una sola, en segundo plano, con prioridad baja, `MAKEFLAGS=-j2`,
  `--symlink-install` y sin tests: los tests se pasan en el PC y en la CI). Las dependencias del workspace que no están
  compiladas en la Pi (p. ej. `stair_climber_sim_sensors`) se ignoran en vez de hacer fallar la compilación.

Cada `ssh root@calleja ...`, también sin terminal (las órdenes de un agente), imprime por stderr un aviso si la Pi está
ocupada: robot, grabación, compilación, calibración, teleop, emote, `ros2_control_node` o `colcon` lanzados a mano y
carga ≥ 3. Lo hace `calleja busy --banner` desde el principio del `.bashrc` de root. Con `export CALLEJA_WHO="<nombre>"`
antes de `calleja start|tune|build`, el aviso dice quién lo lanzó (si no, la IP del SSH).

- `calleja start` sin cambios en los argumentos con el robot ya en marcha no hace nada (sale con 0). Con otros
  argumentos, se niega: hay que usar `calleja restart`.
- El servicio **no arranca al encender la Pi**: siempre con `calleja start`.
- La subtensión de la Pi no se muestra ni se avisa (2026-12-17; `install.sh` también quita sus mensajes del log del
  kernel). Para verla: `vcgencmd get_throttled` (0x0 = bien).
- En las terminales SSH, el `.bashrc` carga el mismo entorno (dominio 42, `ROS_STATIC_PEERS`, libcamera la última),
  así que `ros2 topic ...` ve el robot sin hacer nada más.

Secuencia para un ensayo en la escalera:

```bash
calleja start && calleja bag start escalera_$(date +%H%M)
calleja teleop                     # hasta la contrahuella; salir con Ctrl+C
calleja emote climb_178_real       # subida calibrada en el robot real (2026-12-18)
calleja stop
```

Primera prueba de la autonomía (robot cargado, Pi recién encendida, en la escalera del Lab III):

```bash
calleja status                     # nadie más usando la Pi; sin AVISO de calibraciones
calleja start && calleja bag start auto_$(date +%H%M)
# Medir antes las velocidades con el gait nuevo (stair_climber_bringup/tools/medir_gateo/README.md) y ponerlas en
# stair_climber_manager/config/stairclimber_vision.yaml (+ calleja build stair_climber_manager con el robot parado)
calleja auto                       # robot en el suelo, a 0.5-1 m de la escalera, mirándola
calleja auto log -f                # Ctrl+C solo deja de mirar el log
calleja auto stop                  # en cualquier momento: frena el robot
calleja stop
```

La autonomía (`stairclimber_vision.launch.py real_robot:=true`) usa las posturas de la cámara medidas en el robot real
y la subida `climb_178_real`. **Freno:** andando, `calleja auto stop` (≈ 2.5 s; el gait se para 0.6 s después del
último `/cmd_vel`). Durante una subida, `calleja auto stop` también la corta y el robot se queda quieto donde está
(cancelación de emotes de `lsrc_mov_control`, 2026-12-18; probado en la Pi con `dry_run`, sin servos). Si algo no
responde, `calleja stop` (≈ 3 s) lo para todo. Al parar `ros2_control`, la PCA9685 sigue con el último
pulso: los servos se quedan quietos en su postura, no se sueltan. Se para sola si se para o se cae el robot (`BindsTo`). No abrir RViz ni la GUI durante la
prueba: cargan la Pi.

## Ficheros

| Fichero | Qué es | Dónde queda en la Pi |
|---|---|---|
| `calleja` | El lanzador (bash) | `/usr/local/lib/calleja/calleja`, enlazado en `/usr/local/bin/calleja` |
| `calleja_env.sh` | Entorno de ROS en el orden correcto | `/usr/local/lib/calleja/calleja_env.sh`; `/root/calleja_env.sh` es un enlace a él |
| `calleja-robot.service` | Servicio del robot (`calleja _run` → `ros2 launch stair_climber_bringup robot.launch.py`) | `/etc/systemd/system/` |
| `calleja-status.service` | Supervisor + LEDs, habilitado: arranca con la Pi (`calleja _status` → `calleja_status.launch.py`) | `/etc/systemd/system/` |
| `calleja.env.example` | Configuración local: rutas, `ROS_DOMAIN_ID`, IP de los portátiles (`CALLEJA_PEERS`), carpeta de los bags | `/etc/calleja.env` (no se sube al repo) |
| `reglas_pi.md` | Reglas antes de ejecutar nada en la Pi (personas y agentes) | `/root/CLAUDE.md` |
| `install.sh` | Instalador; se puede repetir | — |

## Instalar o actualizar

Los scripts no se compilan: hay que volver a ejecutar `install.sh` cada vez que cambien. Desde la Pi, con el repo
actualizado:

```bash
calleja stop
~/calleja_ws/src/stair_climber/stair_climber_bringup/robot/install.sh
```

O desde el portátil, sin tocar el repo de la Pi:

```bash
scp -r stair_climber_bringup/robot root@calleja:/root/calleja_robot_install
ssh root@calleja 'calleja stop; /root/calleja_robot_install/install.sh'
```

La primera vez, `install.sh` hace lo siguiente:

- crea `/etc/calleja.env` y toma la IP de `ROS_STATIC_PEERS` del `calleja_env.sh` antiguo;
- mueve los scripts antiguos de `/root` (`calleja_env.sh`, `calleja_robot.sh`, `calleja_teleop.sh`) a
  `/root/scripts_antiguos/`;
- añade al final del `.bashrc` de root la carga del entorno y, al principio, el aviso de Pi ocupada.

## Ensayos (2026-12-17, en la Pi, con `dry_run:=true`: sin I2C, sin mover los servos)

| Prueba | Resultado |
|---|---|
| Un proceso suelto llamado `kinematic_translator` y `calleja start` | No arranca y lista el proceso; `calleja stop` lo mata y acaba sin procesos del robot |
| `calleja start dry_run:=true` | Activo en ≈ 2 min. `check`: controladores activos, `/front_distance` y `/camera` OK. Cámara con la libcamera v0.8.0 de `libcamera_ws` |
| `calleja start` otra vez (mismos args), con otros args y `systemctl start calleja-robot` | Ninguno lanza un segundo stack (1 `ros2_control_node`) |
| Dos `calleja emote lift_feet` a la vez | El segundo se niega; el primero acaba en `SUCCEEDED` |
| `calleja bag start` 30 s | Empieza a los ≈ 20 s; 24 MB, con `/front_distance`, `/joint_states`, `/tf` y `/camera/camera_info`, sin `/camera/image_raw`. Un segundo `bag start` se niega |
| `calleja stop` | 3.5 s; ningún proceso del robot vivo |

2026-12-17, con la Pi real: durante una `calleja build`, el aviso sale en un `ssh root@calleja <orden>` sin terminal y
`calleja start dry_run:=true` y una segunda `calleja build` se niegan.

Sin probar todavía: con los servos (sin `dry_run`) y `calleja teleop` (necesita una terminal interactiva).

## Supervisor y LEDs siempre activos (`calleja-status`)

`install.sh` instala y **habilita** el servicio `calleja-status`: en cada encendido de la Pi arranca
`robot_supervisor` y `status_leds` ([`calleja_status.launch.py`](../launch/calleja_status.launch.py)), aunque el robot
no esté en marcha, y los reinicia si se caen (también si aún no están compilados: lo reintenta cada 10 s). No depende
de `calleja-robot`, así que si el robot se cae los LEDs lo muestran. Sus procesos no cuentan como "procesos del robot"
(`calleja stop` no los para).

El supervisor sabe qué tiene que estar funcionando por los ficheros de `calleja` en `/run/calleja/`:

| Fichero | Lo escribe | Para qué |
|---|---|---|
| `robot.args` | `calleja start|tune|climb|calib` | Qué se exige: sensores, cámara, locomoción (ver el README del supervisor) |
| `robot.stopping` | `calleja stop`, mientras para | Parada a propósito: no es una caída |
| `robot.failed` | `ExecStopPost` de `calleja-robot` (`calleja _stopped`) si no lo ha parado `calleja stop` | Robot caído: LEDs E6. Lo borra el siguiente `calleja stop` o `start` |
| `build.what` | `calleja build` | Qué se compila (LEDs L08) |

Si la unidad está activa lo ve directamente en `/sys/fs/cgroup/system.slice/` (sin llamar a `systemctl`).

```bash
calleja leds             # estado del servicio
calleja leds log -f      # log: cada cambio de LEDs con su código ([L10] robot parado...) y del supervisor
calleja leds restart     # reiniciarlo (p. ej. tras compilar stair_climber_supervisor o stair_climber_leds)
```

Qué significa cada combinación de LEDs: [`stair_climber_leds`](../../stair_climber_leds/README.md).
