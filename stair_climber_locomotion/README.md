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
# Simulación + controladores + gateo (locomotion:=false para no lanzar el gateo). Los parámetros del YAML se
# calibraron con servo_effort:=5.0 y front_ballast_kg:=0.1
ros2 launch stair_climber_bringup simulation.launch.py servo_effort:=5.0 front_ballast_kg:=0.1

# Teleoperación con el teclado (teclas: ver la tabla de abajo)
ros2 run teleop_twist_keyboard teleop_twist_keyboard

# Emote de prueba: levantar los dos pies 30 mm y bajarlos
ros2 action send_goal /stair_climber/execute_emote lsrc_interfaces/action/ExecuteEmote "{emote_name: lift_feet}"

# Subida de un peldaño de 150 mm (ver "Subida"): robot delante de la escalera de prueba y lastre de 100 g
ros2 launch stair_climber_bringup simulation.launch.py x:=0.30 y:=2.0 servo_effort:=5.0 front_ballast_kg:=0.1
ros2 action send_goal --feedback /stair_climber/execute_emote lsrc_interfaces/action/ExecuteEmote "{emote_name: climb_150}"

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

## Gait de gateo (estimado: ajustado en simulación el 2026-12-08)

Desde el 2026-12-07 el robot **no lleva casters**: la placa inferior de la cabeza apoya en el suelo (z = −41.9 mm
respecto al eje de la cadera). Lleva además un **lastre frontal de 100 g** (`front_ballast_kg:=0.1`), que la
subida necesita (ver "Subida"). Las pruebas de esta sección se hicieron así y con `servo_effort:=5.0`.

- Las dos piernas empujan a la vez (`gait_phases: [0, 0]`), con **trayectorias simétricas**: no hay trim por
  pierna (`leg_step_scale`). Un trim ajustado en simulación compensa el reparto de masas del modelo, que no será
  el del robot real.
- **Principio:** el stance solo usa la parte de la zancada que queda por delante del centro de masas, con el pie
  de x = +15 a x = −10 mm respecto al eje de la cadera. Así los pies cargan el peso (la cabeza casi se levanta) y
  empujan sin resbalar.
  - Con zancadas largas (pie hasta x = −95), al final del stance la cabeza carga casi todo el peso y su fricción
    frena. El avance depende entonces del deslizamiento, y cualquier asimetría del modelo se convierte en giro.
  - Para poner el pie en x = +15 el fémur necesita la coxa abierta: los pies van 80 mm más hacia fuera
    (y = ±117.6 mm).
- **Standby = postura de marcha** (`leg.<name>.standby_mm`: x = 2.5, coxa abierta, z = −42.5). Con un standby
  distinto al de la marcha, el primer paso arrastra los pies por el suelo y el robot gira ≈ 12° al arrancar.
- **Resultados en Gazebo** (`cmd_vel` vx = 0.05 m/s, suelo μ = 1, lastre 100 g, mismas trayectorias en las dos
  piernas):

| Stance (x del pie) | Parámetros (forward) | Avance | Giro |
|---|---|---|---|
| +5 → −95 mm (coxa abierta todo el ciclo) | duty 0.75, 0.6 Hz, paso 100, altura 35 | +146 mm/12 s | +50° |
| +5 → −95 mm, la coxa se abre solo en el swing (`step_out_mm: 80`) | ídem | +143 mm/12 s | +88° (sin lastre) |
| Gait anterior: −22 → −82 mm (coxa cerrada) | duty 0.9, 0.8 Hz, paso 60, altura 12 | +25 mm/12 s | +16° |
| **+15 → −10 mm (elegido), standby = postura de marcha** | duty 0.4, 0.7 Hz, paso 25, altura 27 | **+161 mm/16 s** | **+1.1°** (lateral 0.2 mm) |
| ídem, standby con la coxa cerrada | ídem | +84 mm/12 s | −11° (todo en el primer paso) |
| +15 → −10 mm con ciclos de emote (sin `cmd_vel`) | 2 s por ciclo | ≈ 23 mm por ciclo | +2.2° en 8 ciclos |

### Retroceder y girar sobre sí mismo (2026-12-08, con la tapa inferior de la cabeza)

Mismo principio que al avanzar: stance corto alrededor del standby (por delante del centro de masas) y swing de
27 mm. Los parámetros anteriores (duty 0.75, 0.8 Hz, paso 40, altura 20) eran los de la postura de gateo antigua.

