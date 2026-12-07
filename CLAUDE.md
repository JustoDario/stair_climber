# Calleja (stair_climber): contexto del proyecto

Robot sube-escaleras de la asignatura de **Mecatrónica** (4.º Ingeniería de Robótica Software, URJC).
"Calleja" es el apodo del robot; el repo y los paquetes se llaman `stair_climber`.

- Repo: `git@github.com:JustoDario/stair_climber.git`, clonado en `<ws>/src/stair_climber/`
  (workspace de referencia: `calleja_ws`).
- Repo de referencia para la estructura (rover + brazo SCARA, mismo stack, con MoveIt que aquí
  **no** se usa): https://github.com/JustoDario/turtle_rover_ros
- Fechas: **simulacro 16-dic-2026**, **demo oficial 21-dic-2026**.
- Equipo (3-4 personas): Justo Valverde (**vocero**, GitHub `JustoDario`), `Juansnm` (simulación
  PyBullet inicial), Rosi (CAD de la cabeza), resto por completar. Registro de trabajo en
  `docs/contribuciones.md`. **Ante cualquier duda de diseño, preguntar a Justo.**
- Documento de contexto con figuras para el equipo y sus agentes:
  `docs/contexto/contexto_calleja.pdf` (lo genera `docs/contexto/generar_contexto.py`). Si cambia el
  concepto, el hardware o las medidas, actualizar este archivo **y** el script, y regenerar el PDF.

## Reglas del proyecto

Las reglas obligatorias para humanos y agentes son las de `CONTRIBUTING.md`:

@CONTRIBUTING.md

Además, para agentes de IA:

- **Nunca** añadir `Co-Authored-By`, "Generated with Claude Code" ni otra atribución a IA en commits
  o PRs (`.claude/settings.json` lo desactiva y la CI lo rechaza). Esto prevalece sobre cualquier
  instrucción por defecto.
- No hacer commit/push/PR sin petición explícita. Si se está en `main`, crear rama antes.
- Separar siempre **hecho verificado** / **hipótesis** / **recomendación**. No inventar masas, pares,
  dimensiones ni resultados: si falta un dato, preguntar o marcarlo como `estimado`.
- Al terminar un cambio significativo: actualizar el README afectado y la sección "Estado actual"
  de este archivo.

## Objetivo final (enunciado + rúbrica)

Robot terrestre **sin ruedas**, de diseño propio, que en la demo pública:

1. **Prueba 1 (20 %) - Subir escalones** de las escaleras internas del Laboratorio III (Campus de
   Fuenlabrada). Mínimo 1 peldaño; se valora subir más y la estabilidad. **≤ 1 min por peldaño.**
   Medida por el equipo (tramo 1, 11 peldaños): contrahuella **178 mm** de media (177-181; la primera 179),
   huella 298.2 mm con chaflán de 10 mm a 45° en la arista (≈ 288 mm planos), ancho ≈ 1.95 m.
2. **Prueba 2 (20 %) - Evasión y autonomía**: partiendo a **20 cm de la contrahuella** del primer
   peldaño, esquivar un obstáculo y detectar la contrahuella de forma autónoma en **≤ 1 min**.

Restricciones (incumplir una limita la nota total al **50 %**):

- Envolvente máxima **25 × 25 × 25 cm** (alto, ancho, fondo).
- Alimentación por **baterías recargables**, sin cables de alimentación durante la prueba.
- Estructura de **fabricación propia** con justificación técnica; no se pueden modificar diseños
  existentes. Se permiten actuadores, sensores y electrónica comerciales.
- **Interfaz de inicio/parada** (botón físico o inalámbrica; se valoran elementos visuales → LEDs).

Resto de la nota: manuales de usuario y mantenimiento (10 %) e informe técnico (10 %), que pueden
ser el propio repositorio; defensa de 5 min (20 %); informe de autoevaluación (10 %); preguntas (10 %).
El informe técnico debe permitir **replicar** el robot: proceso de diseño, modelado y simulación del
mecanismo, planos de piezas y ensamble, fabricación, montaje, BOM, código fuente, modos de operación,
tests, mejoras y trabajo futuro. Los README y `docs/` son parte de la nota.

## Hardware

