# stair_climber_description

Robot description of Calleja: xacro, meshes, `ros2_control` configuration and the launch file to
visualise the model in RViz.

## Uso

```bash
# RViz + sliders to move the 6 joints (each slider is limited to the servo range, see Joints)
ros2 launch stair_climber_description robot_state_publisher.launch.py
# Arguments: use_sim_time:=false  jsp_gui:=true  rviz:=true  use_casters:=true
```

## Contenido

| Archivo | Descripción |
|---------|-------------|
| `robots/stair_climber.urdf.xacro` | Punto de entrada. Raíz `base_link` (REP-103: x hacia la cara frontal de la cabeza, z arriba) unida por un joint fijo (yaw π) a `head_link` |
| `urdf/stair_climber_body.urdf.xacro` | Cabeza y piernas, convertidas desde la exportación de Phobos |
| `urdf/casters.urdf.xacro` | 2 ball casters bajo la cabeza (esferas sin fricción). **Medidas supuestas** |
| `urdf/ros2_control.urdf.xacro` | 6 joints con interfaz de posición + plugin `gz_ros2_control` y postura inicial de simulación |
| `urdf/phobos/stair_climber_phobos.urdf` | Exportación de Phobos con los límites, la convención de ángulos y el servo de cadera corregidos. **No la usa ningún launch**; sirve para comparar con futuras exportaciones del CAD |
| `config/stair_climber_controllers.yaml` | `joint_state_broadcaster` + `legs_controller` (`JointTrajectoryController`, 6 joints, posición) a 100 Hz |
| `meshes/dae/` | Mallas exportadas del CAD (metros). `*_bar_linkage` y `*_tibia_servo_horn` no se usan todavía |
| `rviz/robot.rviz` | Configuración de RViz (RobotModel + TF, frame fijo `base_link`) |

## Joints

Por pierna (`left_` en +y, `right_` en −y):

| Joint | Movimiento | Límites izquierda / derecha (rad) | Poses de referencia |
|-------|------------|-----------------------------------|---------------------|
| `*_hip_joint` | Abducción (lleva la pierna hacia el lado) | [0, 2.0908] / [1.0508, π] | π/2 = pierna en el plano sagital; izq. 0 / der. π = pierna 90° hacia fuera; izq. 2.0908 / der. 1.0508 = 30° hacia dentro |
| `*_femur_joint` | Flexión del fémur | [0, π] / [0, π] | izq. 0 / der. π = rodilla vertical hacia abajo; π/2 = rodilla horizontal hacia atrás; izq. π / der. 0 = rodilla vertical hacia arriba |
| `*_tibia_joint` | Flexión de la tibia (servo arriba + bar linkage, 1:1) | [0, 2.2] / [0.94159, π] | izq. 2.2 / der. 0.94159 = tibia plegada; izq. 0 / der. π = tibia abierta |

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
- Servo de cadera fijo: nuevo link `*_hip_servo_link` (con la malla, la masa y la colisión que antes
  tenía `*_hip_link`) unido a la cabeza por `*_hip_servo_fixed`, con el `origin` original de `*_hip_joint`.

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
- **Fricción de los pies** y de los salientes de la cara frontal (están en diseño).