| Movimiento (`cmd_vel`) | Parámetros | Resultado |
|---|---|---|
| Avanzar (vx = 0.05), con tapa | duty 0.4, 0.7 Hz, paso 25, altura 27 | +323 mm/30 s, −2.0°, lateral 3.6 mm |
| Retroceder (vx = −0.05), parámetros anteriores | duty 0.75, 0.8 Hz, paso 40, altura 20 | −189 mm/16 s, +6.4°, lateral 10.6 mm |
| Retroceder, variantes probadas | duty 0.4-0.75, paso 25-35, altura 27 | −142 a −212 mm/16 s, giro ≤ 0.7°, lateral ≤ 2.3 mm |
| Retroceder, paso 45 | duty 0.5, 0.7 Hz, paso 45, altura 27 | −568 mm/30 s, pero +3.3° y 17 mm de lateral |
| **Retroceder (elegido)** | duty 0.4, 0.7 Hz, paso 35, altura 27 | **−449 mm/30 s, +0.4° a +0.9°, lateral 4-4.5 mm** |
| Girar a la izquierda (wz = 0.5), parámetros anteriores | duty 0.75, 0.8 Hz, paso 40, altura 20 | +54° en 16 s |
| **Girar (elegido)**, izquierda / derecha | duty 0.5, 0.7 Hz, paso 35, altura 27 | **+80 a +87° / −79° en 20 s** |

- **Giros:** el robot gira siempre alrededor del mismo punto, unos 20 mm por delante de `base_link` (≈ 18 mm por
  detrás de la cara frontal). Por eso `base_link` se desplaza 15-25 mm en un giro de 90°: es un giro sobre sí
  mismo, no deriva.
- **Avanzar en curva** (vx y wz a la vez, arco `v + ω × r` del framework): gira ≈ 3 veces menos de lo pedido.
  Con wz/vx = 3 m⁻¹ (radio pedido de 333 mm) sale un radio de ≈ 1 m (+10.6° en 186 mm; −11.2° en 192 mm a la
  derecha). Corregirlo necesita un cambio en el framework (ganancia del arco), no en estos parámetros.

- **Pendiente:**
  - probar la sensibilidad a un centro de masas distinto (sin lastre o con el lastre desplazado).

## Subida (emote `climb_150`, estimado: calibrado en simulación el 2026-12-08)

Calibrado con la cabeza **con tapa inferior** (fondo liso, ver el README de `stair_climber_description`).

Sube **un** peldaño de 150 mm (`test_stairs_150` de `stairs.sdf`). Es en lazo abierto, sin sensores, y las dos
piernas hacen siempre lo mismo.
- **Arranque y final:** empieza y acaba en la postura de marcha.
- **Escalera entera:** se manda una vez por peldaño. Antes de subir, el propio emote anda hasta la contrahuella y
  se cuadra contra ella. Funciona partiendo hasta ≈ 250 mm de la contrahuella y hasta ≈ 30° torcido.
- **Duración:** 131 s por peldaño.

Las fases están comentadas en `config/stair_climber_emotes.yaml`:

1. **Aproximación y alineación (idea de Justo):**
   - 16 ciclos de la marcha;
   - cuando la cabeza toca la contrahuella, los ciclos que sobran solo la empujan contra ella y la ponen recta;
   - así todas las subidas empiezan desde la misma postura.
2. **Elevación:**
   - cada pierna se adelanta con la coxa abierta (pie a x = +12 mm);
   - con los pies en x = 0, las dos empujan hacia abajo cerrando la coxa;
   - la cabeza sube pegada a la contrahuella hasta quedar por encima de la huella.
3. **Avance:** el frente entra en la huella; la cabeza se baja plana sobre la huella con los pies en el suelo de abajo.
4. **Tres ciclos de re-paso + empuje:**
   - cada pie se adelanta por turnos a x = −15 mm (z = −190);
   - los dos empujan hasta x = −100 mm con los pies 6 mm más hondos (z = −196). Así la parte trasera de la cabeza
     se levanta de la arista y solo arrastra su parte delantera sobre la huella.
5. **Piernas arriba:**
   - el cuerpo baja sobre la huella;
   - cada pierna sube a la huella con la coxa abierta, en la postura de inicio de stance de la marcha (x = +15);
   - 4 ciclos de marcha meten el robot en la huella.

```bash
# Escalera de prueba entera (3 peldaños): robot delante de la escalera, lastre de 100 g
ros2 launch stair_climber_bringup simulation.launch.py x:=0.30 y:=2.0 servo_effort:=5.0 front_ballast_kg:=0.1
for i in 1 2 3; do
  ros2 action send_goal /stair_climber/execute_emote lsrc_interfaces/action/ExecuteEmote "{emote_name: climb_150}"
done
```

Resultados (servos de 5 N·m, es decir, sin límite de par):