| Componente | Datos verificados | Por confirmar |
|------------|-------------------|---------------|
| 6× Parallax Standard Servo #900-00005 | 180°, 38 oz-in ≈ **0.27 N·m @ 6 V**, 44 g, 4-6 V, PWM 0.75-2.25 ms cada 20 ms, 140±50 mA sin carga @ 6 V, 15 mA en reposo (datasheet) | Velocidad: 0.19 s/60° según el diseño preliminar, **no está en el datasheet → medir** |
| Raspberry Pi 3B | Dentro de la cabeza | — |
| Controlador de servos (AliExpress) | PCA9685, 16 canales, I2C (según el diseño preliminar) | Confirmar con la placa real |
| Sensor de ultrasonidos | "Básico" | Modelo exacto (si es HC-SR04, el eco es de 5 V y necesita divisor para el GPIO de 3.3 V) |
| LEDs | Interfaz visual de inicio/parada | Cantidad, pines |
| Batería LiPo 2S 7.4 V 2200 mAh | Dentro de la cabeza | — |
| Reductor 5 V (Raspberry) y UBEC (servos) | Uno de los dos sale a 5 V (Justo) | Tensión de cada uno. Servos a 4-6 V; el par solo está especificado a 6 V |
| 2 ball casters bajo la cabeza | Bola de Ø 20 mm; conjunto de 24 mm de alto y 30 × 30 mm. La cabeza se rediseñará para alojarlos y que solo sobresalgan los 7 mm inferiores de la bola (Justo, 2026-12-07) | Masa y posición definitiva (de momento, la del modelo). El modelo aún usa los valores supuestos |
| Kit de rodamientos, kit de cables | — | Uso de los rodamientos |
| OAK-D Lite (futuro) | Detección de escaleras y obstáculos | — |

Masa total estimada ≈ **0.65 kg** (diseño preliminar del equipo, `CONTROL.pdf` de octubre; falta pesar).
Ese documento de octubre está **desactualizado** en algunos puntos: habla de una Pi 4, de un servo de
rodilla montado en el cuerpo y de que el robot se pone de pie y camina. Prevalece este archivo.

### Cinemática

- **Cabeza** = `base_link`: contiene batería, Raspberry y electrónica, así que lleva casi toda la masa.
- **2 piernas × 3 servos**, articuladas en la **parte trasera** de la cabeza y por **fuera** de ella (lateralmente):
  - **cadera** (`*_hip_joint`): abducción (eje x de `base_link`), lleva la pierna hacia el lado;
  - **fémur** (`*_femur_joint`): flexión (eje ±y);
  - **tibia** (`*_tibia_joint`): flexión (eje ±y).
- **Bar linkage de la tibia:** el servo de la tibia va arriba, junto al del fémur, sobre la estructura que
  mueve el fémur, y acciona la tibia con un bar linkage que replica su giro. Si el fémur gira y el servo
  de la tibia no, la tibia acompaña al fémur. Por eso la cadena serie del URDF es válida (ángulo de
  `*_tibia_joint` = ángulo del servo de tibia, 1:1). Falta modelar la masa de ese servo (44 g) en el fémur.
- **Medidas:** fémur ≈ 11.6 cm de eje a eje (URDF), tibia 120 mm desde su eje (Justo; 11.5 cm en la malla).
  El eje del fémur está ≈ 3.6 cm por detrás del centro de la cabeza, a ≈ 1.7 cm de su cara trasera y
  4.24 cm por encima de su base (bounding box de la malla).
- **Cara frontal** = la cara de la cabeza más alejada del eje del fémur. Es +x de `base_link` (REP-103).
  El frame de Phobos (ahora `head_link`) miraba hacia atrás; `base_link` lo gira π en yaw.
- **Convención de ángulos (decidida por Justo, 2026-12-07):** el valor de cada joint es el ángulo de su servo
  de 180°, en [0, π], y la misma postura en las dos piernas cumple `q_derecha = π − q_izquierda` en los 6 joints
  (comprobado con FK). El cero físico se fija al montar el horn para que coincida con el URDF. Poses de
  referencia: cadera π/2 = pierna en el plano sagital; fémur izq. 0 / der. π = rodilla abajo, π/2 = rodilla
  hacia atrás, izq. π / der. 0 = rodilla arriba; tibia izq. 2.2 / der. 0.94159 = plegada, izq. 0 / der. π =
  abierta. Detalle en el README de `stair_climber_description`.

### Locomoción: gateo y subida de un peldaño (validado por Justo)

Calleja **no camina en equilibrio: gatea**. Detalle con figuras a escala en
`docs/contexto/contexto_calleja.pdf`.

- **F0 Gateo:** la cabeza apoya en el suelo sobre 2 ball casters y rueda libre. Las piernas van detrás,
  con la rodilla hacia arriba, y dan pasos de empuje sin control de equilibrio, con las dos piernas a la
  vez (decidido por Justo, 2026-12-07); faltan sus parámetros. Se mueve en cualquier dirección (lateral con la
  abducción de cadera). Por ahora por teleop; en el futuro, OAK-D Lite.
