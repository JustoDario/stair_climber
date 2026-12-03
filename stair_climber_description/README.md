# stair_climber_description

Robot description of Calleja: xacro, meshes, `ros2_control` configuration and the launch file to
visualise the model in RViz.

## Uso

```bash
# RViz + sliders to move the 6 joints (zero pose: legs straight down)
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
| `urdf/phobos/stair_climber_phobos.urdf` | Exportación original de Phobos, **sin usar**. Se guarda para comparar con futuras exportaciones del CAD |
| `config/stair_climber_controllers.yaml` | `joint_state_broadcaster` + `legs_controller` (`JointTrajectoryController`, 6 joints, posición) a 100 Hz |
| `meshes/dae/` | Mallas exportadas del CAD (metros). `*_bar_linkage` y `*_tibia_servo_horn` no se usan todavía |
| `rviz/robot.rviz` | Configuración de RViz (RobotModel + TF, frame fijo `base_link`) |

## Joints

Por pierna (`left_` en +y, `right_` en −y):

| Joint | Movimiento | Signo |
|-------|------------|-------|
| `*_hip_joint` | Abducción (lleva la pierna hacia el lado) | — |
| `*_femur_joint` | Flexión del fémur | Izquierda +θ y derecha −θ llevan el pie hacia atrás |
| `*_tibia_joint` | Flexión de la tibia (servo arriba + bar linkage, 1:1) | Espejado igual que el fémur |

Postura de gateo provisional en simulación: fémur ±1.95 rad y tibia ±1.45 rad (izquierda +, derecha −).
Con ella la cabeza apoya en los casters, los pies quedan unos 15 cm por detrás y las rodillas arriba
(calculada con FK y comprobada en Gazebo).

## Cambios respecto a la exportación de Phobos

- Rutas de meshes con `package://stair_climber_description/...`.
- El `base_link` de Phobos pasa a llamarse `head_link`. El nuevo `base_link` cumple REP-103 (el frame de
  Phobos miraba hacia atrás).
- `effort` = 0.268 N·m (datasheet del Parallax #900-00005 a 6 V). `velocity` = 5.51 rad/s
  (0.19 s/60°: es una **estimación** del diseño preliminar, falta medirla). Antes eran 0.
- `left_femur_link` no tenía `<inertial>`, y por eso Gazebo eliminaba la pierna izquierda. Se ha calculado
  desde su malla con densidad uniforme y la masa del fémur derecho. El mismo método reproduce los COM que
  exportó Phobos para las tibias.

## Pendiente de verificar

- **Límites articulares:** siguen en ±3.14 rad. El servo es de 180°, y falta definir el cero y el rango de
  cada joint. Ojo: la postura de gateo usa el fémur a 1.95 rad (112°) de la vertical.
- **Inercias de Phobos:** parecen expresadas en otro frame. En la tibia, el momento mayor está sobre su eje
  largo. Hay que recalcularlas desde el CAD.
- **Masas que faltan:** el servo de la tibia (44 g, sobre el fémur), la batería, la Raspberry Pi 3B y la
  electrónica. Ahora mismo el robot pesa ≈ 0.53 kg en el modelo (casters incluidos), frente a ≈ 0.65 kg estimados.
- **Ball casters:** diámetro, posición y masa son supuestos (Ø 15 mm a ±3 cm del centro de la cabeza).
- **Colisiones:** usan las mallas visuales completas. Simplificarlas si dan problemas de rendimiento o de
  contacto.
- **Fricción de los pies** y de los salientes de la cara frontal (están en diseño).
