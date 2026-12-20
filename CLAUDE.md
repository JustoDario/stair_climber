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
- **Calibraciones del robot real protegidas** (receta y emote `climb_178_real`, gait real, `servos.yaml`,
  `servo_ranges.yaml`): no tocarlas ni actualizar sus huellas (`stair_climber_locomotion/tools/calibracion_protegida.py`)
  sin que Justo lo pida. La CI falla si cambian. Detalle en el README de `stair_climber_locomotion`.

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
| 6× DS3225 (sustituyen a los Parallax #900-00005, decisión del equipo, 2026-12) | 24.5 kg·cm ≈ **2.40 N·m @ 5 V** (2.75 @ 6.8 V), 0.16 s/60° @ 5 V, 60 g, 4.8-6.8 V (datasheet). **No** se pueden conectar directo a la 2S: necesitan UBEC | Tensión del UBEC; ancho de pulso y rango real de 180° |
| Raspberry Pi 3B | Dentro de la cabeza | — |
| Controlador de servos (AliExpress) | PCA9685, 16 canales, I2C (según el diseño preliminar) | Confirmar con la placa real |
| Raspberry Pi Camera v1.3 (OV5647) | En la cabeza nueva, en la cara frontal. Campo de visión horizontal 53.5° (datasheet) | — |
| HC-SR04 | En la cabeza nueva, bajo la cámara. 2-400 cm, cono de 15° (datasheet). El eco es de 5 V: necesita divisor para el GPIO de 3.3 V | — |
| LEDs | Interfaz visual de inicio/parada | Cantidad, pines |
| Batería LiPo 2S 7.4 V 2200 mAh | Dentro de la cabeza | — |
| Reductor 5 V (Raspberry) y UBEC (servos) | Uno de los dos sale a 5 V (Justo) | Tensión de cada uno. DS3225 a 4.8-6.8 V; la simulación usa el par a 5 V |
| 2 ball casters en la cara frontal de la cabeza | Bola de Ø 20 mm, 22 g, en la posición del robot real (export de Phobos de Justo, 2026-12-13). No tocan el suelo: ruedan por la contrahuella | — |
| Kit de rodamientos, kit de cables | — | Uso de los rodamientos |
| OAK-D Lite (futuro) | Detección de escaleras y obstáculos | — |

Masa del modelo (2026-12-13): **848 g + 100 g de lastre frontal**. La cabeza (320 g) incluye la Raspberry, la
batería y la electrónica (Justo); falta pesar el robot montado. (El diseño preliminar de octubre estimaba 0.65 kg.)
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
  hacia atrás, izq. π / der. 0 = rodilla arriba; tibia izq. 2.30472 / der. 0.83687 = plegada, izq. 0 / der. π =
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

**Prueba en simulación de F2 (2026-12-07, escalera de prueba de 150 mm, hechos verificados en Gazebo):**

- Altura: el tope abierto del servo de la tibia deja la rodilla doblada unos 40°, así que el pie llega como
  mucho a 216 mm por debajo del eje de la cadera. Con la cabeza horizontal, los casters subirían a ≈ 159 mm:
  basta para 150 mm y no llega a 178-179 mm.
- **Primeros intentos (fallidos, 9 + 4):** con el pie por detrás de la coxa (x ≈ −40 a −52 mm), el centro de masas
  queda 30-50 mm por delante de los pies y la cabeza pivota morro abajo sobre la pared. Ni 1 N·m ni la escalera
  sin fricción lo arreglaban. (Ojo: un `<gazebo reference="head_link">` no llega al SDF, porque la cabeza se
  fusiona en `base_link`.)
- **La coxa abierta en el swing permite pies en x ≈ 0** (idea de Justo). La rodilla tiene sitio porque el
  plano de la pierna se inclina hacia fuera. A la altura de gateo hace falta el pie a y ≥ 75-100 mm del eje de la
  coxa (standby 37.6). Al subir el cuerpo se puede cerrar la coxa: con z ≤ −105 mm basta la coxa a π/2.
  Contacto: el criterio válido es que el fémur quede ≥ 3 mm por encima de la punta de la tibia.
- **Equilibrio (verificado, 2026-12-07):** cuando los casters despegan, el robot solo se apoya en los pies (una
  línea) y en la pared. Hace falta el centro de masas **ligeramente por delante** de los pies, con la cabeza
  pegada a la pared:
  - pies en x = 0 o −4: el centro de masas queda 6-9 mm por detrás y el robot vuelca hacia atrás a ≈ 145 mm;
  - pies en x = −14 o −18: morro abajo;
  - **pies en x = −8 (emote de prueba `w8`): sube.** Base hasta z ≈ 188 mm con pitch 8-11°, y la cabeza
    queda por encima de la huella. Al recoger las piernas, el frente queda apoyado en el peldaño (pitch −47°,
    estable). Repetido 2 veces.
  - Durante los swings el robot se separa 20-35 mm de la pared. Un arrastre en stance (pies de x = +12 a −8)
    lo vuelve a pegar antes de empujar.
- Secuencia de `w8`, en mm respecto al eje de la coxa, con dy = apertura extra sobre el standby:
  1. swing izq., luego der.: subir el pie, ir a (12, dy 75, −35) y apoyar en z = −58;
  2. arrastre a (−8, dy 55, −59);
  3. empuje cerrando la coxa: (−8, 45, −69) → (−8, 30, −81) → (−8, 13, −93) → (−8, 0, −105) → (−8, 0, −212).
  Puntos cada 0.1 s, interpolados en cartesiano. Es el resultado con `servo_effort:=5.0` (sin saturación). Con el
  robot de 534.5 g, la estática da como máximo ≈ 0.30 N·m en la tibia y ≈ 0.24 N·m en la coxa.
- **F3, avance sobre la huella (2026-12-07, con la tibia ya +6° de plegado, sin límite de par):**
  - **Con la fricción de la escalera a μ = 1 (por defecto en Gazebo):** la esquina inferior de la cabeza se apoya
    en la huella antes que el caster y lo frena. Los pies resbalan y el robot gira.
  - **Con μ = 0.4 (estimado: plástico sobre escalera; la elevación sale igual que con μ = 1):**
    - el frente entra: tras la elevación, los pies van de x = 0 a x = −100 en el marco del cuerpo;
    - el caster delantero sube a la huella (z = 150) y la base avanza ≈ 80 mm;
    - el caster trasero se queda en el borde (x ≈ −13 → 0, z 151 → 143).
  - **El caster trasero no pasa.** Más atrás de x ≈ −100 el pie ya no llega lo bastante abajo y la pierna queda muy
    inclinada: los pies resbalan y el robot cae hacia atrás. Faltan ≈ 20 mm de recorrido con el cuerpo alto.
    No funcionaron:
    - adelantar los pies arriba antes de avanzar: el cuerpo retrocede lo mismo;
    - bajar el cuerpo empujando a la vez: los pies resbalan;
    - re-pisar arriba con un pie: vuelca.
  - Por qué: los pies quedan a ≈ 73 mm de la pared, porque el cuerpo sube 8-15° morro abajo. La base no puede pasar
    de ≈ +40 mm, y el caster trasero (x = −45 en `base_link`) necesita la base en ≥ +55.
  - Estimación solo con la IK (sin mallas):
    - cada 10 mm de tibia suben ≈ 10 mm los casters (hoy ≈ 156 con el pie en x = −8 y ≈ 151 en x = −100);
    - para 150 mm con margen harían falta ≈ +15-20 mm de tibia; para 178-179 mm, ≈ +40 mm.
- **Sin casters (decisión de Justo, 2026-12-07; `use_casters` por defecto false en la simulación):**
  - La base plana de la cabeza apoya en el suelo y el suelo queda a z = −42.24 respecto a la coxa (antes −57.24).
  - Elevación (`n8d`: pies a x = +12 con dy 80 en el swing, arrastre a x = −8, empuje cerrando la coxa):
    - sube casi nivelada (pitch −3 a +5°, frente a 8-15° con casters);
    - los pies quedan a 56 mm de la pared (antes 73);
    - el frente de la cabeza apoya en la huella a 17-24 mm del borde;
    - deriva lateral de ≈ 6 cm al cerrar la coxa.
  - Avance (μ escalera 0.4):
    - la arista frontal de la cabeza roza la huella (15° morro abajo), los pies resbalan de forma asimétrica y el
      yaw llega a 16-24°;
    - con un avance hasta x = −60, bajando y compensando con los pies hacia atrás (x = −85), la cabeza queda plana
      sobre la huella con 50 mm encima;
    - en esa postura **el pie izquierdo re-pisa sin problema**. Al re-pisar el segundo pie, el robot gira sobre la
      cabeza y vuelca: probado empezando por cada pie y con dos avances distintos.
  - Gateo sin casters (μ = 1, 0.268 N·m, 12 s): +123 mm (con casters +130), pero con 13° de yaw y 32 mm de deriva
    lateral, y la cabeza 9° morro abajo.
- **Subida completa sin casters con lastre frontal (2026-12-07, noche) [V en simulación]:**
  - Justo: sin correcciones que necesiten sensores. Los componentes irán centrados en el frente de la cabeza,
    con hasta 100 g de lastre pegados a la pared frontal si hace falta.
  - Nuevo arg `front_ballast_kg` (xacro y launch; posición y tamaño estimados).
  - Arreglo del modelo: la malla de la cabeza estaba rotada −1.56587 en vez de −π/2. La placa inferior quedaba
    inclinada ≈ 0.7 mm y solo apoyaba el lado izquierdo. Suelo sin casters: z = −41.9 respecto a la coxa.
- **Escalera de prueba entera (2026-12-08) [V en simulación, servos 5 N·m, lastre 100 g]:**
  - Justo: las dos piernas siempre con trayectorias simétricas, sin trims ajustados en simulación (el reparto de
    masas real será otro). En el robot no hay sensores para corregir desviaciones.
  - **Gateo recto con piernas simétricas:**
    - el stance solo usa la zona por delante del centro de masas (pie x +15 → −10, coxa abierta 80 mm);
    - los pies cargan el peso y no resbalan;
    - el standby global es la postura de marcha;
    - resultado: +161 mm/16 s con 1.1° de yaw.
    - Con zancadas largas, la cabeza cargaba el peso y el robot giraba 40-65°.
  - **Alineación contra la contrahuella (hipótesis de Justo, confirmada):** seguir empujando con la cabeza en la
    contrahuella la pone recta: yaw final 0.6-0.8° desde +10°, −15° y +28°.
  - **Emote `climb_150` (131 s):** aproximación y alineación + subida + piernas a la huella + 4 ciclos de marcha.
    - Se manda una vez por peldaño.
    - La escalera de prueba entera (3 peldaños) sale en 2 de 2 ejecuciones, arrancando a +10°.
    - También 1 peldaño con μ 0.4, desde −15°.
    - Con 0 o 50 g de lastre cae hacia atrás.
    - Detalle en el README de `stair_climber_locomotion`.
  - **Arreglos del modelo:**
    - malla de la cabeza rotada −1.56587 → −π/2: la placa inferior quedaba inclinada ≈ 0.7 mm;
    - nuevo arg `front_ballast_kg`;
    - tapa inferior en la malla de la cabeza (encajada dentro, a ras del borde: no sobresale) + 7 g (medido por
      Justo) en `head_lid_link`.
  - **Con la tapa, `climb_150` falla en el primer peldaño [V en sim]:**
    - falla igual con 40 g y con 7 g, con la cara inferior subdividida en celdas de 5 mm y con la tapa como
      `box` primitiva: no es la masa ni la triangulación;
    - el control sin tapa sube, en las mismas condiciones, arrancando a +10° y a 0°;
    - la diferencia empieza en la primera re-pisada sobre la huella: con tapa retrocede 14.7 mm (sin tapa 5.7) y
      el yaw no baja de 16-20° (sin tapa baja a ≈ 7°);
    - la cabeza original solo toca el plano inferior con las tiras delantera y trasera y dos nervios internos
      (y ≈ +42 y −42/−46 mm), sin tiras laterales: sobre la arista apoyaba en dos puntos separados 84 mm, y con
      tapa apoya en toda la línea de 151 mm. [H] Eso cambia cómo se cuadra y se desliza la cabeza al re-pisar;
    - el éxito anterior dependía de una geometría que el robot real (con tapa) no tendrá;
  - **Recalibrado con tapa [V en sim]:** en los empujes, pies 6 mm más hondos (z = −196): la parte trasera de la
    cabeza no roza la arista. La escalera de prueba entera sale en 4 de 4 (+10° y 0°; z = −196 y −200), acaba
    130-162 mm dentro de la meseta con 13-15° de yaw. Re-pisada alternada y avance lento no ayudaban (este último
    vuelca). Pendiente con tapa: μ 0.4 y sensibilidad al lastre;
    - tras los empujes queda con 15-20° de yaw y la base solo 35-40 mm por delante de la arista;
    - en los pasos finales el pie izquierdo se sale por la arista y el robot gira ≈ 130°;
    - variantes probadas sin éxito: re-pisar más despacio, 4-5 empujes, empujar hasta x = −130 y re-pisar justo
      antes de subir las piernas (yaw ≈ 0°, pero cae hacia atrás).
- **Retroceder y girar recalibrados (2026-12-08, con tapa) [V en sim]:** mismo principio que el avance (stance corto
  alrededor del standby, swing de 27 mm). Retroceder −449 mm/30 s con < 1° de giro; giros de 4-4.5°/s alrededor de un
  punto fijo ≈ 20 mm por delante de `base_link`. Avanzar en curva gira ≈ 3 veces menos de lo pedido (framework).
- **Envolvente de 25 cm (2026-12-08) [V, FK sobre las mallas visuales]:** la postura de reposo/marcha (coxa abierta
  80 mm) mide 187 × 370 × 121 mm: **no cabe en reposo** (las piernas salen ≈ 60 mm por cada lado). Con la coxa cerrada
  tampoco (≈ 280 mm de ancho por los servos y horns de la cadera). Cabe plegado: izq. coxa 0.489, fémur 2.097, tibia
  2.172 rad (der. en espejo) → 213 × 220 × 122 mm (comprobación de cruces aproximada). Falta definir con Justo la
  postura de arranque y un emote para plegar/desplegar. **Con la tibia larga (2026-12-09)** esa postura ya no cabe
  (256 mm de ancho); la nueva plegada (0.20, 2.00, 2.30472) mide 222 × 214 × 122 mm, sin choques entre piezas.
  De pie a la máxima altura mide 277 mm de alto: ya no cabe ni en diagonal.
- **Herramienta del cubo:** `stair_climber_description/tools/envelope/envelope_video.py`, con los modos plegado,
  erguido y diagonal. Vídeos y resultados en `docs/envolvente/`. Hay que repetirla al cambiar una malla o un límite.
  Los ensayos se registran en `docs/ensayos.md`.
- **Tibia larga + calcetín de TPU (2026-12-09) [V en sim]:**
  - Justo pasó `tibialarge.stl` (+35 mm) y dos calcetines: `foot.stl` (normal) y `foot2.stl` (+10 mm).
  - Mallas colocadas ajustando la parte común de arriba de la tibia sobre la malla antigua (error 0.8 mm).
    Argumento `foot:=normal|large` (xacro y launch). Masas estimadas: tibia 15.4 g y calcetín 10.8 / 14.0 g.
  - IK medida para el calcetín normal: tibia efectiva 154.5 mm (antes 115.1). Zona muerta de ≈ 38 mm alrededor del
    eje del fémur: la postura plegada de gateo antigua (x = −52, coxa cerrada) ya no es alcanzable.
  - Marcha sin tocar los parámetros: avanzar +138 mm/16 s (1.9°), retroceder −416/28 s, giros ≈ 3.8°/s.
  - **Sube la escalera del Lab III (179/178/178 mm) con el calcetín normal**: emote `climb_178`, 3 peldaños en
    3 de 3 pruebas (0°, +10° y la grabación del vídeo); acaba con ≈ 17° de yaw. No hizo falta el calcetín grande.
    - Elevación con los pies en x = −18 (con x = −8 vuelca hacia atrás).
    - Cotas del suelo de abajo 28 mm más hondas.
    - `climb_150` se regeneró igual (1 peldaño probado).
  - 124 s por peldaño: más de 1 min (rúbrica).
- **Pendiente:**
  - (hecho el 2026-12-13: todo recalibrado con el par del DS3225 a 5 V, 2.40 N·m);
  - (Justo, 2026-12-08: la envolvente de 25 cm no aplica durante el movimiento, solo en reposo);
  - bajar la subida a ≤ 1 min por peldaño (ahora 124 s, la aproximación sola son ≈ 38 s);
  - retroceder y girar con el standby nuevo;
  - sensibilidad del gateo y de la subida a otro centro de masas.

- **Cabeza nueva + DS3225 (2026-12-13) [V en sim]:**
  - Cabeza nueva de un compañero (export de Phobos de Justo) en el xacro y en el URDF de Phobos: casters de Ø 20 mm
    en la cara frontal (fijos, esfera sin fricción), cámara v1.3 y HC-SR04 con sensores de Gazebo
    (`/camera/image_raw`, `/camera/camera_info`; ultrasonidos, ver abajo). La tapa ya va en la malla (sin `head_lid_link`).
  - Colocación: giro π + (12.84, 0, 21.84) mm. El x lo validó Justo con los servos de cadera; el z es `estimado`.
    La base queda 2.9 mm más abajo respecto a las caderas.
  - DS3225: servos de cadera y fémur 63 g; fémures 82.75 g (con el servo de la tibia). Por defecto
    `servo_effort` 2.40, `velocity` 6.54, `use_casters` true, `front_ballast_kg` 0.1.
  - Gateo con standby z −45.4: +184 mm/20 s (0.7°), −222 mm/18 s, ≈ 3.8°/s.
  - **Subida:** los casters no dan fricción en la pared, así que la elevación necesita los pies en x = −50 (con −18
    y −35 cae hacia atrás) y un avance más largo (−90/−115). `climb_178` × 3 en 5 de 5 (0°, −10°, +5°);
    desde +10° se cuadra en 1 de 6. `climb_150` necesita el empuje 28 mm por encima del máximo. 122 s por peldaño.
  - Cubo: plegado 242 × 214 × 125 mm (cabe).
- **Sensores simulados = contrato del robot real (2026-12-13) [V en sim]:** los nodos de alto nivel solo usan
  `/camera/image_raw`, `/camera/camera_info` (`camera_optical_frame`) y `/front_distance` (`sensor_msgs/Range`,
  `ultrasonic_link`, ≈ 15 Hz, mediana de 5, ±inf), los mismos que el driver del HC-SR04 de un compañero
  (`stair_climber_sensors`, nodo `hc_sr04`, GPIO23/24) y `camera_ros`.
  - Sim: `gpu_lidar` de 15 × 15 rayos + nodo C++ `stair_climber_sim_sensors/hc_sr04_sim`. Solo cuentan los ecos con
    incidencia ≤ 35° (estimado), porque un raycast puro vería el suelo a ≤ 14 cm (el sensor está a 19 mm de la
    base). Ve la contrahuella (±2 mm) y no el suelo, ni parado ni gateando.
  - Real: `stair_climber_bringup/robot_sensors.launch.py`.
  - Cámara: datasheet v1 (focal 3.60 mm, FoV 53.50° × 41.41°, foco fijo 1 m-∞). A 640 × 480 con el modo binned
    `1296:972`: fx = fy = 634.8, cx = 320, cy = 240 en Gazebo. Robot real calibrado (2026-12-16, RMS 0.17 px):
    fx 621.3, cx 330.2, cy 249.4, con distorsión (`stair_climber_bringup/tools/calibracion_camara`).
  - Pendiente: validar con el sensor real el suelo, el ángulo máximo y el ruido; ¿reenfocar la lente para 20 cm?
- **Autonomía, prueba 2 + prueba 1 (2026-12-13) [V en sim]:** `stair_climber_manager/stairclimber_simple` (C++),
  escenario fijo de Justo: robot a 20 cm de la contrahuella y tubo delante (PVC gris de Ø 11 cm, dato del equipo
  2026-12-16; 50 cm de alto supuesto). Escalera beige claro. Lado de rodeo: parámetro, derecha por defecto. Lanzar con
  `stair_climber_bringup/autonomy_simulation.launch.py`.
  - Sin odometría: el rumbo se integra a 5.0°/s y el avance a 10.5 mm/s (calibrado en Gazebo, incluido lo que sigue
    moviéndose al parar; los 3.8°/s anteriores eran bajos).
  - Rodeo: retroceder hasta 0.22 m (girar en el sitio con el tubo a 5 cm hace que la pierna lo golpee), girar 90°,
    desplazarse 0.305 m y luego tramos de 8 cm. Después de cada tramo gira hacia el tubo para volver a verlo; solo
    cuenta los ecos a ≥ 55° del frente, porque por debajo el cono ve la contrahuella. Cada vez que mira a la escalera,
    un barrido de ±20° corrige el rumbo contra la contrahuella.
  - Resultado: sube 3 peldaños en 3 de 3 sin tocar el tubo. Tarda ≈ 4.5 min en rodearlo (pide ≤ 1 min).
  - Vídeo con RViz: `docs/videos/calleja_autonomia_evasion_subida_x8.mp4`.
- **Visión + autonomía con cámara (2026-12-16) [V en sim]:** `stair_climber_vision` (Erik Aymat, merge del PR #4) publica
  `/vision/stairs/angle` y `/vision/obstacle/angle` (solo el nodo de detección; el driver de la cámara real es `camera_ros`).
  Nuevo `stair_climber_manager/stairclimber_vision` (C++), alternativa a `stairclimber_simple`:
  `autonomy_simulation.launch.py behavior:=vision` o `stairclimber_vision.launch.py`.
  - En Gazebo el robot reposa morro 12.5° abajo u 11.3° arriba y los ángulos de la visión dependen de eso (15-50° de error
    con la postura equivocada). Tras avanzar queda morro arriba (6 de 6, no morro abajo como decía el README de la visión).
    Solución: la visión mide cada imagen con las dos posturas (`alt_posture.*`, publica `/vision/nose_up/*` con
    height 0.048 / pitch −0.197; antes eran dos instancias) y `stairclimber_vision` elige.
  - Robot real (2026-12-16): una sola postura, cuerpo plano en el suelo; `base_link` 0.034 m (CAD) y cámara 3.0° hacia
    abajo (medido con un tablero; las medidas de 1.6-2.3° eran la tablet inclinada). `real_robot:=true` en `vision.launch.py` y
    `stairclimber_vision.launch.py` carga `stair_climber_vision/config/vision_robot_real.yaml`.
  - Ajuste con el rosbag `ev1` del Lab III (2026-12-20, sin conexión, solo robot real): `obstacle.method: vertical_edges`,
    `stairs.blur_kernel` 7, `hough_min_length` 0.10, `min_support` 0.05. Antes: tubo sin detectar al inicio y escalera
    entre −18 y +1° parado; ahora tubo −2.2° estable y escalera 0.4-2.1°. Falta probarlo en la Pi (CPU) y con otra luz.
  - Falso obstáculo en la base de la contrahuella vista de frente: se filtra con la posición conocida del tubo. Desde
    2026-12-16 la visión también lo descarta (base recta y larga = contrahuella, no tubo).
  - 2026-12-16, dato del equipo: tubo de PVC gris de Ø 11 cm; escalera y suelo beige claro. La visión añade
    `obstacle.method: vertical_edges` (lados del tubo = aristas verticales en 3D) y `obstacle.hsv_background` para
    `color` (rango HSV del beige; el tubo es lo que queda fuera). Rangos HSV **estimados**; método por defecto sin
    cambiar (`floor_contrast`). Sin probar en Gazebo ni con imágenes reales (PR #6).
  - Resultado: 4 de 4 rodean el tubo (centrado, ±8 cm, girado 10°) sin tocarlo y suben el primer peldaño, 120-138 s hasta la
    subida; `stairclimber_simple` hoy: 325 s centrado, 261 s girado y con el tubo a +8 cm lo empuja y falla.
  - Huella del 2.º peldaño: medir y girar sobre ella hacía que el robot se deslizara y cayera. **Arreglado (2026-12-16,
    idea de Justo):** `straight_after_first_step` (por defecto) solo avanza recto y manda `climb_178` tras el primer
    peldaño (el emote cuadra el robot contra la contrahuella). Más `CLIMB_WAIT` (parar 1 s antes del emote) y
    `min_climb_duration_s` (un emote de < 30 s no cuenta: evitaba un `DONE` falso). De uno en uno: 3 peldaños en 5 de 5
    (centrado, ±8 cm, girado 10°), antes 4 de 5. Vídeo nuevo `docs/videos/calleja_autonomia_vision_x8.mp4`.
  - **Lección:** varias simulaciones a la vez (load ≈ 9) hacen fallar la subida también con código que funciona:
    ensayos de uno en uno.
- **Robot real: hardware interface y calibración de servos (2026-12-14) [V en PC, dry run]:** xacro con
  `hardware:=gazebo|real`. En real se usa `lsrc_hardware/Pca9685SystemHardware` con `stair_climber_description/config/servos.yaml`
  (500-2500 µs, estimado; cableado y calibración reales del 2026-12-16, ver abajo). En bringup: `robot.launch.py` (robot real) y `servo_calibration.launch.py`
  (GUI C++/Qt en la Pi: montar a 90°, sentido, offset fino y recorrido entre límites del URDF; escribe `offset_rad` e
  `inverted`). Imágenes renderizadas del URDF (`tools/render_calibration_images.py`).
  - Arreglado en `lsrc_hardware`: con ros2_control 4.x sus interfaces de estado de estilo antiguo no se actualizaban
    (`/joint_states` fijo en el valor inicial); ahora usa `get_command`/`set_state`.
  - La Pi lleva Ubuntu Server (sin escritorio, 1 GB): la GUI se ve con `ssh -X` (recomendado, YAML en la Pi) o se
    separa con `gui:=false` (Pi) + `robot:=false` (portátil, YAML en el portátil).
  - Sin la Pi (2026-12-15): `servo_calibration_arduino.launch.py` + sketch `stair_climber_bringup/arduino/calleja_pca9685_slave`
    (Mega 2560 como esclavo serie de la PCA9685, mismas cuentas que `lsrc_hardware`). PDF: `docs/cableado/arduino_mega_calibracion.pdf`.
  - Pendiente: probar con los servos reales; confirmar los pulsos y el cableado; permisos de tiempo real en la Pi.
- **Red de la Pi (2026-12-16) [V con la Pi real]:** Pi 3 Model B (Wi-Fi solo 2.4 GHz), hostname `calleja`, root solo con
  llave. NetworkManager con `robotech` (SSID `Robotech` 2.4 GHz, prioridad 30), `hotspot` (20) y `eduroam` (10, PEAP/MSCHAPv2,
  contraseña en claro: el hash NT no funciona con NetworkManager). Tailscale (`ssh root@calleja` desde cualquier red, probado con
  la Pi en eduroam y el portátil en el taller), avahi (`calleja.local`) y vigilante `calleja-netwatch`. Vuelve sola tras un
  reinicio en 96 s. Hotspot probado (Tailscale por relevo). Red de rescate `Calleja-AP` (2026-12-18): con `hostapd` (`calleja-ap`); a mano con `calleja ap` / `calleja ap off` (corta el SSH; recomendado en la escalera), o sola tras 60 s reales sin red conocida (antes tardaba ≈ 7 min); LED azul en latido (L20/L21); `ssh root@10.42.0.1`, GUIs con `robot_ip:=10.42.0.1` (`calleja0` fija esa IP para DDS). Falta probarla en la escalera.
  Detalle y scripts en `docs/red_pi/` (claves fuera del repo).
- **Robot real montado (2026-12-16) [V con la Pi y los servos]:** PCA9685 en `/dev/i2c-1` 0x40; cableado del equipo
  canales 0-2 pierna derecha (cadera, fémur, tibia) y 3-5 izquierda; los 6 servos calibrados con la GUI por `ssh -X`
  (ninguno invertido; offsets en `servos.yaml`). La Pi no tiene `rosdep` y compila muy despacio (`lsrc_mov_control`
  > 20 min con swap). El multicast de DDS no pasa entre `Robotech` (2.4 GHz, la Pi) y `Robotech_5G`: hace falta
  `ROS_STATIC_PEERS` (IP de Tailscale). Teleop recomendado dentro de la Pi por SSH. Guía: `docs/robot_real/`.
  **Funcionan en el robot real:** gateo con teleop (Justo: "va perfecta"), HC-SR04 (27.6 cm, correcto) y cámara
  (`camera_ros` de apt + libcamera v0.8 compilada en `/root/libcamera_ws`, `source` de su `setup.bash`). Pendiente:
  vídeos, comprobar `camera_info` (aviso de nombre), subtensión de la Pi.
- **Lanzador del robot real `calleja` (2026-12-17) [V en la Pi, dry_run]:** tras el ensayo fallido en la escalera del
  2026-12-16 (dos stacks a la vez, cámara colgada por el orden de los `source`, Pi saturada por el rosbag), el robot
  real solo se arranca con `calleja start|stop|status|check|teleop|emote|bag` (`stair_climber_bringup/robot/`,
  servicio de systemd `calleja-robot`, `install.sh`; config local en `/etc/calleja.env`). Instalado en la Pi; scripts
  antiguos en `/root/scripts_antiguos/`. Falta probarlo con los servos.
  **Antes de ejecutar nada en la Pi (agentes incluidos):** `ssh root@calleja calleja status` y respetar
  `/root/CLAUDE.md` (fuente: `stair_climber_bringup/robot/reglas_pi.md`). Compilar solo con `calleja build`; robot,
  compilación y calibración de servos se excluyen entre sí. Cada SSH avisa si la Pi está ocupada.
- **Post-calibración de servos (2026-12-17) [V en sim con robot falso, sin probar en el robot real]:** la pierna
  derecha no baja tanto como la izquierda y los servos no hacen 180° con 500-2500 µs (Justo). Fase 1: topes reales
  servo a servo (pulsos sin clamp hasta 300-2700 µs) y gemelo de RViz ajustado a mano → recta pulso-ángulo y límites del
  URDF (también en sim) en `stair_climber_description/config/servo_ranges.yaml`. Fase 2: los dos pies al mismo xyz (IK,
  posturas sobre la mesa) y trim por servo. `calleja calib` en la Pi + `servo_post_calibration.launch.py robot:=false`
  en el portátil; `fake:=true` para probar sin robot. Nuevo `release_below` en `lsrc_hardware` (**hay que compilarlo en
  la Pi antes de `calleja calib`**: sin él, SOLTAR mandaría 300 µs). Tras calibrar: repetir `climb_178` y el gateo en
  Gazebo con los límites nuevos.
- **Velocidad regulable + gait tuner (2026-12-17) [V en sim, sin probar en el robot real]:** en el suelo del laboratorio
  los pies resbalan y el gateo es lento. Más `cmd_vel` = más frecuencia del gait (`speed.*`, factor 0.5-2.5, máx. 2 Hz,
  rampa; límites estimados) y el KT frena los pasos que pasarían del 90 % de la velocidad del servo. Calibración en
  vivo al estilo del `cpg_params_tester` de COCO: `calleja tune` en la Pi + GUI Qt `lsrc_gait_tuner_gui` en el
  portátil (`gait_tuner_gui.launch.py robot_ip:=`); guarda en `config/stair_climber_gait_real.yaml`, que solo carga
  el robot real. Ese fichero es ahora una copia del gait de simulación. En Gazebo, más de 1.4 Hz apenas acelera.
  Falta: compilar en la Pi (lsrc nuevo) y calibrar con el robot.
- **Torneo de controllers (decidido por Justo, 2026-12-17):** con el URDF calibrado, cada integrante (Erik, Justo,
  Juan, Rosi) desarrolla con su agente sus versiones del controller en `controllers/<persona>/<controller>/`, dentro
  del paquete `stair_climber_controllers` (no se crean paquetes; solo nodos, emotes, gaits y launch). Dos categorías:
  `subida` (prueba 1) y `autonomia` (prueba 2 + 1). Se evalúan con `controllers/torneo/evaluar.py`, igual para todos.
  Entregas hasta el 19-dic, 23:59. Los 2 mejores de cada categoría se prueban el 20-dic en la escalera real, y decide
  el real. Solo se compila lo de `controllers/seleccion.txt` (variable `CONTROLLERS`). **Agentes: leer
  `controllers/TORNEO.md` antes de tocar nada del torneo, y trabajar solo en la carpeta de su persona.**
  **Modelo congelado (2026-12-17): commit `2649e04`, modelo `b939848`.** Punto de partida: referencia `climb_178`
  39.3 / 100 en la batería oficial (cae en `resbala`). Evaluar con `--velocidad 0 --paralelo 4` (21-24 min en vez de 2 h);
  nunca por debajo de tiempo real: el watchdog del KT cuenta en tiempo de pared y corta los emotes (un emote = un paso).
- **Calibrador de la subida (2026-12-17) [V en sim, sin probar en el robot real]:** en el robot real `climb_178` no
  sube ni el primer peldaño (Justo): aproximación larga; en la elevación la cabeza se separa de la pared y cae hacia
  atrás («el vector de fuerzas no apunta suficiente hacia delante»); al recoger las piernas la tibia no se pliega tanto
  como en sim y empuja contra la contrahuella. Decisión de Justo: calibrador directo, fase a fase, parámetros por fase +
  keyframes editables, **siempre simétrico**, resultado en un emote aparte `climb_178_real` (la sim no cambia), sin
  autoguardado (Guardar a mano, también a medias). `stair_climber_locomotion/climb_tuner` (C++, sustituye al FTG,
  pasos de 1 s, comprueba IK y límites) + librería `climb_recipe` (8 fases; por defecto = `climb_178` punto a punto,
  test) + GUI `stair_climber_climb_tuner_gui` (portátil, gemelo en RViz, margen a los límites) + `calleja climb`.
  Receta en `config/climb_178_real.yaml`, notas en `config/climb_178_real_intentos.yaml`. Nuevo `deriva_x` en el empuje
  a fondo (antes vertical puro). Falta: compilar en la Pi y calibrar con el robot.
- **Supervisor + LEDs siempre activos (2026-12-17) [V en PC, sin probar en la Pi]:** merge del PR #16 de Juan
  (`stair_climber_supervisor`, `status_leds` rehecho, contrato `docs/estado_robot`). Decisión de Justo: corren siempre
  desde el arranque de la Pi (servicio `calleja-status`, habilitado por `install.sh`, `calleja leds`). Lo obligatorio
  sale del lanzador (`/run/calleja/robot.args`, unidad activa en el cgroup, `robot.failed` del `ExecStopPost`), no de
  flags. LEDs nuevos: robot parado L10-L12 (azul = red), compilando L08, robot caído E6. Los managers remapean `~/state`
  a `/calleja/behavior_state`; el torneo no se toca. El aviso de bajo voltaje está desactivado (Justo, 2026-12-17: salía con la batería
  cargada; además el blacklist de `raspberrypi_hwmon` lo deja sin sensor).
- **Recursos de la Pi (2026-12-18) [V en la Pi, dry run sin servos, CPU a 600 MHz por subtensión]:** todo junto
  (robot + cámara + sonar + visión + autonomía + supervisor/LEDs) satura la Pi: 392 % de CPU de 400, carga 12; RAM
  sobrada. Con cámara a 5 fps, control a 50 Hz y `/joint_states` a 25 Hz baja a 218 % (probado y deshecho: falta que
  Justo lo apruebe y lo pruebe con servos). Servicios que no se usan apagados con
  `stair_climber_bringup/tools/recursos_pi/optimizar_pi.sh` (apt enmascarado). Informe: `docs/robot_real/recursos_pi/`.
- **Subida real calibrada (2026-12-18) [V en el robot real, dato de Justo]:** `climb_178_real` sube la escalera del Lab III.
  Receta, emote, gait real y servos protegidos (huellas en la CI, CODEOWNERS, tag `calibracion-real-2026-12-18`). Gait real
  recalibrado con los pesos el mismo día. Optimizaciones de CPU de la Pi aplicadas (cámara 5 fps, control 50 Hz,
  `/joint_states` 25 Hz) y la autonomía usa `climb_178_real` con `real_robot:=true`: falta probarla en el robot real.
- **Macros del experto (2026-12-18/19) [V en Gazebo, en la Pi con dry_run y en el robot real en casa]:** decisión de
  Justo: grabar su teleop (gateo + subida) y reproducirla el día de la demo, por tiempo tal cual. Paquete
  `stair_climber_macro` (`macro_teleop`, `macro_player`, C++) + `calleja grabar <nombre>` / `calleja play
  <nombre>|stop|pausa|continuar`. Macros en `stair_climber_macro/macros/`: `ev1` (teleop del Lab III del 2026-12-18
  sacada del rosbag con `tools/bag_a_macro.py`: esquiva el tubo y sube 2 peldaños), `full_stairs` (11 peldaños) y
  `full_stairs_rapido` (con `climb_178_real_rapido`, la subida ×1.5, sin probar). `calleja play ev1` en casa: `DONE(2)`.
  Una subida se para a mitad (cancelación de emotes de `lsrc_mov_control`).
- **Pendiente tras la cabeza nueva:** alineación desde la izquierda (o que la cuadre la autonomía), ≤ 1 min por
  peldaño, regenerar el PDF de contexto con el hardware nuevo.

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
**manteniendo los mismos joints, topics y controladores** que en simulación (hecho el 2026-12-14 con `lsrc_hardware`;
falta probarlo con los servos).

## Estado actual (2026-12-07, hechos verificados; lo posterior está en "Locomoción" arriba)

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
- (2026-12-07) Justo cambia el montaje: la tibia se pliega 6° más. Tibia [0, 2.30472] / [0.83687, π].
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
├── stair_climber_manager/       # (M5) comportamiento de alto nivel (stairclimber_simple)
└── docs/                        # ensayos, contribuciones, material del informe
```

### Estado del robot y LEDs (contrato para los controllers)

Al programar o cambiar un **controller** (comportamiento autónomo, p. ej. los de `stair_climber_manager`), seguir
[`docs/estado_robot/README.md`](docs/estado_robot/README.md):

- Publicar el estado en **`/calleja/behavior_state`**, `std_msgs/String`, `QoS(1).reliable().transient_local()`,
  **en cada cambio** y al arrancar, con el formato **`"ESTADO: motivo"`** (y el mismo texto en el log;
  `RCLCPP_ERROR` si es `FAILED`).
- Nombres que entienden los LEDs: `WAIT_START`, `MEASURE`, `*TURN*` / `*ALIGN*` / `*LOOK*` / `FACE*` / `CORRECT`
  (girando), `CLIMB*` (subiendo), `STOPPED`, `DONE(n)` (n = peldaños), `FAILED(n)` (n = motivo, tabla del doc);
  cualquier otro = moviéndose.
- No tocar los GPIO de los LEDs (los usa `status_leds`, paquete `stair_climber_leds`) ni vigilar red, temperatura o
  nodos (lo hace `robot_supervisor`, paquete `stair_climber_supervisor`, en `/diagnostics` y `/robot_status`).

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
- Tibia más larga: hecho el 2026-12-09 (tibia larga + calcetín de TPU, ver arriba). Falta pesar las piezas.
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