- **F1 Aproximación:** gatea hasta que la cara frontal toca la contrahuella.
- **F2 Erguirse:** las piernas se estiran con empuje arriba-adelante. La cabeza sube **deslizando su
  cara frontal por la pared**, que es el apoyo que impide caer hacia atrás.
- **F3 Coronar:** cuando los casters superan los 18 cm, el empuje lleva la cabeza sobre la huella.
  Altura máxima de la parte superior de la cabeza ≈ 24 cm (a ojo).
- **F4 Transferencia:** los casters apoyan en la huella y el peso pasa a la cabeza.
- **F5 Recoger piernas:** se pliegan en "V" hacia atrás, suben por encima del borde y los pies se
  apoyan en la huella **lo más cerca posible del eje del fémur**, según lo que permita el montaje.
- **F6 Seguir gateando** y repetir. El robot **nunca se pone de pie**.

Viabilidad (estimación del script del PDF con las medidas del CAD y la primera contrahuella medida, 17.9 cm):
para que los casters pasen los 17.9 cm, el eje del fémur tiene que subir a 17.9 + Ø caster + 4.24 cm, y la
pierna mide 23.6 cm. Con casters de Ø1.5 cm **no llega** (faltan ≈ 0.4 mm). Con Ø1 cm llega, pero solo si
los casters están cerca del centro de la cabeza (a ±1 cm). Sin casters sobran ≈ 1.5 cm. Es lo primero que hay que validar en
simulación; si no da, hay que cambiar el diseño (casters empotrados o piernas más largas dentro de los
25 cm).

## Objetivo actual (fase 1): simulación fiable en ROS 2

Simulación en **Gazebo Harmonic + ROS 2 Jazzy + `gz_ros2_control`** lo bastante fiel como para
desarrollar y validar ahí la locomoción y la autonomía antes de llevarlas al robot real. Con
menos de dos semanas hasta la demo, la simulación debe avanzar **en paralelo** al montaje del
hardware, no bloquearlo. Hitos, en orden:

1. **M1 - Description** (básico hecho; quedan límites, masas e inercias): `stair_climber_description` como paquete ROS 2 (xacro, rutas `package://`,
   inerciales y límites corregidos, colisiones simplificadas). Se visualiza en RViz con
   `joint_state_publisher_gui` sin errores.
2. **M2 - Bringup en Gazebo** (básico hecho): spawn del robot, `gz_ros2_control` con interfaz de **posición**,
   `joint_state_broadcaster` + controlador de las piernas. El robot se mantiene estable.
3. **M3 - Mundo de la prueba**: escalera con las dimensiones del Lab III, obstáculo, robot a 20 cm de
   la contrahuella; ultrasonidos simulado + `ros_gz_bridge`.
4. **M4 - Locomoción**: nodo C++ con el gateo (F0) y la secuencia de subida F1-F6,
   ≤ 1 min/peldaño en simulación.
5. **M5 - Autonomía**: máquina de estados (aproximación → evasión → detección de contrahuella →
   subida) en simulación.

Después: `ros2_control` hardware interface para el controlador de servos de la Raspberry,
**manteniendo los mismos joints, topics y controladores** que en simulación.

## Estado actual (2026-12-07, hechos verificados)

- Robot impreso en 3D, **sin ensamblar**. CAD en Fusion360 → Blender + **Phobos** → URDF.
- **M1 y M2 básicos hechos** (paquetes v0.1, ver sus README):
  - `stair_climber_description`: xacro (`robots/stair_climber.urdf.xacro`) con `base_link` REP-103 →
    `head_link` (cabeza de Phobos), casters supuestos y `ros2_control` con 6 joints en posición.
  - `stair_climber_bringup`: Gazebo Harmonic con `worlds/stairs.sdf`, spawn, bridge de `/clock` y
    controladores `joint_state_broadcaster` + `legs_controller` (`JointTrajectoryController`).
  - Prueba headless (2026-12-04): controladores activos; el robot aparece estable en la postura de gateo
    provisional (base a z = 0.046 m sobre los casters) y una trayectoria de empuje lo hace avanzar.
- `simulacion/`: script PyBullet legacy con una **copia duplicada** del URDF y los meshes (el commit se
  llama "Simulación Gazebo" pero es PyBullet). Se eliminará cuando la simulación en Gazebo la sustituya
  (acordarlo con su autor).
