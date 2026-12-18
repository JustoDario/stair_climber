# Recursos de la Raspberry Pi 3B: ¿cabe todo el día de la prueba?

Mediciones de la noche del 2026-12-18 en la Pi del robot, **sin servos** (solo la Pi encendida, `dry_run:=true`: no
hay I2C). Se midió cada modo 120 s con [`medir.py`](../../../stair_climber_bringup/tools/recursos_pi/medir.py)
(muestra cada 2 s; los CSV están en esta carpeta). Leyenda: **[V]** medido, **[H]** hipótesis, **[R]** recomendación.

**Condición de todas las medidas [V]:** la Pi estaba en **subtensión continua** (`throttled=0x50005`) y la CPU
limitada a **600 MHz** (la mitad de sus 1.2 GHz). Es el peor caso: con la alimentación de 5 V arreglada, la CPU
tendría el doble de margen [H].

![CPU por configuración](cpu_por_configuracion.png)

## Resultados

CPU en % de un núcleo: la Pi tiene 4, así que el máximo es 400 %. RAM: 899 MB en total.

| Medida (CSV) | Qué corría | CPU media / máx | Carga 1 min | RAM usada (disponible mín.) | Temp. máx | Errores en el log del robot |
|---|---|---|---|---|---|---|
| `m0_reposo_antes` | Solo el sistema + `calleja-status` (supervisor y LEDs) | 20 / 44 % | 0.5 | 313 MB (584) | 46 °C | — |
| `m1_robot_parado` | `calleja start dry_run:=true sensors:=false`, parado | 147 / 183 % | 2.8 | 406 MB (490) | 51 °C | — |
| `m1b_robot_gateando` | Igual, gateando (`/cmd_vel` desde el portátil) | 153 / 197 % | 2.1 | 404 MB (493) | 52 °C | 0 overruns, 0 timeouts |
| `m2_robot_sensores_gateando` | `calleja start dry_run:=true` (cámara + HC-SR04), gateando | 273 / 300 % | 6.4 | 458 MB (440) | 58 °C | 0 |
| `m3_todo_autonomia_vision` | Lo anterior + `stairclimber_vision.launch.py` (visión + autonomía) en la Pi | **392 / 395 %** | **12.2** | 535 MB (359) | 61 °C | 2 overruns |

En `m3` la autonomía funcionó (10 medidas de la visión en 120 s y pasó a `[APPROACH]`), pero la Pi estaba **saturada**:
los 4 núcleos al 98 % y 12 procesos esperando CPU. Quién la usa [V]:

| Proceso | CPU (`m3`) | RSS |
|---|---|---|
| `stair_vision_node` (visión) | 113 % | 92 MB |
| `camera_ros` (cámara, 640 × 480) | 93 % | 78 MB |
| `ros2_control_node` | 78 % | 52 MB |
| `robot_supervisor` | 22 % | 31 MB |
| `robot_state_publisher` | 18 % | 34 MB |
| `status_leds` | 10 % | 29 MB |
| `stairclimber_vision` (autonomía) | 7 % | 33 MB |
| `kinematic_translator` + `foot_trajectory_generator` | 9 % | 90 MB |
| `hc_sr04` | 4 % | 30 MB |
| `medir.py` (la propia medición) | 10-12 % | 11 MB |

**La RAM no es el problema [V]:** con todo junto quedan ≥ 350 MB disponibles y la swap no crece (27 MB, de antes).
**El problema es la CPU.**

## Qué se probó para bajar la CPU (cambios temporales, deshechos después)

Misma configuración que `m3` (todo junto), cambiando una cosa cada vez:

