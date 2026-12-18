# stair_climber_climb_tuner_gui

GUI de escritorio (C++/Qt5) del **calibrador de la subida** (`stair_climber_locomotion/climb_tuner`). El calibrador
corre en el robot y esta GUI en el portátil, con un **gemelo digital** en RViz (opcional: `rviz:=true`). Sirve para ajustar la subida del
robot real fase a fase. Qué hace cada fase y cada parámetro: sección «Calibrar la subida en el robot real» del
[README de stair_climber_locomotion](../stair_climber_locomotion/README.md).

**Solo para el portátil:** la Pi no tiene Qt, así que `calleja build all` no compila este paquete (`PC_ONLY_PKGS`).

## Uso

```bash
# En la Pi
calleja climb
# En el portátil (ROS_DOMAIN_ID 42 y descubrimiento por IP solo para estos nodos)
ros2 launch stair_climber_climb_tuner_gui climb_tuner_gui.launch.py robot_ip:=<IP de Tailscale de la Pi>
```

![GUI del calibrador de la subida](doc/climb_tuner_gui.png)

Flujo recomendado, con el robot delante de la escalera:

1. **Fase 1:** baja `ciclos` hasta que el robot llegue justo a la contrahuella y se cuadre. Si la marcha es lenta,
   acorta `t_empuje`. Pulsa **Ejecutar la fase**.
2. Si sale bien, pulsa **Siguiente ▶** y **Ejecutar la fase**: cada fase empieza donde acabó la anterior (● en la
   lista = los pies están en el inicio de esa fase). Si sale mal, **PARAR**, coloca el robot, pulsa **Ir al inicio
   de la fase**, cambia los parámetros y repite.
3. Anota cada intento (**Salió bien** / **Falló** + texto). Queda en la Pi con los parámetros de la fase.
4. **Guardar (Ctrl+S)** cuando quieras: guarda también una receta a medias. Al volver a arrancar `calleja climb` se
   parte de ella.
5. Al final, **Subida entera** (con o sin «Pausar entre fases» + **Continuar**) para probar la secuencia completa.

- **PARAR:** botón rojo, espacio o Esc. El robot se para en menos de 1 s (pasos de 1 s) y se queda donde está.
- **Velocidad global:** factor 0.2-1.0 sobre todos los tiempos, para probar despacio. No cambia la receta.
- **Parámetros:** se escriben y se aplican con Intro. Las listas van separadas por comas. El robot rechaza los valores
  fuera de rango, y lo dice en el registro. «Valores por defecto de esta fase» vuelve a los de `climb_178`.
- **Margen a los límites:** para la fase seleccionada, el margen mínimo de cada joint a su límite del URDF, en grados
  (naranja < 5°, rojo = fuera; con la IK y el URDF de este portátil). El robot lo comprueba otra vez antes de mover.
- **Avanzado, keyframes:** la tabla muestra los keyframes de la fase. Al editar una celda, ese keyframe queda fijado
  (amarillo) y sustituye al generado. Con «Simétrico», la otra pierna copia el cambio. «Quitar las ediciones» vuelve a
  los generados. La primera fila es el final de la fase anterior y no se edita.
- **Vista previa** (con `rviz:=true`): el deslizador y **Reproducir** mueven el gemelo de RViz por la fase seleccionada (IK del
  portátil). El gemelo es el modelo sólido. El modelo translúcido es el robot, con lo que se le manda (sin sensores
  de posición: no es medido).
- **Registro:** órdenes, respuestas y avisos del `climb_tuner` y del KT (puntos que no alcanza, tramos frenados...).

## Argumentos del launch

| Argumento | Por defecto | Qué hace |
|---|---|---|
| `robot_ip` | (vacío) | IP de la Pi (`ROS_STATIC_PEERS`). La Pi tiene que conocer la del portátil (`CALLEJA_PEERS` en `/etc/calleja.env`) |
| `domain_id` | 42 | `ROS_DOMAIN_ID` del robot (en Gazebo, el de la simulación) |
| `recipe` | `real` | `real`: al guardar, la GUI escribe también `config/climb_178_real.yaml` y el emote `climb_178_real` en el repo del portátil. `sim`: no escribe nada |
| `rviz` | `false` | `true`: abre también RViz con el gemelo y el robot. Por defecto no, porque con el robot real su tráfico carga la Pi 3B y retrasa los controladores (2026-12-17; sin RViz el calibrador funcionó bien). En Gazebo se puede usar sin problema |
| `robot_name` | `stair_climber` | Namespace del robot |

## Interfaces

| Interfaz | Tipo | |
|---|---|---|
| `/stair_climber/climb_tuner` (parámetros) | `fase.<fase>.<parámetro>`, `comun.*`, `editados.<fase>`, `velocidad` | lectura al conectar y escritura |
| `/stair_climber/climb_tuner/command` (pub) | `std_msgs/String` | `ir_inicio K`, `ejecutar K`, `ejecutar_desde K [pausa]`, `continuar`, `parar` |
| `/stair_climber/climb_tuner/state` (sub) | `std_msgs/String` (JSON) | estado, fase, progreso, mensaje |
| `/stair_climber/climb_tuner/nota` (pub) | `std_msgs/String` | notas de los intentos |
| `/stair_climber/climb_tuner/guardar` (cliente) | `std_srvs/Trigger` | guardar en el robot |
| `/twin/joint_states` (pub) | `sensor_msgs/JointState` | gemelo (con `robot_state_publisher` en `/twin`, frames `twin/...`) |
| `/rosout` (sub) | `rcl_interfaces/Log` | avisos del `climb_tuner` y del KT |

## Dependencias

`stair_climber_locomotion` (librería `climb_recipe` e IK de la pierna), `lsrc_mov_control`, `pluginlib`, `rclcpp`,
`sensor_msgs`, `std_msgs`, `std_srvs`, `urdf`, Qt5 (`qtbase5-dev`), y para el launch `robot_state_publisher`, `rviz2`,
`tf2_ros`, `xacro` y `stair_climber_description`.