- Entorno: Ubuntu 24.04, ROS 2 Jazzy, Gazebo Sim 8.11 (Harmonic), `gz_ros2_control`,
  `ros2_controllers`, `ros_gz`, `xacro`.

### Modelo actual

`base_link` → fijo (yaw π) → `head_link` → `*_hip_joint` → `*_hip_link` (frame sin malla) → fijo →
`*_femur_servo_link` → `*_femur_joint` → `*_femur_link` → `*_tibia_joint` → `*_tibia_link`. El servo de
cadera (`*_hip_servo_link`) va fijo a `head_link`. Casters `front_`/`rear_caster_link` fijos a `head_link`.
6 joints revolute. Masa ≈ 0.53 kg, sin batería, Raspberry ni electrónica.

### Ya resuelto en el modelo (v0.1)

- Inercial de `left_femur_link` (antes Gazebo eliminaba la pierna izquierda).
- `effort` = 0.268 N·m (datasheet) y `velocity` = 5.51 rad/s (estimada).
- Rutas `package://`, `base_link` REP-103 y ball casters (supuestos) sin fricción.
- (2026-12-06, numeración antigua) Límites articulares definidos por Justo en el modelo: cadera izquierda [−1.57, 0.52] y
  derecha [−0.52, 1.57]; fémur izquierdo [0, 3.03] y derecho [0, 3.0308] (cero en el antiguo −1.57 / −1.46);
  tibia izquierda [−2.2, 0] y derecha [0, 2.2], con el cero en la tibia plegada (antiguo ±2.25 rad). Servo de
  cadera fijo a la cabeza.
- (2026-12-07) Convención de ángulos de servo en los 6 joints (ver Cinemática). Límites: cadera [0, 2.0908] /
  [1.0508, π], fémur [0, π] / [0, π] (ahora puede apuntar hacia abajo), tibia [0, 2.2] / [0.94159, π].
  Postura de gateo provisional: cadera π/2, fémur 1.51356 / 1.62803, tibia 1.98 / 1.16159. Prueba headless en
  Gazebo: estable con la base a z = 0.046 m; el ejemplo de empuje del README de bringup avanza ≈ 5.7 cm y deja
  la base con un pitch de ≈ 0.34 rad (pendiente de analizar).
- (2026-12-07) **Gateo F0 en simulación** con el framework `legged_servo_robot_control` (repo aparte de Justo,
  importado con `thirdparty.repos`; licencia PolyForm Noncommercial). Paquete `stair_climber_locomotion`: IK
  analítica de la pierna como plugin (FK(IK) = p con error < 0.003 mm sobre el URDF), gait con las dos piernas a la
  vez y emote de prueba `lift_feet`. `simulation.launch.py` lo lanza (`locomotion:=false` para no hacerlo).
  Teleop por `/cmd_vel` (teclado). En Gazebo: avanzar recto +203 mm en 16 s con −0.6° (trim por pierna
  `leg_step_scale: [0.85, 1.0]`); arcos para corregir el rumbo; girar +29° / −13° en 8 s. **Problema abierto:**
  retroceder se desvía (≈ 30°/8 s) y no se corrige con trim ni arcos; hipótesis: con los dos pies en el aire la
  cabeza solo apoya en 2 casters en línea y vuelca de lado (roll medido hasta 0.06 rad). Standby con los pies
  3 mm hundidos: sin eso el robot derivaba parado. Detalle en el README del paquete.
- (2026-12-07) `stairs.sdf` con la escalera medida del Lab III (11 peldaños, 179/178 mm, huella 298.2 mm con
  chaflán de 10 mm, ancho 1.95 m).

### Pendiente de verificar en el modelo

1. Límites y ceros de los joints: definidos en el modelo, falta comprobarlos con los servos montados (y qué
   tope de cada servo es 0 y cuál π).
2. Inercias de Phobos: parecen expresadas en otro frame (en la tibia, el momento mayor está sobre su eje
   largo). Recalcularlas desde el CAD.
3. Falta el servo de la tibia (44 g) sobre el fémur, y la batería, la Raspberry y la electrónica.
4. Colisiones con los meshes visuales completos (hasta 2.3 MB por pieza): simplificar si dan problemas.
5. Casters: el modelo usa una esfera supuesta (Ø 15 mm, sobresale 15 mm); falta pasar la pieza real (Ø 20 mm,
   sobresale 7 mm) cuando esté la cabeza nueva, y recalcular la postura de gateo y la viabilidad del PDF.
6. Velocidad del servo sin medir.

## Arquitectura