| Medida | Cambio | CPU media | Carga | Efecto [V] |
|---|---|---|---|---|
| `m4_todo_camara_5fps` | Cámara a 5 fps (`FrameDurationLimits: [200000, 200000]` en `camera_ros`) | 266 % (−126) | 5.8 | Cámara 93 → 18 %, visión 113 → 67 %. La autonomía hizo las mismas 10 medidas |
| `m5_todo_5fps_control50hz` | + `controller_manager.update_rate` 100 → 50 Hz | 244 % (−22) | 4.0 | `ros2_control` 89 → 76 %, `robot_state_publisher` 16 → 9 %, 0 overruns |
| `m6_todo_5fps_50hz_jsb25` | + `joint_state_broadcaster` a 25 Hz | **218 %** (−26) | 4.9 | Supervisor 16 → 11 %, `robot_state_publisher` 9 → 5 %. `/joint_states` medido a 24.7 Hz |
| `m7_todo_supervisor_nuevo` | Como `m3` (sin las tres optimizaciones), con el supervisor y los LEDs de `ce1372a` (el supervisor ya no deserializa `/joint_states`; LEDs a 50 ms) | 391 % | 11.9 | Supervisor 22 → 21 %, LEDs 10 → 8.5 %: casi igual. El coste del supervisor con el robot en marcha no es deserializar `/joint_states` [H: la consulta del gráfico ROS o recibir los mensajes a 100 Hz] |

Con los tres cambios, todo junto usa **218 % de 400** (≈ 55 % de la Pi) a 600 MHz: queda margen.

Por qué son seguros [H, sin probar con servos]:

- **Cámara a 5 fps:** el README de `stair_climber_vision` ya lo recomienda («como los ángulos solo se leen con el robot
  parado, 5-10 fps sobran»). La autonomía mide cada ≈ 2.5 s. En `m3` la cámara ya iba a 9.5 fps en vez de 30 por la
  saturación.
- **Control a 50 Hz:** la PCA9685 genera los pulsos a **50 Hz** (`pwm_frequency_hz: 50` en `servos.yaml`): el servo
  solo ve una posición nueva cada 20 ms, así que la mitad de las escrituras a 100 Hz no llegan nunca al servo. Además,
  en el robot real la escritura I2C tarda hasta 15 ms (overruns del 2026-12-17): a 100 Hz (10 ms) no cabe, a 50 Hz
  (20 ms) sí. Los pasos y emotes van en segundos, así que la trayectoria no cambia.
- **`/joint_states` a 25 Hz:** los servos son en lazo abierto (`/joint_states` es solo la posición mandada) y lo usan
  el gemelo de RViz, el supervisor y el TF. Nada del control depende de él.

**No se han dejado aplicados [R]:** cambian el comportamiento del robot real y conviene que Justo los apruebe y los
pruebe con los servos (gateo, `climb_178_real`, GUIs de calibración). Son tres líneas:

```yaml
# stair_climber_description/config/stair_climber_controllers_real.yaml
controller_manager:
  ros__parameters:
    update_rate: 50  # Hz: la PCA9685 manda los pulsos a 50 Hz
joint_state_broadcaster:
  ros__parameters:
    update_rate: 25  # Hz (tiene que dividir al update_rate)
```

```python
# stair_climber_bringup/launch/robot_sensors.launch.py, parámetros de camera_node
'FrameDurationLimits': [200000, 200000],  # 5 fps (µs por imagen)
```

## Qué se ha aplicado ya (inofensivo) [V]

Con [`optimizar_pi.sh`](../../../stair_climber_bringup/tools/recursos_pi/optimizar_pi.sh) (se deshace con
`--revert`; detalle en su [README](../../../stair_climber_bringup/tools/recursos_pi/README.md)):

- Desactivados servicios que el robot no usa: `snapd` (no había ningún snap), `ModemManager`, `lttng-sessiond`,
  `udisks2`, `rsyslog` (duplicaba el journal), `fwupd`, `unattended-upgrades` y sus timers; `cloud-init` desactivado.
- **apt enmascarado:** durante la medida `m1b`, `apt-daily` arrancó solo a descargar actualizaciones y se comió un núcleo
  entero (103 %) durante minutos. El día de la prueba habría pasado lo mismo. Actualizar a mano: `apt update && apt upgrade`.
