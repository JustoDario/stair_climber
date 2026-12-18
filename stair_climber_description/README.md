# stair_climber_description

Robot description of Calleja: xacro, meshes, `ros2_control` configuration and the launch file to
visualise the model in RViz.

## Uso

```bash
# RViz + sliders to move the 6 joints (each slider is limited to the servo range, see Joints)
ros2 launch stair_climber_description robot_state_publisher.launch.py
# Arguments: use_sim_time:=false  jsp_gui:=true  rviz:=true  use_casters:=true  servo_effort:=2.40 (N m)  front_ballast_kg:=0.1  foot:=normal|large

# URDF of the real robot (PCA9685 hardware interface), e.g. to check the servo parameters
xacro robots/stair_climber.urdf.xacro hardware:=real [servo_config:=<yaml>] [calibration_mode:=true] [dry_run:=true]
```

## Contenido

| Archivo | Descripción |
|---------|-------------|
| `robots/stair_climber.urdf.xacro` | Punto de entrada. Raíz `base_link` (REP-103: x hacia la cara frontal de la cabeza, z arriba) unida por un joint fijo (yaw π) a `head_link` |
| `urdf/stair_climber_body.urdf.xacro` | Cabeza y piernas, convertidas desde la exportación de Phobos |
| `urdf/casters.urdf.xacro` | 2 ball casters de Ø 20 mm en la cara frontal de la cabeza (joint fijo + esfera sin fricción), en la posición del robot real (ver "Cabeza nueva") |
| `urdf/sensors.urdf.xacro` | Raspberry Pi Camera v1.3 (`camera_link` + `camera_optical_frame`) y HC-SR04 (`ultrasonic_link`), con sus sensores de Gazebo |
| `robots/stair_climber.urdf.xacro` (`front_ballast_kg`) | Lastre pegado a la pared frontal de la cabeza: caja de 20 × 60 × 15 mm en (21, 0, −24.4) mm de `base_link`. Justo pondrá 100 g (valor por defecto, 0.1 kg); **posición y tamaño estimados**. La subida lo necesita |
| `urdf/ros2_control.urdf.xacro` | 6 joints con interfaz de posición y postura inicial. Argumento `hardware`: `gazebo` (por defecto, plugin `gz_ros2_control`) o `real` (`lsrc_hardware/Pca9685SystemHardware`, PCA9685 en la Raspberry, con los canales, pulsos y calibración de `servo_config`). Con `hardware:=real`: `calibration_mode:=true` ignora offsets y sentidos y arranca todos los servos a 90° (lo usa la calibración de bringup); `dry_run:=true` no abre el I2C |
| `config/servos.yaml` | **Robot real:** canal, placa (0x40), pulsos (500-2500 µs, **estimado**), `offset_rad` e `inverted` de cada servo, más `calibrated` y `calibration_date`. Cableado del equipo (2026-12-16): canales 0-2 pierna derecha, 3-5 izquierda. Calibrado con el robot montado el 2026-12-16. Lo escribe la calibración de servos de [`stair_climber_bringup`](../stair_climber_bringup/README.md#calibración-de-los-servos-robot-real) |
| `config/servo_ranges.yaml` | **Robot real:** rango medido de cada servo (topes, recta pulso-ángulo y ajuste fino). Si un joint está calibrado, sus límites del URDF (también en simulación) y su mapeo de pulsos salen de aquí. Ver [abajo](#rangos-medidos-de-los-servos-configservo_rangesyaml) |
| `config/stair_climber_controllers_real.yaml` | Controladores del robot real: los mismos que en simulación, pero el `legs_controller` solo lee la posición (los servos no informan de la velocidad), más `legs_position_controller` (`JointGroupPositionController`, para la calibración). A **50 Hz** (la PCA9685 manda los pulsos a 50 Hz) y `/joint_states` a **25 Hz**, para ahorrar CPU en la Pi ([recursos de la Pi](../docs/robot_real/recursos_pi/README.md)) |
| `urdf/phobos/stair_climber_phobos.urdf` | Exportación de Phobos con los mismos cambios que el xacro (límites, convención de ángulos, servo de cadera, tibia larga, cabeza nueva, DS3225). **No la usa ningún launch**; se abre en el visor de URDF de VS Code (rutas relativas) |
| `config/stair_climber_controllers.yaml` | `joint_state_broadcaster` + `legs_controller` (`JointTrajectoryController`, 6 joints, posición) a 100 Hz |
| `meshes/dae/` | Mallas exportadas del CAD (metros); la tibia larga y los calcetines salen de los STL de Justo (ver abajo). `*_bar_linkage` y `*_tibia_servo_horn` no se usan todavía |
| `rviz/robot.rviz` | Configuración de RViz (RobotModel + TF, frame fijo `base_link`) |

## Rangos medidos de los servos (`config/servo_ranges.yaml`)

Lo escribe la post-calibración de [`stair_climber_bringup`](../stair_climber_bringup/README.md#post-calibración-de-los-servos-robot-real).
Para cada joint guarda los dos topes reales (`pulse_a_us`/`angle_a_rad` con pulsos bajos y `pulse_b_us`/`angle_b_rad`
con pulsos altos), el ángulo que corresponde a 1500 µs (`center_rad`, solo para comprobar la linealidad) y el ajuste fino
`trim_rad`. Cuando un joint tiene `calibrated: true`:

- **límites del URDF** (simulación y robot real): `[min(angle_a, angle_b), max(angle_a, angle_b)] − trim_rad`. El
  argumento `servo_ranges:=<yaml>` del xacro cambia el fichero. **Ojo:** los emotes de subida y el gateo se calibraron con los
  límites antiguos. El KT recorta a los nuevos, así que después de la post-calibración hay que repetir en Gazebo
  `climb_178` y el gateo;
- **robot real:** el pulso es la recta que pasa por los dos topes, evaluada en `q + trim_rad`. El xacro la convierte a
  los parámetros de `lsrc_hardware` (`min/max_pulse_us`, `range_rad`, `offset_rad`, `inverted`), así que no hace falta
  ningún cambio en el driver. De `servos.yaml` solo se usan el canal y la placa.

Con `calibrated: false` (lo que hay ahora en el repo) el joint sigue con los límites de este README y el mapeo de
`servos.yaml`.

`pulse_mode:=true` (con `hardware:=real`) hace que el comando de cada joint sea el pulso en µs, recortado a 300-2700 µs.
Arranca en 1500 µs y, por debajo de 100, apaga la salida (parámetro `release_below` de `lsrc_hardware`). Lo usa la
post-calibración.

## Joints

Por pierna (`left_` en +y, `right_` en −y):

| Joint | Movimiento | Límites izquierda / derecha (rad) | Poses de referencia |
|-------|------------|-----------------------------------|---------------------|
| `*_hip_joint` | Abducción (lleva la pierna hacia el lado) | [0, 2.0908] / [1.0508, π] | π/2 = pierna en el plano sagital; izq. 0 / der. π = pierna 90° hacia fuera; izq. 2.0908 / der. 1.0508 = 30° hacia dentro |
| `*_femur_joint` | Flexión del fémur | [0, π] / [0, π] | izq. 0 / der. π = rodilla vertical hacia abajo; π/2 = rodilla horizontal hacia atrás; izq. π / der. 0 = rodilla vertical hacia arriba |
| `*_tibia_joint` | Flexión de la tibia (servo arriba + bar linkage, 1:1) | [0, 2.30472] / [0.83687, π] | izq. 2.30472 / der. 0.83687 = tibia plegada (+6° desde el 2026-12-07, cambio del montaje); izq. 0 / der. π = tibia abierta |

**Convención de ángulos** (la misma que el framework de locomoción): el valor de cada joint es el ángulo de su
servo de 180° (0 = un tope del servo, π = el otro), y la misma postura en las dos piernas cumple
`q_derecha = π − q_izquierda` en los 6 joints (comprobado con cinemática directa sobre el URDF; la diferencia
máxima en el pie es de 1.3 mm, por la asimetría del CAD). El cero físico de cada servo se fija al montar el
horn para que coincida con el del URDF.

Los límites los ha definido Justo sobre el modelo (2026-12-06/07). Falta comprobarlos con los servos montados.

El servo de cadera (`*_hip_servo_link`) está fijo a la cabeza. `*_hip_joint` mueve `*_hip_link` (un frame
sin malla), del que cuelgan el servo del fémur y el resto de la pierna.

Postura de gateo provisional en simulación (dentro de los límites, `urdf/ros2_control.urdf.xacro`): cadera
π/2 / π/2, fémur 1.51356 / 1.62803 (casi horizontal hacia atrás) y tibia 1.98 / 1.16159. La cabeza apoya en
los casters, la rodilla queda a unos 5 cm del suelo y el pie toca el suelo unos 7 cm por detrás del origen de
`base_link` (calculada con FK y comprobada en Gazebo).

## Cambios respecto a la exportación de Phobos

- Rutas de meshes con `package://stair_climber_description/...`.
- El `base_link` de Phobos pasa a llamarse `head_link`. El nuevo `base_link` cumple REP-103 (el frame de
  Phobos miraba hacia atrás).
- `effort` = 2.40 N·m y `velocity` = 6.54 rad/s: datasheet del DS3225 a 5 V (24.5 kg·cm, 0.16 s/60° sin carga;
  a 6.8 V da 2.75 N·m). Se usa el de 5 V hasta confirmar la tensión del UBEC. Antes, con los Parallax #900-00005,
  0.268 N·m y 5.51 rad/s. En la exportación de Phobos eran 0.
- `left_femur_link` no tenía `<inertial>`, y por eso Gazebo eliminaba la pierna izquierda. Se ha calculado
  desde su malla con densidad uniforme y la masa del fémur derecho. El mismo método reproduce los COM que
  exportó Phobos para las tibias.

Cambios hechos también en `urdf/phobos/stair_climber_phobos.urdf` (2026-12-06/07), así que ya no es la
exportación tal cual:

- Límites articulares de los 6 joints (tabla de arriba).
- Convención de ángulos (tabla de arriba). Para mover el cero de un joint sin cambiar ninguna pose se rota su
  `origin`: `R_nuevo = R_viejo · Rz(offset)`, con `q_nuevo = q_viejo − offset` (todos los ejes son z). En la
  cadera no basta con sumar al yaw, porque su `origin` tiene un pitch de −π/2; los `rpy` nuevos se han
  calculado numéricamente y se ha comprobado con FK que todas las poses se conservan.
- Malla de la cabeza (visual y colisión): la rotación en x pasa de −1.56587 a −π/2 (2026-12-07). Los 0.28° que
  quedaban de la exportación inclinaban la placa inferior ≈ 0.7 mm de lado a lado. Sin casters solo apoyaba
  el lado izquierdo, y el gateo giraba hacia ese lado.
- Tapa inferior de la cabeza antigua (2026-12-08; la cabeza nueva ya la incluye, ver abajo): la malla `Pieza_Simetrica.dae` (visual y colisión) incluye una placa
  plana que cierra el fondo abierto. Va encajada dentro de la cabeza: su cara inferior queda a ras del borde
  inferior y no sobresale (x −68.4…38.2, y −75.9…75.2, z −31.05…−29.05 mm en `base_link`; los 2 mm de grosor son
  estimados y solo importa la cara inferior). Su masa va aparte en `head_lid_link` (7 g, medido por Justo). El centro de masas apenas cambia (la tapa está centrada en
  x ≈ −15 mm), pero ahora la cabeza apoya en toda su base y no solo en el reborde.
- Servo de cadera fijo: nuevo link `*_hip_servo_link` (con la malla, la masa y la colisión que antes
  tenía `*_hip_link`) unido a la cabeza por `*_hip_servo_fixed`, con el `origin` original de `*_hip_joint`.

## Tibia larga y calcetín de TPU (2026-12-09)

Justo alargó la tibia y diseñó un "zapato" de TPU que se pone sobre su punta como un calcetín. Las mallas salen de sus
STL (frame del ensamblaje, en mm). Van en `meshes/dae/` y no hay copia de los STL en el repo.

| Malla | STL de origen | Qué es |
|---|---|---|
| `left_/right_tibia_large.dae` | `tibialarge.stl` | Tibia 35 mm más larga que la anterior |
| `left_/right_foot.dae` | `foot.stl` | Calcetín normal: la punta queda 40 mm más lejos que la de la tibia antigua |
| `left_/right_foot_large.dae` | `foot2.stl` | Calcetín grande: 10 mm más que el normal |

- **Colocación:** los STL de la tibia antigua y de la larga comparten la parte de arriba (enganche al eje y al bar
  linkage). Ese tramo se ajustó (ICP) sobre la malla antigua de cada lado del URDF (error medio 0.8 mm), y la misma
  transformación se aplica a la tibia larga y a los calcetines. Así el eje de la articulación no cambia y no se
  tocan los `origin`.
- **Calcetín normal:** su STL venía colocado sobre la tibia antigua. Se ha desplazado lo que se alarga la punta
  (34.9 mm, ajustando las dos puntas; error medio 0.25 mm). `foot2.stl` ya venía sobre la tibia larga.
- **Elegir calcetín:** con el argumento `foot:=normal` (por defecto) o `foot:=large` en el xacro y en los launch.
  El calcetín es el primer `visual` de la tibia, porque las herramientas toman la punta del pie de ahí.
- **Inercial** (`estimado`, falta pesar):
  - tibia: 15.4 g, los 12 g de la tibia antigua escalados por volumen (17.9 / 14.0 cm³);
  - calcetín de TPU macizo a 1.21 g/cm³: normal 10.8 g, grande 14.0 g;
  - centro de masas e inercia calculados desde las mallas con densidad uniforme.
- **IK:** la longitud efectiva de la tibia pasa de 115.1 a 154.5 mm con el calcetín normal y a 164.4 mm con el
  grande. Los parámetros del YAML de locomoción están medidos para `foot:=normal`.
- **Dónde apoya:** el punto de apoyo real (lo más bajo del calcetín) queda 0-11 mm por debajo de la punta que usa
  la IK, según la postura. Con la tibia antigua eran 0-9 mm.
- **Postura plegada:** con fémur de 116 mm y tibia de 154.5 mm, el pie no puede acercarse a menos de ≈ 38 mm del
  eje del fémur. La postura plegada de gateo antigua (pie en x = −52 con la coxa cerrada) ya no es alcanzable.
- **Phobos:** desde el 2026-12-13, `urdf/phobos/stair_climber_phobos.urdf` también lleva la tibia larga, con el
  calcetín normal.

## Cabeza nueva, sensores, casters y servos DS3225 (2026-12-13)

Justo exportó con Phobos un modelo solo con la cabeza nueva (diseño de un compañero) y sus piezas: la cabeza con
tapa (`head_v2.dae`), la Raspberry Pi Camera v1.3 (`camera_rpi_v13.dae`), el HC-SR04 (`hc_sr04.dae`) y la bola de
los casters (`caster_ball.dae`).

- **Colocación:** el frame de esa exportación mira hacia delante y tiene el origen en la cara superior, mientras que
  `head_link` mira hacia atrás. Todos los orígenes se han compuesto con un giro de π en z y un desplazamiento de
  (12.84, 0, 21.84) mm. En x, las orejas de los servos de cadera apoyan en los soportes de tornillos de la cabeza y
  su cuerpo en la pared (lo comprobó Justo en el visor). En z, es el ajuste de la carcasa antigua sobre la nueva
  (`estimado`). Los joints de las piernas no cambian.
- **Masas** (exportación de Justo):
  - cabeza: 320 g, con su tapa y con todo lo que va dentro (Raspberry Pi, batería y electrónica), sin el lastre
    frontal de 100 g (`front_ballast_kg`);
  - cámara 4 g, HC-SR04 10 g, cada caster 22 g;
  - inercia de la cabeza de la exportación; las de los sensores y los casters son estimadas.
- **Casters:** bola de Ø 20 mm en la posición del robot real (el soporte no está modelado). Sobresalen 23.7 mm por
  delante de la cara frontal y su parte más baja queda 16.7 mm por encima de la base de la cabeza. Por eso no tocan
  el suelo: ruedan por la contrahuella mientras la cabeza sube. Son un joint fijo con una esfera de colisión sin
  fricción (`mu = 0`), que es como se simula una bola que rueda en cualquier dirección.
- **Sensores en Gazebo** (el mundo necesita el sistema `Sensors`, ya está en `stairs.sdf`):

  | Sensor | Frame | Topic ROS 2 | Modelo |
  |---|---|---|---|
  | Cámara | `camera_optical_frame` | `/camera/image_raw`, `/camera/camera_info` | 640 × 480 a 30 Hz con el campo de visión completo. Datasheet de la v1.3: focal 3.60 mm, campo de visión 53.50° × 41.41°, así que fx = fy = 634.8 px, cx = 320, cy = 240 (intrínsecos explícitos). Ruido gaussiano σ 0.007 (estimado). Sin distorsión: falta calibrar la cámara real |
  | HC-SR04 | `ultrasonic_link` | `/front_distance` (`Range`), vía `stair_climber_sim_sensors` | Rejilla de 15 × 15 rayos (`gpu_lidar`) en el cono de 15°, 15 Hz, de 2 cm a 4 m (datasheet). El nodo `hc_sr04_sim` la convierte en el mismo `Range` que el driver real |

  `camera_link` y `ultrasonic_link` tienen +x hacia donde miran. El bridge es *lazy*: Gazebo solo renderiza la
  cámara mientras alguien se suscribe. La cámara real tiene **foco fijo de 1 m a infinito** (datasheet): a 20 cm
  la imagen saldrá desenfocada si no se reenfoca la lente, y Gazebo no simula el desenfoque.
- **Servos DS3225** (60 g, frente a los 42-45 g de los Parallax):
  - `*_hip_servo_link` y `*_femur_servo_link`: 45 → 63 g. La inercia se ha escalado con la masa, porque el
    DS3225 tiene casi el mismo tamaño que el Parallax (`estimado`).
  - `*_femur_link`: el servo de la tibia va dentro de la malla del fémur. Pasa a 82.75 g: los 22.75 g de la pieza
    más un DS3225 modelado como un bloque de 20 × 40 × 40.5 mm en el hueco del servo de la malla. Inercia
    combinada `estimada`; la de la pieza derecha es la izquierda en espejo.
- **Tapa:** la cabeza nueva incluye la tapa en la malla y en la masa, así que se ha quitado `head_lid_link`.
- **Colores:** piernas en rojo. Las mallas DAE llevan su propio color, que es el que usan RViz, Gazebo y el visor de
  VS Code, así que se ha cambiado dentro de los `.dae` de las piernas.
- **Masa total del modelo:** 848 g, más 100 g de lastre.
- Con la cabeza nueva, la base queda 2.9 mm más abajo respecto a las caderas. La postura de reposo y los emotes de
  subida bajan esos mismos 2.9 mm (ver el README de `stair_climber_locomotion`).

## Comprobación del cubo de 25 cm (`tools/envelope/envelope_video.py`)

Hay que repetirla cada vez que cambie una malla (STL/DAE), un límite de joint o la postura de reposo. El script
monta el URDF con xacro, coloca las mallas visuales con FK y comprueba en cada fotograma si alguna parte se sale
de un cubo de 250 mm fijo a `base_link`. Genera un vídeo con:
- las piezas que se salen, en rojo;
- la caja envolvente y lo que sobresale por cada cara;
- el % de fotogramas con todo el robot dentro.

```bash
cd ~/calleja_ws && source install/setup.bash        # para que xacro encuentre el paquete
python3 src/stair_climber/stair_climber_description/tools/envelope/envelope_video.py <modo> salida.mp4 [--np 8]
# modo: plegado | erguido | diagonal   (python3 ... -h para la ayuda)
```

- **Modos:**
  - `plegado`: postura plegada (`--fold h f t` para probar otra), reposo, barridos, marcha y subida (`climb_178`).
  - `erguido`: el robot de pie a su máxima altura, con el cubo recto apoyado en el suelo.
  - `diagonal`: lo mismo que `erguido`, con el cubo girado en vertical para maximizar los fotogramas dentro.
- **Requisitos:** numpy, scipy, matplotlib, pyyaml y ffmpeg. Tarda ≈ 2-3 min por vídeo con 12 procesos.
- **Origen de los datos:**
  - lee los límites del URDF;
  - lee la IK, la postura de reposo y la marcha del YAML de locomoción, y la subida de `stair_climber_emotes.yaml`;
  - la postura erguida la calcula: el pie más bajo alcanzable dentro de los límites, con la coxa cerrada.
- No comprueba colisiones entre piezas ni con el suelo.
- Vídeos ("Vitruvio") y resultados actuales: [`docs/envolvente/`](../docs/envolvente/README.md).

## Pendiente de verificar

- **Límites articulares:** definidos en el modelo; falta comprobar en el robot montado que el cero y el
  rango de cada servo (PWM 0.75-2.25 ms) coinciden con ellos, y qué tope del servo es 0 y cuál π.
- **Inercias de Phobos:** parecen expresadas en otro frame. En la tibia, el momento mayor está sobre su eje
  largo. Hay que recalcularlas desde el CAD.
- **Masas:** pesar el robot montado. Las masas de la cabeza, los sensores y los casters vienen de la exportación de
  Phobos; las de los servos de tibia y la posición del lastre están estimadas.
- **Altura de la cabeza respecto a las caderas** (z de la colocación de la cabeza nueva): estimada.
- **Tensión del UBEC:** decide el par de los DS3225 (2.40 N·m a 5 V, 2.75 N·m a 6.8 V).
- **Colisiones:** usan las mallas visuales completas. Simplificarlas si dan problemas de rendimiento o de
  contacto.
- **Fricción de los pies** y de los salientes de la cara frontal (están en diseño). El calcetín de TPU usa la
  fricción por defecto de Gazebo (μ = 1); falta un valor del TPU sobre la escalera.
- **Masa de la tibia larga y de los calcetines:** estimada (ver arriba); pesar las piezas impresas.
