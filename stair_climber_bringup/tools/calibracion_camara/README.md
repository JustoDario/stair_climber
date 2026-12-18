# Calibración de la cámara del robot real

Dos medidas con un tablero de ajedrez y la cámara montada en el robot:

1. **Intrínsecos y distorsión** → [`config/camera_info/rpi_camera_v13.yaml`](../../config/camera_info/rpi_camera_v13.yaml),
   que publica `camera_ros` en `/camera/camera_info`.
2. **Postura de reposo** (altura de `base_link` sobre el suelo e inclinación) →
   [`stair_climber_vision/config/vision_robot_real.yaml`](../../../stair_climber_vision/config/vision_robot_real.yaml),
   que carga la visión con `real_robot:=true`.

Hechas el 2026-12-16 con la Pi `calleja`. Resultados y ensayos en [`docs/ensayos.md`](../../../docs/ensayos.md#robot-real).

## Cómo funciona

La Pi 3B tarda ~20 s en buscar el tablero en una imagen, así que en la Pi solo corre la cámara y la detección va en
el portátil:

```
Pi:        run_stream.sh → camera_node (640 × 480, girada 180°, 10 fps) → stream_frames.py → JPEG por stdout
               │ ssh (Tailscale)
Portátil:  calib_live.py / postura_live.py → busca el tablero, guarda imágenes / calcula la postura
```

| Fichero | Dónde | Qué hace |
|---|---|---|
| `tablero_9x7_pantalla.png` | Tablet | Tablero de 9 × 7 cuadros (8 × 6 esquinas) para mostrar a pantalla completa |
| `tablero_9x7_25mm_A4.pdf` | Impreso | El mismo tablero en A4, cuadros de 25 mm (imprimir al 100 %) |
| `run_stream.sh`, `stream_frames.py` | Pi | Cámara + un JPEG cada 0.4 s por stdout (4 bytes de longitud + JPEG) |
| `calib_live.py` | Portátil | Captura guiada para los intrínsecos (ventana con zonas, distancia e inclinación que faltan) |
| `calibrar.py` | Portátil | `calibrateCamera` → `intrinsecos.npz` y `rpi_camera_v13.yaml` |
| `postura_live.py` | Portátil | `solvePnP` con los intrínsecos → `base.height`, `base.pitch`, `base.roll` |
| `postura.sh` | Pi | Arranca el robot en reposo (`robot.launch.py sensors:=false`), gatea unos segundos, lanza un emote o lo para |

## Requisitos

- **Pi:** el workspace en `~/calleja_ws` con este repo, la libcamera compilada
  ([`build_libcamera_pi.sh`](../build_libcamera_pi.sh), paso 1b del [README principal](../../../README.md)) y la
  cámara libre: nada de `robot_sensors.launch.py` ni de `robot.launch.py` con sensores.
- **Portátil:** Python 3 con OpenCV (`python3-opencv`) y NumPy, y SSH a la Pi sin contraseña
  ([`docs/red_pi`](../../../docs/red_pi/README.md)). Por defecto se conecta a `root@calleja`. Si el nombre no resuelve
  (Pi compartida por Tailscale desde otra cuenta), usa la IP:

  ```bash
  export CALLEJA_SSH=root@100.78.83.15
  ```

  `CALLEJA_TOOLS` cambia la carpeta de estos scripts en la Pi; por defecto,
  `~/calleja_ws/src/stair_climber/stair_climber_bringup/tools/calibracion_camara`.
- Los scripts del portátil escriben en la carpeta desde la que se lanzan: usa una carpeta fuera del repo.

```bash
mkdir -p ~/calibracion_camara && cd ~/calibracion_camara
T=~/calleja_ws/src/stair_climber/stair_climber_bringup/tools/calibracion_camara   # el repo en el portátil
```

## 1. Intrínsecos

1. Abre `tablero_9x7_pantalla.png` en una tablet a pantalla completa y con el brillo alto, o imprime el PDF y pégalo
   en algo plano. El tamaño del cuadro no importa para los intrínsecos.
2. Con el robot quieto, lanza la captura y mueve la tablet delante de la cámara, a 20-60 cm:

   ```bash
   python3 $T/calib_live.py intrinsecos 40
   ```

   La ventana dice qué falta: zonas de la imagen sin cubrir (rejilla de 3 × 3), distancias (lejos, media, cerca) e
   imágenes con el tablero inclinado. Solo guarda una imagen si es nítida y distinta de las ya guardadas. Termina
   sola (`LISTO`) al tener 40 imágenes con todo cubierto; `q` o Esc para salir antes.

   ![Imagen de la calibración](img/calibracion_ejemplo.jpg)

3. Calcula la calibración:

   ```bash
   python3 $T/calibrar.py intrinsecos
   ```

   Quita las imágenes con un error > 3 veces la mediana, recalibra y escribe `intrinsecos.npz` y
   `rpi_camera_v13.yaml`. Copia el yaml a `stair_climber_bringup/config/camera_info/`, con un comentario arriba con
   la fecha y el resultado.
4. Comprueba en la Pi que `/camera/camera_info` lleva los valores nuevos (tras compilar `stair_climber_bringup`):

   ```bash
   ros2 topic echo --once /camera/camera_info
   ```

**Resultado (2026-12-16):** 47 imágenes, 2 descartadas, **RMS 0.17 px** con 45. fx 621.3, fy 621.2, cx 330.2,
cy 249.4 (desviación: 1.1 px en fx y fy, 0.5 px en cx y cy), D = [0.265, −0.803, −0.0001, 0.0012, 0.434]. FoV
horizontal 54.5°, vertical 42.3°. Los nominales del datasheet eran 634.8 / 320 / 240 sin distorsión: el centro óptico
está 10 px a la derecha y 9 px más abajo, y en el borde de la imagen la distorsión mueve el ángulo 0.6°.

## 2. Postura de reposo

La visión necesita la altura de `base_link` y la inclinación del robot parado (`base.height`, `base.pitch`): con ellas
pasa de píxeles a ángulos. En Gazebo el robot reposa en una de dos posturas (12.5° morro abajo u 11.3° morro arriba);
aquí se mide la del robot real.

### Colocación

**No sirve el tablero tumbado en el suelo:** la cámara está a ~3-5 cm del suelo y lo ve de canto. Se pone de pie:

```
                                   ┌─── escalón
          ~70 cm                   │
  robot ◄────────────────► tablet ▌│      tablet apaisada, apoyada en la contrahuella,
  [cam]                           ▌│      pantalla hacia el robot
  ════════════════════════════════▀┘═══   h = suelo → borde de abajo de los cuadros
```

1. Tablet apaisada, de pie contra la contrahuella del primer escalón, pantalla hacia el robot, brillo alto y el
   tablero a pantalla completa. Desactiva el apagado automático de la pantalla y comprueba con un nivel que está **vertical** (cada grado de
   inclinación es un grado de error en la inclinación del robot).
2. Mide **h**: del suelo al borde de abajo de los cuadros (sin el margen blanco ni el marco).
3. Robot en el suelo a ~70 cm, de frente. Más cerca no ve la fila de arriba del tablero.

### Medida

1. Arranca el robot en reposo, para que los servos aguanten la postura de verdad (en la Pi, o por SSH):

   ```bash
   ssh $CALLEJA_SSH '~/calleja_ws/src/stair_climber/stair_climber_bringup/tools/calibracion_camara/postura.sh arrancar'
   ```

2. Lanza la medida con el lado del cuadro y **h** (con `v`, tablero vertical), en mm. En la tablet de la prueba, el
   cuadro medía 21.5 mm y h 25 mm:

   ```bash
   python3 $T/postura_live.py 21.5 v25 postura
   ```

   Necesita `intrinsecos.npz` en la carpeta. Solo cuenta las imágenes con el robot quieto, promedia las últimas 20 y
   separa las posturas por el signo de la inclinación (`morro abajo` → `base.*`, `morro arriba` → `alt_posture.*`).
   Cada vez que el robot se para en una postura nueva lo escribe en la terminal. `q` o Esc (o Ctrl-C con
   `NO_GUI=1`, sin ventana) termina y guarda `postura.txt` con los valores listos para el yaml.
3. Prueba los movimientos con los que el robot llega a pararse, esperando ~15 s quieto tras cada uno:

   ```bash
   P='~/calleja_ws/src/stair_climber/stair_climber_bringup/tools/calibracion_camara/postura.sh'   # ~ de la Pi
   ssh $CALLEJA_SSH "$P avanzar 1"       # gatea 1 s (cuenta desde el primer mensaje a /cmd_vel)
   ssh $CALLEJA_SSH "$P retroceder 3"
   ssh $CALLEJA_SSH "$P emote"           # lift_feet: levanta los pies 30 mm y los baja
   ssh $CALLEJA_SSH "$P parar"           # al terminar: los servos dejan de aguantar
   ```

   Gateando, el robot gira un poco: si el tablero se sale de la imagen, recolócalo.
4. Pasa los valores a `stair_climber_vision/config/vision_robot_real.yaml`. Si el cuerpo queda plano en el suelo,
   la altura de la cámara debe salir ~52 mm (CAD): sirve para comprobar que la tablet estaba vertical.

Con el tablero tumbado (`python3 $T/postura_live.py <cuadro> <grosor de la tablet>`) el script también funciona, para
cámaras más altas.

**Resultado (2026-12-16):** el robot real tiene **una sola postura**: el cuerpo plano, apoyado en el suelo (visto a
ojo tras arrancar, gatear 1-5 s adelante y atrás y `lift_feet`). La postura morro arriba de Gazebo no aparece.

- **Altura:** con la cabeza en el suelo, del CAD: el fondo de la cabeza está a −33.9 mm en `base_link`, así que
  `base.height` = 0.034 m y la cámara queda a 52.4 mm.
- **Inclinación:** la mejor medida dio la cámara a 50.5 mm (2 mm del CAD) y **3.0° morro abajo** →
  `base.pitch` 0.052. Con el cuerpo plano, esos 3° son la inclinación de la cámara (montaje o cabeza); para la visión
  es lo mismo.
- Las demás medidas dieron la cámara a 33-41 mm y 1.6-2.3°. Es lo que sale si la tablet está echada ~1.5° hacia atrás
  (ver abajo), así que no se usan.

**Incertidumbre:** el cálculo supone el tablero vertical. Si está echado 1° hacia atrás, la inclinación medida sale
~1° más morro arriba y la altura ~12 mm más baja (a 0.69 m). Para repetir la medida, comprueba con un nivel (el del
móvil) que la tablet está vertical, y compara la altura de la cámara con los 52.4 mm del CAD: si no cuadra, la tablet
está inclinada.

## Convenciones

- Cámara en `base_link` (CAD, `sensors.urdf.xacro`): x 39.3 mm, z 18.5 mm, sin giro. El óptico es el estándar
  (z adelante, x derecha, y abajo).
- `base.pitch` > 0 = morro abajo; rotación `Ry(pitch) · Rx(roll)`, la misma que `stair_climber_vision`. Verificado
  con poses sintéticas (proyección de un tablero con altura, pitch, roll y yaw conocidos): se recuperan exactos.