- Journal limitado a 200 MB (ocupaba 830 MB).
- Comprobado con un reinicio: arranca en 45 s (kernel + userspace), sin servicios fallidos; red, Tailscale,
  `calleja-netwatch` y `calleja-status` activos; 631 MB de RAM disponibles en reposo.

En reposo no cambia casi nada (20 → 21 % de CPU): esos servicios estaban dormidos. Lo que se gana es que ninguno se
despierte en mitad de la prueba (como apt) y el disco.

## ¿Podremos lanzar todo a la vez el día de la prueba?

- **[V] Tal como está hoy (a 600 MHz): justo, y mal.** Funciona, pero la Pi va saturada (392 % de 400, carga 12). Con
  la CPU así, un retraso del control dispara el vigilante del KT (el bucle de preempts del 2026-12-17; ya arreglado en
  `lsrc_mov_control`, rama `fix/kt-stale-step`, compilado en la Pi) y la visión va a menos fps de los que pide.
- **[V] Con las tres optimizaciones de arriba: sí**, 218 % (≈ 55 %), sin overruns ni timeouts en 120 s.
- **[H] Con la alimentación de 5 V arreglada (1.2 GHz): sobrado**, incluso sin las optimizaciones (el doble de CPU).

[R] En orden de prioridad:

1. **Arreglar el 5 V de la Pi** (convertidor de ≥ 2.5-3 A, cable corto y grueso o soldado a los pines 5V/GND). Además
   de la CPU, la subtensión reinició la Pi dos veces el 2026-12-17.
2. ~~Aplicar las tres optimizaciones~~ **Aplicadas en el repo el 2026-12-18** (cámara 5 fps en `robot_sensors.launch.py`,
   control 50 Hz y `/joint_states` 25 Hz en `stair_climber_controllers_real.yaml`). Falta probarlas con los servos
   (gait, subida y autonomía).
3. No abrir RViz ni la GUI con el robot real durante la prueba (el 2026-12-17 RViz por Tailscale cargaba la Pi).
4. Si aun así falta CPU: `processing.every_n` de la visión (procesar 1 de cada N imágenes) o una sola postura.

## Otras observaciones

- **[V]** El hilo de control de `ros2_control_node` corre con **prioridad de tiempo real** (SCHED_FIFO, prioridad 50
  en `top`), así que la CPU saturada no debería dejarlo sin CPU. Corrijo la hipótesis del 2026-12-17: el bloqueo de
  2.4 s del `update()` no se explica por eso; sigue sin causa conocida [H: algo del propio JTC o la subtensión].
- **[V]** Con el robot parado, `ros2_control_node` gasta ≈ 90 % de un núcleo, sobre todo en dos hilos del executor
  (no el de tiempo real): publica a la frecuencia del control `/joint_states`, `/dynamic_joint_states` y los topics de
  introspección y estadísticas del `controller_manager`. Bajar las frecuencias lo reduce (ver arriba).
- **[V]** Parado, el FTG manda pasos de espera y el controlador registra 3 líneas de log por paso («Received / Accepted
  new action goal», «Goal reached»), ≈ 5 por segundo al journal.
- **[V]** El supervisor (`robot_supervisor`) pasa de ≈ 1 % a 21-27 % de un núcleo cuando el robot está en marcha; con
  `/joint_states` a 25 Hz baja a 11 %. Con la versión `ce1372a` (sin deserializar `/joint_states`) sigue en 21 % (`m7`).
  El coste es recibir 100 mensajes/s por DDS (la consulta del gráfico ya va a 1 Hz). **Decisión pendiente de Justo:**
  dejar de vigilar `/joint_states` por su llegada (solo «hay publisher» + `controller_manager` vivo) o muestrearlo con
  una suscripción temporal. Las dos cambian qué detecta el supervisor (un `ros2_control` colgado). Con `/joint_states`
  a 25 Hz (aplicado el 2026-12-18) el problema casi desaparece (11 %), así que se deja como está.
- **[V]** En la Pi, la rama `feat/status-service` no tiene todavía el PR #11 (`real_robot:=true` de la visión, postura
  del robot real): se midió con la postura de Gazebo. No cambia la CPU [H].
