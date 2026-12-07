# stair_climber_locomotion

Gateo (F0) de Calleja con [legged_servo_robot_control](https://github.com/JustoDario/legged_servo_robot_control)
(`lsrc`): la configuración del robot para el framework, sus emotes y la **IK de la pierna** como plugin.

```
/cmd_vel ──► foot_trajectory_generator ──► kinematic_translator ──► /legs_controller (JointTrajectoryController)
             (lsrc: gait CPG, emotes)       (lsrc + StairClimberLegIK)
```

El paquete se creó con `ros2 run lsrc_mov_control create_robot_package stair_climber --configuration biped`.

## Uso

```bash
# Simulación + controladores + gateo (locomotion:=false para no lanzar el gateo)
ros2 launch stair_climber_bringup simulation.launch.py

# Teleoperación con el teclado (teclas: ver la tabla de abajo)
ros2 run teleop_twist_keyboard teleop_twist_keyboard

# Emote de prueba: levantar los dos pies 30 mm y bajarlos
ros2 action send_goal /stair_climber/execute_emote lsrc_interfaces/action/ExecuteEmote "{emote_name: lift_feet}"

# Solo la locomoción (con la simulación o el robot ya en marcha)
ros2 launch stair_climber_locomotion stair_climber_locomotion.launch.py use_sim_time:=true
```

## Topics e interfaces

Los nodos van en el namespace `/stair_climber` (argumento `robot_name`).

| Interfaz | Tipo |
|---|---|
| `/cmd_vel` (sub) | `geometry_msgs/Twist`: avanzar, retroceder, avanzar en arco y girar sobre sí mismo. Otros movimientos se ignoran. |
| `/stair_climber/execute_emote` (action) | `lsrc_interfaces/ExecuteEmote` |
| `/stair_climber/shutdown` (srv) | `std_srvs/Trigger`: vuelve al standby y deja de mover |
| `/legs_controller/follow_joint_trajectory` (action client) | Trayectorias de los 6 joints |
| `/robot_description` (sub) | Límites de los joints (del URDF) |

## Archivos

| Archivo | Contenido |
|---|---|
| `config/stair_climber_locomotion.yaml` | Patas, joints, origen de cada pata (eje de la cadera), postura de standby, parámetros de la IK y del gait |
| `config/stair_climber_emotes.yaml` | Emotes (trayectorias de los pies). Aquí irá la subida F1-F6 |
| `src/stair_climber_leg_ik.cpp` | IK analítica de la pierna (cadera + fémur + tibia) |

## IK de la pierna

- **Cadera:** gira el plano de la pierna alrededor del eje x hasta que el pie queda en ese plano (a
  `lateral_offset_mm` del eje de la cadera, con el pie por debajo).
- **Fémur y tibia:** cadena plana de 2 eslabones desde el eje del fémur (`femur_pivot_mm`) hasta la punta de
  la tibia. Se elige la solución con la rodilla hacia arriba (`knee_sign`).
- Devuelve los ángulos con la convención del URDF (ángulo del servo en [0, π]; π/2 = pierna en el plano
  sagital). El KT los recorta a los límites del URDF.
- Los parámetros (`ik.left.*`, `ik.right.*`) se midieron sobre el URDF con cinemática directa (2026-12-07).
  El "pie" es el vértice de la malla de la tibia más alejado de su eje. Izquierda y derecha difieren un poco
  por el CAD. **Comprobación [verificado]:** en 4000 posturas aleatorias dentro de los límites,
  FK(IK(p)) = p con un error máximo de 0.003 mm. En Gazebo, el standby da la postura de gateo con un error
  < 1e-4 rad.
- **Si cambia la malla de la tibia (tibia más larga) o el CAD, hay que volver a medir estos parámetros.**

## Gait de gateo (estimado: ajustado en simulación el 2026-12-07)

- Las dos piernas empujan a la vez (`gait_phases: [0, 0]`).
- **Standby:** postura de gateo con los pies 3 mm por debajo de su posición de contacto. Sin esa presión, el
  robot derivaba parado (≈ 0.9 mm/s y ≈ 0.7°/s) porque solo apoyaba de verdad un pie y los casters no tienen
  fricción. Con ella queda inmóvil.
- **Avanzar recto:** stance largo (duty 0.9), swing bajo (12 mm) y un trim por pierna
  (`leg_step_scale: [0.85, 1.0]`: el paso izquierdo es un 15 % más corto) que compensa la desviación a la derecha.
- **Corregir el rumbo a mano:** avanzar girando a la vez (arco). Cada pie sigue la velocidad de su cadera, así que
  el paso exterior es más largo que el interior.
- **Resultados en Gazebo** (`cmd_vel` constante, escalera del Lab III, casters supuestos de Ø 15 mm):

| Movimiento | Parámetros | Resultado |
|---|---|---|
| Avanzar, 16 s | duty 0.9, 0.8 Hz, paso 60 mm, altura 12 mm, trim [0.85, 1.0] | +203 mm, lateral 5.6 mm, giro −0.6° |
| Avanzar sin trim, 8 s | ídem sin trim | +97 mm, giro −6.6° |
| Avanzar, primer ajuste, 8 s | duty 0.75, paso 40 mm, altura 20 mm | +61 mm, giro −24.6° |
| Arco izquierda / derecha, 8 s (vx 0.1, wz ±0.3) | avanzar + giro | +72 mm y +9.3° / +80 mm y −11.9° |
| Retroceder, 8 s | duty 0.75, 0.8 Hz, paso 40 mm, altura 20 mm | −52 mm, lateral +70 mm, giro +31° |
| Girar a la izquierda / derecha, 8 s | ídem | +29° / −13° |
| Patas alternas (fases 0, π) | duty 0.75 | no avanza (−7 mm) |

- **Problemas conocidos:**
  - Retroceder se desvía mucho y ni el trim ni los arcos lo corrigen (probado con duty 0.6-0.75, pasos de
    25-40 mm y trims de 0.7). Para dar la vuelta, mejor girar sobre sí mismo.
  - Causa probable de las desviaciones (**hipótesis**): mientras los dos pies están en el aire, la cabeza solo
    apoya en los 2 casters, que están **en línea** (y = 0), y el robot vuelca de lado (roll de hasta 0.06 rad
    medido durante el gateo). Un apoyo lateral en la cabeza (tercer apoyo o casters lado a lado) lo evitaría.
  - El trim es de la simulación: en el robot real habrá que ajustarlo de nuevo.
- Faltan los casters reales (Ø 20 mm, sobresalen 7 mm) y la tibia nueva: cuando estén, hay que volver a medir
  la IK y la postura y repetir estas pruebas.

## Teleoperación con el teclado (`teleop_twist_keyboard`)

| Tecla | Movimiento |
|---|---|
| `i` | Avanzar recto |
| `u` / `o` | Avanzar girando a la izquierda / derecha (arco) |
| `j` / `l` | Girar sobre sí mismo a la izquierda / derecha |
| `,` | Retroceder (se desvía, ver arriba) |
| `k` o soltar | Parar (standby a los 0.6 s sin teclas) |

La velocidad (`q`/`z`) no cambia la del robot: el gait usa los parámetros del YAML. Sí cambia la curvatura del
arco (`angular / linear`).

## Dependencias

`lsrc_mov_control` y `lsrc_interfaces` (repositorio `legged_servo_robot_control`, se importa con
`thirdparty.repos`), `pluginlib`, `rclcpp`.
