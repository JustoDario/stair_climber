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
   Contrahuella ≈ **18 cm** (dato de memoria, falta medir contrahuella y huella).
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
| 2 ball casters bajo la cabeza | Necesarios para el gateo; no son definitivos | Diámetro y posición (afectan a la viabilidad de la subida) |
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
- **Medidas:** fémur ≈ 11.6 cm de eje a eje (URDF), tibia 120 mm desde su eje (Justo). Eje del fémur
  ≈ 5.1 cm por detrás del centro de la cabeza.
- **Cara frontal** = la cara de la cabeza más alejada del eje del fémur. En `base_link` eso es **−x**: el
  frame mira hacia atrás respecto a REP-103. Por eso las piernas `left_*` están en y < 0; los nombres son
  correctos y lo que hay que girar es el frame.

### Locomoción: gateo y subida de un peldaño (validado por Justo)

Calleja **no camina en equilibrio: gatea**. Detalle con figuras a escala en
`docs/contexto/contexto_calleja.pdf`.

- **F0 Gateo:** la cabeza apoya en el suelo sobre 2 ball casters y rueda libre. Las piernas van detrás,
  con la rodilla hacia arriba, y dan pasos de empuje sin control de equilibrio. El gait está por
  determinar; probablemente las dos piernas a la vez. Se mueve en cualquier dirección (lateral con la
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

Viabilidad (estimación del script del PDF): con piernas de 23.6 cm, el margen de F2-F4 es de pocos
milímetros y depende mucho del diámetro y la posición de los casters. Con Ø1.5 cm a ±3 cm del centro
(supuesto), al caster trasero le faltan ≈ 0.3 cm para apoyar; con Ø1 cm sobran ≈ 4 cm. Es la primera
cosa que hay que validar en simulación.

## Objetivo actual (fase 1): simulación fiable en ROS 2

Simulación en **Gazebo Harmonic + ROS 2 Jazzy + `gz_ros2_control`** lo bastante fiel como para
desarrollar y validar ahí la locomoción y la autonomía antes de llevarlas al robot real. Con
menos de dos semanas hasta la demo, la simulación debe avanzar **en paralelo** al montaje del
hardware, no bloquearlo. Hitos, en orden:

1. **M1 - Description**: `stair_climber_description` como paquete ROS 2 (xacro, rutas `package://`,
   inerciales y límites corregidos, colisiones simplificadas). Se visualiza en RViz con
   `joint_state_publisher_gui` sin errores.
2. **M2 - Bringup en Gazebo**: spawn del robot, `gz_ros2_control` con interfaz de **posición**,
   `joint_state_broadcaster` + controlador de las piernas. El robot se mantiene estable.
3. **M3 - Mundo de la prueba**: escalera con las dimensiones del Lab III, obstáculo, robot a 20 cm de
   la contrahuella; ultrasonidos simulado + `ros_gz_bridge`.
4. **M4 - Locomoción**: nodo C++ con el gateo (F0) y la secuencia de subida F1-F6,
   ≤ 1 min/peldaño en simulación.
5. **M5 - Autonomía**: máquina de estados (aproximación → evasión → detección de contrahuella →
   subida) en simulación.

Después: `ros2_control` hardware interface para el controlador de servos de la Raspberry,
**manteniendo los mismos joints, topics y controladores** que en simulación.

## Estado actual (2026-12-03, hechos verificados)

- Robot impreso en 3D, **sin ensamblar**. CAD en Fusion360 → Blender + **Phobos** → URDF.
- `stair_climber_description/`: `urdf/stair_climber.urdf` + `meshes/dae/`. **Todavía no es un
  paquete ROS 2** (no hay `package.xml` ni `CMakeLists.txt`).
- `simulacion/`: script PyBullet (`simulacion.py`, sliders por joint) y `escalera.urdf` (6 peldaños,
  contrahuella 0.18 m, huella 0.28 m, ancho 1 m). Contiene **una copia duplicada** del URDF y los
  meshes. El commit se llama "Simulación Gazebo" pero es PyBullet. Se eliminará cuando la
  simulación en Gazebo la sustituya (acordarlo con su autor).
- CI, plantilla de PR, `.gitignore`, `CONTRIBUTING.md`, `docs/contribuciones.md`,
  `docs/contexto/` y este archivo creados (pendientes de commit).
- Entorno: Ubuntu 24.04, ROS 2 Jazzy, Gazebo Sim 8.11 (Harmonic), `gz_ros2_control`,
  `ros2_controllers`, `ros_gz`, `xacro`.

### Geometría del modelo actual

`base_link` (cabeza) → `*_hip_joint` → `*_hip_link` → fijo → `*_femur_servo_link` →
`*_femur_joint` → `*_femur_link` → `*_tibia_joint` → `*_tibia_link`. 6 joints revolute.
Medidas aproximadas: cabeza 10.7 × 15.5 × 5.3 cm, ejes de cadera en y = ±6.2 cm, ejes de fémur en
x = +5.1 cm, y = ±8.7 cm. Masa en el URDF ≈ 0.50 kg, sin batería, Raspberry ni electrónica.

### Problemas conocidos del URDF (a resolver en M1)

1. `left_femur_link` **no tiene `<inertial>`**: al convertir a SDF, Gazebo **elimina
   `left_femur_link` y `left_tibia_link`** con sus joints (verificado con `gz sdf -p`).
2. Todos los joints tienen `effort="0"` y `velocity="0"`, así que en Gazebo los servos no tendrían
   par. Poner 0.27 N·m (datasheet) y la velocidad medida.
3. Límites `±3.14 rad`, pero el servo es de **180°** (rango real de ±π/2 alrededor del centro; el
   cero de cada joint está por definir).
4. Rutas de mesh relativas (`../meshes/dae/...`): pasar a `package://stair_climber_description/...`.
5. Colisiones con los meshes visuales completos (hasta 2.3 MB por pieza), que dan contactos lentos
   e inestables. Usar primitivas o meshes simplificados, con fricción definida en los contactos.
6. Inercias redondeadas a 5 decimales (muchas a `0.00001`): recalcular desde el CAD.
7. Falta el servo de la tibia (44 g) sobre el fémur. El bar linkage no hace falta modelarlo (ver Cinemática).
8. `base_link` mira hacia −x (la cara frontal está en −x). Hay que girar el frame (yaw π) para cumplir
   REP-103 sin cambiar los nombres `left_`/`right_`.
9. Faltan los ball casters (en Gazebo, esferas con fricción casi nula) y la masa de batería y electrónica.
10. Las joints `*_femur_servo_fixed` son fijas y Gazebo las fusiona con el link padre (es normal).

## Arquitectura objetivo (propuesta, a validar)

Estructura análoga a `turtle_rover_ros`, sin MoveIt:

```
stair_climber/
├── stair_climber_description/   # xacro, meshes, ros2_control xacro, sensores, RViz, rsp launch
│   ├── robots/stair_climber.urdf.xacro   # punto de entrada (la CI lo valida)
│   └── urdf/  meshes/  config/  launch/  rviz/
├── stair_climber_bringup/       # launch de Gazebo/real, controladores, bridge, mundos (escalera Lab III)
├── stair_climber_control/       # (M4) nodos C++ de locomoción y subida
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

# Validar el modelo actual (URDF plano), desde la raíz del repo
check_urdf stair_climber_description/urdf/stair_climber.urdf
gz sdf -p stair_climber_description/urdf/stair_climber.urdf > /tmp/calleja.sdf

# Simulación legacy (PyBullet; requiere pip install pybullet)
cd simulacion && python3 simulacion.py
```

Los launch files de RViz y Gazebo están pendientes (M1/M2). Actualizar esta sección al crearlos.

## Tareas pendientes

- **CAD de la cabeza, responsable: Rosi** (texto de Justo; las dudas se le preguntan a Justo):
  - «Editar el CAD de la cabeza para que tenga un par de pequeños salientes diminutos de esa cara de la
    cabeza [la cara frontal] para reducir la superficie de contacto y la fricción y que sea más fácil
    subir la cabeza en contacto. Aparte, habría que cambiar de lado los huecos que hay en la cabeza a la
    cara opuesta.»
  - «Añadir los huecos para la tapa de la cabeza, muro de sujeción de los tornillos superiores del servo
    del fémur y diseño de la tapa en sí.»
- Medir la velocidad de los servos y pesar el robot montado.
- Definir los ball casters (diámetro y posición) con la tabla de viabilidad del PDF.
- Definir el gait del gateo.

## Datos pendientes (preguntar antes de inventar)

- Modelo exacto de ultrasonidos, chip del controlador de servos y tensión del UBEC y del reductor.
- Huella de la escalera del Lab III y tipo/tamaño del obstáculo.
- Límites reales de cada servo (las líneas del boceto son una estimación a mano alzada) y cero de cada joint.
- Resto de integrantes y cuentas de GitHub.