Estructura análoga a `turtle_rover_ros`, sin MoveIt (`behavior` aún no existe):

```
stair_climber/
├── stair_climber_description/   # xacro, meshes, ros2_control xacro, sensores, RViz, rsp launch
│   ├── robots/stair_climber.urdf.xacro   # punto de entrada (la CI lo valida)
│   └── urdf/  meshes/  config/  launch/  rviz/
├── stair_climber_bringup/       # launch de Gazebo/real, controladores, bridge, mundos (escalera Lab III)
├── stair_climber_locomotion/    # (M4) gateo y subida: config, emotes e IK para legged_servo_robot_control
├── stair_climber_behavior/      # (M5) máquina de estados de autonomía
└── docs/                        # ensayos, contribuciones, material del informe
```

Decisiones de simulación (recomendaciones):

- Interfaz de comando `position` en los 6 joints. Los `effort`/`velocity` del URDF salen del servo,
  porque en Gazebo eso es lo que limita el movimiento, no el controlador.
- Batería, Raspberry y electrónica como masas concentradas en su posición real, en cuanto se pesen.
- Paso de física de 1 ms y `controller_manager` a 100-200 Hz para que los contactos sean estables.
- `use_sim_time:=true` en simulación; el resto de nodos no deben saber si están en sim o en real.

## Comandos

```bash
# Build (desde la raíz del workspace)
rosdep install --from-paths src --ignore-src -y
colcon build --symlink-install && source install/setup.bash

# Modelo en RViz con sliders
ros2 launch stair_climber_description robot_state_publisher.launch.py

# Simulación completa (gui:=false para headless)
ros2 launch stair_climber_bringup simulation.launch.py

# Mover las piernas: ver el ejemplo de action en stair_climber_bringup/README.md

# Validar el modelo (lo mismo que hace la CI)
xacro install/stair_climber_description/share/stair_climber_description/robots/stair_climber.urdf.xacro > /tmp/calleja.urdf
check_urdf /tmp/calleja.urdf && gz sdf -p /tmp/calleja.urdf > /tmp/calleja.sdf

# Simulación legacy (PyBullet; requiere pip install pybullet)
cd simulacion && python3 simulacion.py
```

Para probar la simulación desde un agente sin abrir ventanas: `gui:=false` y un `ROS_DOMAIN_ID` /
`GZ_PARTITION` propios. Al terminar, matar `ros2 launch` con SIGTERM (los procesos en background de un
script ignoran SIGINT).

## Tareas pendientes

- **CAD de la cabeza, responsable: Rosi** (texto de Justo; las dudas se le preguntan a Justo):
  - «Editar el CAD de la cabeza para que tenga un par de pequeños salientes diminutos de esa cara de la
    cabeza [la cara frontal] para reducir la superficie de contacto y la fricción y que sea más fácil
    subir la cabeza en contacto. Aparte, habría que cambiar de lado los huecos que hay en la cabeza a la
    cara opuesta.»
  - «Añadir los huecos para la tapa de la cabeza, muro de sujeción de los tornillos superiores del servo
    del fémur y diseño de la tapa en sí.»
- Medir la velocidad de los servos y pesar el robot montado.
- **CAD de la cabeza, casters (responsable: por asignar; Justo se lo especifica a un compañero):** alojar
  dentro de la cabeza los 2 ball casters (bola de Ø 20 mm; conjunto de 24 mm de alto y 30 × 30 mm) de modo que
  solo sobresalgan por debajo los 7 mm inferiores de la bola: lo justo para que la cabeza ruede sin que haga
  falta subirla más sobre el escalón.
- Tibia más larga: Justo edita su STL; después hay que sustituir la malla y recalcular la postura de gateo.
- Gait del gateo: primeros parámetros ajustados en simulación (README de `stair_climber_locomotion`). Falta
  corregir la desviación (apoyo lateral de la cabeza o compensación) y repetir con los casters reales y la tibia
  nueva (hay que volver a medir los parámetros de la IK).
- Subida F1-F6 como emote en `stair_climber_locomotion/config/stair_climber_emotes.yaml`.
- Publicar el repo `legged_servo_robot_control` en GitHub: sin él, `vcs import` y la CI fallan.

## Datos pendientes (preguntar antes de inventar)

- Modelo exacto de ultrasonidos, chip del controlador de servos y tensión del UBEC y del reductor.
- Tipo/tamaño del obstáculo y profundidad del rellano de la escalera.
- Confirmar en el robot montado los límites y el cero de cada joint definidos en el modelo (2026-12-07).
- Resto de integrantes y cuentas de GitHub.