| Prueba | Resultado |
|---|---|
| Alineación sola (4 ciclos), arrancando a 0°, +10° y −15° | Yaw final 0.6-0.8°, esquinas frontales a ≤ 2 mm de la contrahuella |
| Aproximación de 12 ciclos pegado a la contrahuella | Se queda cuadrado, sin trepar por la pared |
| 1 peldaño, μ escalera 1.0, desde +10° y −15° (versión anterior con arrastre final) | Sube entera |
| 1 peldaño, μ escalera 0.4, desde −15° a ≈ 120 mm | Se cuadra (0.6°), sube y anda sobre la huella (yaw 13°) |
| 3 peldaños seguidos, μ 1.0, arrancando a +10° (versión final, 2 veces: registro y vídeo) | Sube los 3; en cada contrahuella se vuelve a cuadrar (0.6°); acaba 133-150 mm dentro de la meseta, yaw 9-10° |
| 1 peldaño, versión final | Pie izquierdo en la huella con 33 mm de margen; yaw 8° al acabar |
| Lastre 0 o 50 g, μ 1.0 | Cae hacia atrás (en la elevación o en el re-paso) |
| **Con tapa**, versión anterior (empuje a z = −190), 1 peldaño desde +10° y 0° | Cae: el giro sube a 16-40° y solo entra 35-60 mm en la huella |
| **Con tapa**, empuje a z = −196 / −200 / −204, 1 peldaño desde 0° | Acaba 170 / 163 / 161 mm dentro de la huella, yaw 11-12° |
| **Con tapa**, 3 peldaños (z = −196 desde +10° y 0°; z = −200 desde +10°) | Sube los 3 en las tres pruebas; se cuadra en cada contrahuella (0.0-0.2°); acaba 159-162 mm dentro de la meseta, yaw 14-15° |
| **Con tapa**, 3 peldaños con el emote del repo, desde +10° (vídeo) | Sube los 3; 131 mm dentro de la meseta, yaw 12.7° |

Las filas sin "con tapa" son de la versión con el fondo de la cabeza abierto (antes del 2026-12-08, tarde).
Pendiente de repetir con tapa: μ 0.4 y lastre de 0 o 50 g.

- **Clave:** el centro de masas tiene que quedar por delante de los pies (elevación) y por delante de la arista
  (re-paso con un solo pie apoyado). De ahí el lastre en la pared frontal.
- Durante el re-paso, los pies tienen que estar casi verticales (x = −15). Con x = +10, la reacción de la pierna
  empuja el cuerpo hacia atrás: con μ = 0.4 la cabeza resbala y cae.
- **Arrastre final:** la versión anterior acababa arrastrando las piernas a la postura de gateo mientras cerraba
  la coxa con los pies apoyados. Eso añadía ≈ 20° de giro y dejaba el pie izquierdo fuera de la huella, y el robot
  caía en el segundo peldaño. Por eso se quitó.
- **Piernas arriba:** con dos ciclos de empuje y las piernas en x = −10, el robot quedaba más atrás y ≈ 15°
  torcido. El pie izquierdo (abierto 180 mm del centro) caía en la arista. En el tercer peldaño se quedó fuera de
  la huella, solo empujaba el pie derecho y el robot giró hasta 39°. Con tres empujes y las piernas en x = +15,
  cae con 33 mm de margen.
- **Tapa inferior:** con el fondo abierto, la cabeza solo tocaba la arista con dos nervios internos. Con el fondo
  liso, si el robot va torcido, el lado más retrasado de la tapa roza la arista y lo tuerce más en cada empuje
  (hipótesis). La versión con el empuje a z = −190 fallaba en 5 de 5 pruebas con tapa (con masas de 7 y 40 g,
  con una malla más fina y con una `box`), y la versión sin tapa subía. Con los pies 6 mm más hondos, la parte
  trasera no toca la arista mientras empuja.
- **Giro residual:** la subida acaba ≈ 10-15° torcida, por el deslizamiento al pasar la arista y en los empujes.
  La alineación del siguiente peldaño lo corrige.

## Teleoperación con el teclado (`teleop_twist_keyboard`)

| Tecla | Movimiento |
|---|---|
| `i` | Avanzar recto |
| `u` / `o` | Avanzar girando a la izquierda / derecha (arco) |
| `j` / `l` | Girar sobre sí mismo a la izquierda / derecha |
| `,` | Retroceder (recto desde el 2026-12-08, ver "Retroceder y girar") |
| `k` o soltar | Parar (standby a los 0.6 s sin teclas) |

La velocidad (`q`/`z`) no cambia la del robot: el gait usa los parámetros del YAML. Sí cambia la curvatura del
arco (`angular / linear`).

## Dependencias

`lsrc_mov_control` y `lsrc_interfaces` (repositorio `legged_servo_robot_control`, se importa con
`thirdparty.repos`), `pluginlib`, `rclcpp`.
