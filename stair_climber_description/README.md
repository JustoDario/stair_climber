# stair_climber_description

Robot description of Calleja: xacro, meshes, `ros2_control` configuration and the launch file to
visualise the model in RViz.

## Uso

```bash
# RViz + sliders to move the 6 joints (each slider is limited to the servo range, see Joints)
ros2 launch stair_climber_description robot_state_publisher.launch.py
# Arguments: use_sim_time:=false  jsp_gui:=true  rviz:=true  use_casters:=false  servo_effort:=0.268 (N m)  front_ballast_kg:=0.0  foot:=normal|large
```

## Contenido

| Archivo | Descripción |
|---------|-------------|
| `robots/stair_climber.urdf.xacro` | Punto de entrada. Raíz `base_link` (REP-103: x hacia la cara frontal de la cabeza, z arriba) unida por un joint fijo (yaw π) a `head_link` |
| `urdf/stair_climber_body.urdf.xacro` | Cabeza y piernas, convertidas desde la exportación de Phobos |
| `urdf/casters.urdf.xacro` | 2 ball casters bajo la cabeza (esferas sin fricción). **Medidas supuestas**. La simulación ya no los usa por defecto (`use_casters:=false` en `stair_climber_bringup`, 2026-12-07) |
| `robots/stair_climber.urdf.xacro` (`front_ballast_kg`) | Lastre opcional pegado a la pared frontal de la cabeza: caja de 20 × 60 × 15 mm en (25, 0, −20) mm de `base_link`. **Posición y tamaño estimados**: en el robot real la electrónica irá centrada en el frente y, si hace falta, unos 100 g más. La subida en simulación necesita 0.1 kg |
| `urdf/ros2_control.urdf.xacro` | 6 joints con interfaz de posición + plugin `gz_ros2_control` y postura inicial de simulación |
| `urdf/phobos/stair_climber_phobos.urdf` | Exportación de Phobos con los límites, la convención de ángulos y el servo de cadera corregidos. **No la usa ningún launch**; sirve para comparar con futuras exportaciones del CAD |
| `config/stair_climber_controllers.yaml` | `joint_state_broadcaster` + `legs_controller` (`JointTrajectoryController`, 6 joints, posición) a 100 Hz |
| `meshes/dae/` | Mallas exportadas del CAD (metros); la tibia larga y los calcetines salen de los STL de Justo (ver abajo). `*_bar_linkage` y `*_tibia_servo_horn` no se usan todavía |
| `rviz/robot.rviz` | Configuración de RViz (RobotModel + TF, frame fijo `base_link`) |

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
- `effort` = 0.268 N·m (datasheet del Parallax #900-00005 a 6 V). `velocity` = 5.51 rad/s
  (0.19 s/60°: es una **estimación** del diseño preliminar, falta medirla). Antes eran 0.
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
- Tapa inferior de la cabeza (2026-12-08): la malla `Pieza_Simetrica.dae` (visual y colisión) incluye una placa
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
- **Phobos:** `urdf/phobos/stair_climber_phobos.urdf` sigue con la tibia antigua; la tibia nueva solo está en el xacro.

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
- **Masas que faltan:** el servo de la tibia (44 g, sobre el fémur), la batería, la Raspberry Pi 3B y la
  electrónica. Ahora mismo el robot pesa ≈ 0.53 kg en el modelo (casters incluidos), frente a ≈ 0.65 kg estimados.
- **Ball casters:** el modelo aún usa valores supuestos (esfera de Ø 15 mm a ±3 cm del centro de la cabeza,
  sobresaliendo 15 mm). Pieza real: bola de Ø 20 mm, conjunto de 24 mm de alto y 30 × 30 mm; la cabeza se
  rediseñará para alojarlo y que solo sobresalgan los 7 mm inferiores de la bola. Falta su masa y posición.
- **Colisiones:** usan las mallas visuales completas. Simplificarlas si dan problemas de rendimiento o de
  contacto.
- **Fricción de los pies** y de los salientes de la cara frontal (están en diseño). El calcetín de TPU usa la
  fricción por defecto de Gazebo (μ = 1); falta un valor del TPU sobre la escalera.
- **Masa de la tibia larga y de los calcetines:** estimada (ver arriba); pesar las piezas impresas.
