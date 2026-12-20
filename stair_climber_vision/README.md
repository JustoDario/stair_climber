# stair_climber_vision

Visión de Calleja (tarea 6, "Nodos de visión: escalera y obstáculo"). A partir de la imagen de la Raspberry Pi
Camera v1.3 publica dos ángulos:

- **Escalera:** ángulo entre el eje del robot y la **perpendicular a la escalera**.
- **Obstáculo:** **rumbo del obstáculo** (el tubo que está entre el robot y el primer peldaño).

No calcula distancias, solo ángulos. Usa OpenCV clásico (Canny + Hough, segmentación por color), sin redes
neuronales, para que funcione en la Raspberry Pi 3B.

## Interfaz

| Topic | Tipo | Significado |
|---|---|---|
| `/vision/stairs/angle` | `std_msgs/Float64` | Yaw [rad] de la normal de la escalera en `base_link`. **0 = cuadrado con la escalera**; **> 0 = girar a la izquierda** para cuadrarse. `NaN` = no ve la escalera |
| `/vision/obstacle/angle` | `std_msgs/Float64` | Rumbo [rad] del eje del obstáculo en `base_link`. **0 = de frente**; **> 0 = a la izquierda**. `NaN` = no hay obstáculo |
| `/vision/stairs/quality` | `std_msgs/Float64MultiArray` | Calidad de la escalera en cada fotograma: `[dispersión (rad), soporte, fracción de inliers, inliers, candidatas]`. Ver "Calidad de la escalera" |
| `/vision/debug_image` | `sensor_msgs/Image` | Imagen con las detecciones dibujadas. Solo se publica si alguien se suscribe |
| `/vision/nose_up/...` | los mismos | Los mismos cuatro topics, calculados con la segunda postura (`alt_posture.*`). Ver "Dos posturas" |

- **Entradas:** `/camera/image_raw` y `/camera/camera_info`. En el robot real vienen de `camera_ros`; en
  simulación, de la cámara de Gazebo (`stair_climber_description/urdf/sensors.urdf.xacro`). Los nombres son los
  mismos en los dos casos.
- **Pose de la cámara:** se toma de TF (`base_link` → `camera_optical_frame`).
- **Frecuencia:** publica un valor por cada fotograma procesado (a la frecuencia de la cámara, o 1 de cada
  `processing.every_n`).
- **Convenciones:** unidades SI y REP-103 (x adelante, y izquierda, ángulos positivos a la izquierda).

### Dos posturas

Los ángulos dependen de la altura y la inclinación de `base_link` sobre el suelo (`base.height`, `base.pitch`), y el
robot reposa en una de dos posturas que no se pueden predecir (ver "Postura del robot"). Por eso el nodo puede medir
**cada imagen con una segunda postura** (`alt_posture.enabled`, `alt_posture.height`, `alt_posture.pitch`) y publicar
esos ángulos en `/vision/nose_up/...`. Las aristas y la máscara de color se calculan una sola vez: la segunda postura
cuesta un 32 % más, no el doble (ver "CPU"). Elegir cuál usar le corresponde al nodo que consume los ángulos.

La postura también se puede cambiar **en marcha**, sin reiniciar el nodo (por ejemplo, desde el comportamiento o
desde una IMU si se monta):

```bash
ros2 param set /stair_vision_node base.pitch -0.197
ros2 param set /stair_vision_node base.height 0.048
```

Vale para `base.height/pitch/roll` y `alt_posture.height/pitch/roll`. Al cambiarla se reinicia el filtro de esa
postura.

### Calidad de la escalera

`/vision/stairs/quality` se publica en cada fotograma, se detecte o no la escalera (`NaN` si no hay aristas):

| Campo | Significado |
|---|---|
| dispersión [rad] | Desviación (circular, ponderada) de las direcciones de **todas** las aristas horizontales candidatas |
| soporte | Peso de la familia elegida / anchura de la imagen (se pide ≥ `stairs.min_support`) |
| fracción de inliers | Peso de la familia elegida / peso de todas las candidatas |
| inliers, candidatas | Número de segmentos |

Todas las aristas de una escalera son paralelas: con la postura correcta sus direcciones coinciden y con una
equivocada se abren en abanico. En Gazebo, con el robot morro arriba, la dispersión fue 1.4-3.7° con la postura
correcta frente a 15-51° con la otra (revisión de Justo, 2026-12-16). **Pero no siempre distingue:** morro abajo solo
se ven 2-4 aristas y las dos posturas dan dispersiones parecidas. Y un suelo con dibujo (baldosas, tablas) también la
sube. `stairs.max_spread` publica `NaN` si la dispersión lo supera; está **desactivado** (0) hasta fijarlo con
imágenes reales.

## Uso

```bash
cd ~/calleja_ws && colcon build --packages-select stair_climber_vision && source install/setup.bash
ros2 launch stair_climber_vision vision.launch.py real_robot:=true    # robot real (postura medida)
ros2 launch stair_climber_vision vision.launch.py use_sim_time:=true  # con la simulación en marcha
ros2 topic echo /vision/stairs/angle
ros2 run rqt_image_view rqt_image_view /vision/debug_image            # para ajustar
```

Para probarlo en el escenario de la prueba (robot a 20 cm de la contrahuella y el tubo en medio):

```bash
ros2 launch stair_climber_bringup autonomy_simulation.launch.py manager:=false
ros2 launch stair_climber_vision vision.launch.py use_sim_time:=true
```

## Cámara y resolución

- **Cámara:** Raspberry Pi Camera v1.3 (OV5647) a 640 × 480, en el modo 2×2 *binned* (campo de visión completo).
- **Intrínsecos:** del `/camera/camera_info`. En el robot real, calibrados el 2026-12-16 (fx 621.3, cx 330.2, cy 249.4,
  con distorsión; `stair_climber_bringup/config/camera_info/rpi_camera_v13.yaml`, ver la
  [calibración](../stair_climber_bringup/tools/calibracion_camara/README.md)). En Gazebo, los nominales del datasheet:
  FoV horizontal 53.5° → fx = fy = 634.8 px, sin distorsión.
- **Procesado:** el nodo reduce la imagen a **320 × 240** (`processing.width`) antes de procesarla, para la Pi 3B.
  Todas las pruebas de abajo están hechas a esa resolución.
- **Pose:** la cámara está en la cara frontal de la cabeza, horizontal respecto a `base_link`. Parado, `base_link`
  queda a ≈ 4.1 cm del suelo con el morro 12.6° hacia abajo, o a ≈ 4.8 cm con el morro 11.3° hacia arriba (ver
  "Postura del robot"). Estos datos están **estimados** en Gazebo; hay que medirlos en el robot real.
  - Como TF no da la altura ni la inclinación respecto al suelo, van en los parámetros `base.height` y `base.pitch`.
  - Resultado (morro abajo): la lente queda a **≈ 5 cm del suelo**, mirando 12.6° hacia abajo.

## Cómo funciona

### Escalera

1. **Aristas horizontales:** cada arista horizontal de un peldaño (base de la contrahuella, borde del peldaño) es
   una recta 3D paralela al suelo. Cada segmento que encuentra Hough define un plano con el centro de la cámara, y
   la recta horizontal de ese plano da la dirección de la arista en `base_link`.
2. **Familias de direcciones:** las direcciones se agrupan en un histograma, ponderado por la longitud del segmento
   y por lo bien definida que está su dirección.
3. **Elección de la familia:**
   - Con la cámara tan baja, la única arista de la escalera que se ve suele ser la base de la primera contrahuella,
     que es una línea del suelo igual que las juntas de unas baldosas.
   - De las familias con ángulo plausible (`stairs.max_angle`) se elige la que llega **más lejos**, medida a lo
     largo de su propia normal: la contrahuella tapa el suelo que hay detrás, así que cualquier otra línea del
     suelo está más cerca.
4. **Ángulo:** se publica la normal a esa dirección.

### Obstáculo (`floor_contrast`, por defecto)

1. **Color del suelo:** se aprende de la franja inferior de la imagen.
   - Si el tubo tapa casi toda la imagen (posición de salida), esa franja es casi toda tubo.
   - Para evitarlo se descartan las columnas en las que el color sigue sin cortes desde abajo hasta por encima del
     horizonte. El suelo nunca llega al horizonte, así que esas columnas son un objeto vertical.
2. **Píxeles de obstáculo:** todo lo que tiene otro color (Lab `a`, `b`) o un brillo muy distinto. Las sombras solo
   oscurecen el suelo, así que no cuentan como obstáculo.
3. **Zona de búsqueda:** solo el suelo a menos de `obstacle.max_distance` y por delante de la escalera. Se toma la
   mancha más cercana.
4. **Rumbo del eje:**
   - Para un objeto vertical, los rayos a sus bordes izquierdo y derecho son planos verticales: el acimut de cada
     borde no depende de la fila. El eje queda en medio de los dos bordes.
   - La distancia al eje sale del punto de contacto con el suelo y de la anchura angular. No hace falta saber el
     diámetro del tubo.
   - Si un borde se sale de la imagen, se usa el otro borde y el radio del tubo (`obstacle.tube_radius`).
   - Se toma el acimut que comparten más filas (±1°), no la mediana: así una sombra pegada al tubo no lo desplaza.
5. **Solo objetos altos:** se aceptan manchas que suben por encima del horizonte. El tubo (50 cm) siempre lo hace con
   la cámara a 5 cm; las marcas del suelo (juntas, vetas, manchas de luz) nunca. Las filas cubiertas de lado a lado
   (una contrahuella vista de frente) no cuentan.
6. **No es una contrahuella:** si la escalera no se ha detectado, la franja de la contrahuella también es alta y
   distinta del suelo. Un tubo apoya en el suelo en un **arco** y una contrahuella o una pared en una **recta**: se
   descarta la mancha cuyo borde inferior es una recta en la imagen (una recta en el suelo lo es también en la imagen)
   y que mide en el suelo más de `obstacle.max_base_length` (0.165 m), o más que el radio del tubo y mucho más recta
   de lo que se vería la base de un tubo a esa distancia. Lejos, la base de un tubo también parece recta, pero es
   corta.

### Obstáculo (`color`)

Como `floor_contrast`, pero los píxeles de obstáculo salen de un rango HSV fijo (`obstacle.hsv_low/high`) en lugar del
color del suelo medido en la imagen. El resto (regiones más altas que la cámara, base recta, rumbo) es igual.

- `obstacle.hsv_background: false`: el rango es el color del tubo.
- `obstacle.hsv_background: true`: el rango es el color del fondo (suelo y escalera) y el tubo es lo que queda fuera.
  Es lo que conviene en el laboratorio: el beige tiene un tono definido y ocupa casi toda la imagen. El gris del
  tubo, en cambio, no tiene tono (H no sirve) y solo se distingue por la saturación.
- Con V abierto, una sombra sobre el beige sigue siendo beige (cambia el brillo, no el tono ni la saturación), así
  que no se confunde con el tubo. Tampoco depende de ver el suelo abajo, así que funciona con el tubo tapando la
  parte de abajo de la imagen.
- Los rangos de `config/vision.yaml` son **estimados**. Hay que medirlos con imágenes reales del laboratorio, con su
  luz y la cámara del robot. Algo de color cálido en la luz o un balance de blancos distinto da saturación al gris.

Una base cortada por un lado de la imagen solo enseña parte del arco del tubo, que puede parecer recto. En ese
caso solo se descarta si el tramo recto mide más que el diámetro del tubo (`floor_contrast` y `color`).

### Obstáculo (`vertical_edges`)

No usa el color del suelo ni el del tubo, solo su forma: los lados del tubo son **aristas verticales en 3D**. Es el
mismo truco que la escalera, pero con aristas verticales en lugar de horizontales.

1. **Aristas:** Canny sobre los tres canales Lab (cambios de brillo y de color) y Hough de segmentos casi verticales.
   No depende de la postura: se calcula una vez por imagen.
2. **¿Vertical en 3D?** El plano que pasa por la cámara y una arista vertical es vertical
   (`obstacle.edge_vertical_tolerance`). El acimut de ese plano es el rumbo de la arista, y todos los trozos de una
   misma arista lo comparten aunque cambie el contraste (suelo detrás abajo, escalera detrás arriba): se agrupan por
   acimut.
3. **Más alto que la cámara:** la arista tiene que subir por encima del horizonte. Una línea del suelo que se aleja
   del robot (juntas, cinta) se ve igual que una vertical, pero nunca pasa del horizonte. Cerca de los lados de la
   imagen una arista puede salirse por el lado antes del horizonte: esas solo valen emparejadas.
4. **Pareja de lados:** con el radio del tubo conocido, la distancia sale de la anchura angular:
   D = R / sin(semianchura), y el eje queda en medio. El pie de cada lado, si se ve, tiene que estar donde apoyaría
   un tubo de ese tamaño. Eso descarta objetos más anchos, como los dos extremos de una escalera estrecha. Solo cuenta
   como pie si justo dentro del tubo cambia el color (tubo → suelo) y justo fuera no.
5. **Un solo lado a la vista** (tubo cerca y descentrado). Si el pie del tubo se ve, su base es un círculo del radio
   conocido, tangente a la arista: se busca en qué lado (y a qué distancia) la base que se ve encaja con ese círculo.
   Eso da el lado y la distancia, aunque el suelo y la escalera sean del mismo color. Si no encaja en ninguno (el pie
   no se ve, o está tan lejos que la base parece recta), el tubo está en el lado en el que un objeto cubre la imagen
   desde encima del horizonte hasta más abajo del final de la arista. En el lado de una escalera o una pared, el
   objeto acaba donde acaba la arista, sobre una recta.
6. **Tubo llenando la imagen** (posición de salida, tubo centrado): sin aristas y con un objeto vertical en toda la
   anchura, el tubo está de frente. El error es lo que el tubo sobresale del campo de visión (≈ 1°).

| Caso | Error en las pruebas sintéticas |
|---|---|
| Los dos lados a la vista | ≤ 0.1° |
| Un lado y su pie a la vista (suelo de otro color que el tubo) | ≤ 0.3° |
| Un lado, el tubo llega al borde inferior | ≤ 3° |
| Un lado y el pie **no** se ve (tubo del color del suelo) | 3-7°, siempre del lado correcto |

En el último caso la distancia no se puede observar: se acota (el otro lado está fuera de la imagen; si el tubo llega
abajo, su frente está más cerca que la fila inferior) y el rumbo queda dentro de un margen de varios grados.

Por imagen, en un núcleo del i7-14700K: 0.45 ms con los dos lados a la vista y 1.24 ms con uno (el ajuste del
círculo), frente a 1.55 ms de `floor_contrast`. La segunda postura no cuesta casi nada.

**Aspecto del laboratorio** (dato del equipo, 2026-12-16: tubo de PVC gris de Ø 11 cm; escalera beige claro y suelo
del mismo color. Pruebas sintéticas, 7 posiciones):

- `vertical_edges` da el rumbo en las 7, con un error ≤ 0.3°.
- `color` con el rango del beige como fondo (estimado) lo da en las 7, con un error ≤ 1.7°. Con el rango del gris del
  tubo, igual.
- `floor_contrast` lo da en 5, con un error ≤ 0.3°. No lo detecta en las dos más cercanas (tubo a 16 cm): el tubo
  tapa la parte de abajo de la imagen, que es donde mide el color del suelo. Con el color del suelo dado
  (`obstacle.floor_lab`) lo da en las 7.
- Sombra dura del tubo sobre el beige: `vertical_edges` y `color` (fondo) dan el rumbo; `floor_contrast` no ve el
  tubo.
- La sombra dura de Gazebo no afecta a `vertical_edges`: una sombra en el suelo no tiene aristas verticales que pasen
  del horizonte.
- **Escalera del color del suelo:** sus aristas solo se ven por la diferencia de luz entre la contrahuella (vertical)
  y el suelo y las huellas (horizontales). Con la contrahuella un 10 % más oscura se detecta igual que antes. Con un
  6 % hace falta bajar `stairs.canny_high` a 30 (y `stairs.canny_low` a 10), y con un 3 % a 25. En las pruebas
  sintéticas eso no dio falsas escaleras en un suelo vacío, pero hay que comprobarlo con imágenes reales antes de
  cambiar los valores por defecto.

## Parámetros

Todos están en [`config/vision.yaml`](config/vision.yaml), comentados. Los principales:

| Parámetro | Valor | Notas |
|---|---|---|
| `use_tf`, `base_frame` | `true`, `base_link` | Pose de la cámara por TF |
| `camera.xyz`, `camera.rpy` | `[0.0393, 0.0001, 0.0185]`, `[0, 0, 0]` | Respaldo sin TF: `camera_link` en `base_link` (CAD, `sensors.urdf.xacro`) |
| `base.height`, `base.pitch` | 0.041 m, 0.219 rad | **Estimado** en Gazebo (morro abajo). Con `real_robot:=true`, los del robot real: 0.034 m (CAD, cuerpo plano en el suelo) y 0.052 rad (medido) ([`config/vision_robot_real.yaml`](config/vision_robot_real.yaml)). Se pueden cambiar en marcha |
| `alt_posture.enabled` / `height` / `pitch` | `true` / 0.048 m / −0.197 rad | Segunda postura (**estimado**, morro arriba), publicada en `/vision/nose_up/...`. Robot real: la misma que `base` (hay una sola postura) |
| `processing.width` / `every_n` / `smoothing` | 320 / 1 / 0.5 | Velocidad y filtrado |
| `stairs.canny_low/high` | 20 / 60 | Bajos: contrahuella y huella suelen ser del mismo material |
| `stairs.max_angle` | 1.0 rad | Mayor \|ángulo\| plausible: el robot está de cara a la escalera |
| `stairs.min_support` | 0.1 | Súbelo si ve "escaleras" en juntas del suelo. Robot real: 0.05, con `blur_kernel` 7 y `hough_min_length` 0.10 (rosbag `ev1`) |
| `stairs.max_spread` | 0 (desactivado) | `NaN` si la dispersión de las aristas es mayor. Fijarlo con imágenes reales |
| `obstacle.method` | `floor_contrast` | `color` (con `obstacle.hsv_*`) o `vertical_edges`. **Robot real: `vertical_edges`** (ajustado con el rosbag `ev1`, ver Resultados) |
| `obstacle.chroma/bright/dark_threshold` | 12 / 90 / 90 | Diferencia Lab con el suelo |
| `obstacle.vertical_step/drift_threshold` | 10 / 25 | Detección de columnas tapadas por un objeto vertical (0 = desactivada) |
| `obstacle.floor_lab` | auto | Color del suelo fijo `[L, a, b]` (OpenCV, 0-255). Con el color del suelo dado, `floor_contrast` también ve el tubo a 16 cm. Depende de la luz (sobre todo L): medirlo en el laboratorio |
| `obstacle.hsv_low` / `hsv_high` / `hsv_background` | beige `[8, 25, 50]`-`[32, 140, 255]`, fondo | Método `color` (**estimado**). Para el tubo gris en sí: `[0, 0, 40]`-`[179, 30, 230]` sin fondo |
| `obstacle.max_distance` | 0.8 m | Zona de búsqueda en el suelo |
| `obstacle.require_vertical` | `true` | Solo obstáculos que suben por encima del horizonte (nunca marcas del suelo) |
| `obstacle.tube_radius` | 0.055 m | Tubo de PVC gris de Ø 11 cm (dato del equipo, 2026-12-16) |
| `obstacle.max_base_length` / `straight_base_tolerance` | 0.165 m / 0.005 | Base recta más larga que esto = contrahuella, no tubo (1.5 × Ø; el factor es **estimado**; 0 = desactivado) |
| `obstacle.edge_*` | Canny 20/60, 0.10, 0.03, 0.10 rad | Solo `vertical_edges` |

## Pruebas

### Unitarias

`test/test_detectors.cpp`, sin ROS. Un pequeño trazador de rayos dibuja el suelo, una escalera girada un ángulo
conocido y un tubo. Comprueba que los ángulos recuperados coinciden: escalera ±1.5° y obstáculo ±2°, con la cámara
por encima y por debajo del borde del peldaño, y casos sin nada a la vista. También:

- la contrahuella vista de frente sin detectar la escalera no es un obstáculo (4 vistas, aspecto de Gazebo: suelo
  claro y escalera oscura), y el tubo sigue detectándose de 25 a 55 cm y delante de la contrahuella;
- la dispersión de las aristas crece con la postura equivocada;
- medir dos posturas compartiendo el trabajo da lo mismo que medirlas por separado.

```bash
colcon test --packages-select stair_climber_vision && colcon test-result --verbose
```

### Gazebo, solo la cámara

`test/sim/`: un mundo con la cámara fija a la altura y la inclinación del robot gateando, la escalera del Lab III
(contrahuella 179 mm, huella 298 mm) y un tubo (Ø 11 cm por defecto). Para probar la robustez se puede elegir:

- `--floor`: suelo liso, baldosas de 30 cm alineadas con la escalera o con el mundo, granito o madera;
- `--stairs`: escalera lisa, de granito, con banda antideslizante oscura en el borde, o del mismo material que el
  suelo;
- `--light`: sol duro con sombras, luces de techo, poca luz, luz lateral rasante o sobreexpuesta.

```bash
src/stair_climber/stair_climber_vision/test/sim/run_sim_check.sh --stair-angle 12 --stair-dist 0.45 \
  --tube 0.25 0.07 --floor tiles --stairs granite --light overhead
```

### Gazebo, robot completo

Escenario de `autonomy_simulation.launch.py`. Los resultados están en la sección siguiente.

## Resultados

### Robot real: ajuste con el rosbag `ev1` (2026-12-20)

Rosbag de la teleop del Lab III del 2026-12-18 (`ev1`, 340 s, 1688 imágenes a 5 fps, luz y tubo reales): arranque a
20 cm con el tubo delante y parado 40 s, retroceso, rodeo, aproximación a la contrahuella y subidas. Los detectores se
pasaron sin conexión por todas las imágenes, igual que el nodo: calibración y pose de la cámara del propio bag,
`real_robot:=true` y 320 px. No hay ángulos reales medidos; se compara la estabilidad con el robot parado y la
geometría vista en las imágenes (el tubo, ligeramente a la derecha del centro, y la base de la contrahuella, casi
horizontal en la imagen al inicio).

| Medida (filtro del nodo + mediana de 2.5 s, como el manager) | Antes | Ajustado |
|---|---|---|
| Tubo al inicio, parado (10 / 20 / 30 / 38 s) | sin detección (0 de 185 imágenes) | −2.2 / −2.2 / −2.2 / −2.3° (183 de 185) |
| Escalera al inicio, parado (10 / 20 / 30 / 38 s) | −13.2 / 1.0 / −3.5 / −18.3° | 1.4 / 2.1 / 0.4 / 1.2° |
| Escalera acercándose a la contrahuella tras el rodeo (92.5 / 96 / 100 s) | sin detección / 5.4 / 13.6° | 7.4 / 7.8 / 6.0° |
| Tubo detectado sin tubo a la vista (100-340 s) | 93 imágenes | 2 imágenes |

- **Tubo:** con `floor_contrast` el gris del tubo apenas se distingue del suelo beige claro; `vertical_edges` encuentra
  sus dos lados contra la pared.
- **Escalera:** al inicio, la base del tubo se tomaba como la contrahuella (−13 a −18°). Con más desenfoque
  (`stairs.blur_kernel` 7) desaparece; con segmentos más cortos (`hough_min_length` 0.10) se encuentra el trozo de la
  base de la contrahuella que queda junto al tubo, y con `min_support` 0.05 se acepta la contrahuella al acercarse.
- Solo en [`config/vision_robot_real.yaml`](config/vision_robot_real.yaml); la simulación no cambia.
- CPU: en el portátil, ≈ 1.1 ms por imagen frente a ≈ 0.7 ms (sin decodificar). En la Pi, **sin medir**.
- Limitaciones: un solo bag, con una sola luz; durante las subidas la escalera da valores sin sentido (la cámara mira a
  la huella), pero entonces el manager no la usa. El rosbag de la prueba de autonomía en casa (2026-12-19) no sirve
  para la escalera (no hay); en él el tubo se detecta en todas las imágenes del arranque.

Las pruebas siguientes son del 2026-12-15, a 320 × 240 y en Gazebo Harmonic, salvo las unitarias. Error = medido − real.

### Ciclo girar-parar-medir (robot completo, sin obstáculo a la vista)

El robot empieza desplazado 20 cm a un lado y girado ±34°. Repite 7 veces: girar 2 s con `/cmd_vel` (≈ 10°),
parar y leer el ángulo. Se probó con `base.pitch` igual a la postura real de ese momento (−11.3°, ver
"Postura del robot").

| Recorrido | Pasos | Rango real | Error máximo | Error cerca de 0° |
|---|---|---|---|---|
| Girando a la derecha | 7 | −13° … +49° | 1.4° | 0.0° / 0.6° |
| Girando a la izquierda | 7 | +19° … −37° | 1.0° | 0.0° / 0.5° |

Las medidas se tomaron con el robot ya parado. Mientras gatea, el error medio es de 14-17°, porque la inclinación
cambia en cada paso (ver "Postura del robot").

### Robot quieto, desplazado tras esquivar el tubo (sin obstáculo a la vista)

| Posición | Real | Medido | Error |
|---|---|---|---|
| y = −20 cm, girado −40° / −20° / 0° / +20° / +40° | +34.5° / +10.9° / +0.9° / −8.6° / −26.5° | +34.9° / +11.2° / +0.6° / −7.8° / −24.3° | +0.4° / +0.3° / −0.4° / +0.9° / +2.2° |
| y = +20 cm, girado −20° / 0° / +20° / +40° | +10.8° / +1.0° / −8.9° / −26.6° | +11.3° / +1.7° / −7.8° / −24.3° | +0.4° / +0.7° / +1.1° / +2.3° |
| Casters a 34 cm, y = −20 cm, girado ±20° | +11.3° / −9.5° | +9.6° / −8.4° | −1.7° / +1.1° |

No hubo falsos obstáculos.

### Escenario de la prueba (robot completo, `autonomy_simulation.launch.py`)

Robot con los casters a 20 cm de la contrahuella y tubo de Ø 10 cm en medio (antes de saber que el tubo real mide
11 cm).

| Caso | Obstáculo: real → medido | Escalera |
|---|---|---|
| De frente | +0.7° → +0.7° | No se ve (la tapa el tubo): `NaN` |
| Robot girado +10° / −15° | −5.7° → −4.1° / +9.6° → +8.0° | `NaN` / +2.2° de error |
| Tubo desplazado +4 / −4 / +8 cm | +14.8° → +14.2° / −13.5° → −9.8° / +23.1° → +24.4° | Error < 1° |
| Robot 25 cm más atrás, de frente / girado +12° | +14.2° → +18.7° / −17.6° → −22.8° | Casi nunca la detecta (base a 50 cm) |
| Al lado del tubo tras esquivarlo | — (no hay falsos obstáculos) | +1.0° de error |

Cuando el tubo está tan cerca que uno de sus bordes sale de la imagen, el rumbo usa el otro borde y
`obstacle.tube_radius`; el error sube a 2-5°.

### Robustez a texturas e iluminación (solo la cámara)

75 combinaciones con la cámara a la altura del robot (5 cm, 12.6° hacia abajo):

- **suelos:** liso, baldosas de 30 cm alineadas con la escalera, baldosas alineadas con el mundo, granito, madera;
- **escaleras:** lisa, granito, banda antideslizante oscura, mismo material que el suelo;
- **luces:** sol duro con sombras, luces de techo, poca luz, luz lateral rasante, sobreexpuesta;
- **escenas:**
  - "escalera": escalera a 40 cm;
  - "ambos": escalera a 45 cm con un tubo delante;
  - "salida": escalera a 26 cm con el tubo en medio (que la escalera no se vea se cuenta como correcto).

| | Escalera | Obstáculo |
|---|---|---|
| Total | 60 / 75 | 65 / 75 |
| Escena "escalera" / "ambos" / "salida" | 23/25 · 14/25 · 23/25 | 23/25 · 21/25 · 21/25 |
| Suelo de madera | 15/15 | 7/15 (mismo color que el tubo naranja) |
| Resto de suelos | 45/60 | 58/60 |
| Error en los casos correctos (mediana / máximo) | 0.6° / 2.9° | 0.9° / 1.6° |

Fallos que quedan:

- **Tubo del color del suelo** (madera y tubo naranja): el método `floor_contrast` no puede distinguirlos. Usar
  `obstacle.method: color` si el tubo es de un color distinto al del suelo.
- **Escalera a ≥ 45 cm con el tubo delante:** la base de la contrahuella se ve casi en el horizonte (cámara a 5 cm)
  y en parte tapada. A 40 cm o menos, 23 de 24.
- **Granito o baldosas con luz rasante:** alguna arista del suelo gana a la de la escalera (errores de 3-20°).

### Postura del robot (importante)

En Gazebo, con **los mismos ángulos de articulación**, el robot reposa en una de dos posturas:

- **morro 12.5° hacia abajo** (casters en el suelo);
- **morro 11.3° hacia arriba** (casters en el aire).

**Cuál de las dos no se puede predecir.** Tras girar quedó morro arriba; tras avanzar, en mis pruebas unas veces una y
otras otra, y en las de Justo (2026-12-16) morro arriba en 6 de 6; tras retroceder, varía. Un emote corto para
asentarlo lo dejó morro abajo en 4 de 8. Mientras gatea, la inclinación pasa por todo ese rango.

- No hay IMU, y la postura no se puede deducir de TF ni de `joint_states`.
- Con el valor de la otra postura, el error en la escalera es de 15-50° y puede cambiar de signo. Sin embargo, no
  siempre sale `NaN`: el consumidor no puede saber que el valor es malo solo con el ángulo.
- El error crece con el ángulo a la escalera: a 0° las dos posturas dan lo mismo.
- Por eso el nodo mide las dos (ver "Dos posturas") y publica la dispersión de las aristas (ver "Calidad").
- **Lo primero es medirlo en el robot real** (inclinómetro del móvil sobre la tapa, unas 10 veces tras avanzar y tras
  retroceder). Si el robot real siempre queda igual, basta con poner ese valor en `base.*` y desactivar la segunda.

**Condición de uso para el nodo que consuma los ángulos:** solo son fiables con el robot parado y en la postura
configurada en `base.height` / `base.pitch`. Este nodo publica siempre lo que mide; decidir cuándo fiarse de ese
valor le corresponde al nodo que lo use.


## Limitaciones y puntos abiertos

- **Pose de la cámara:**
  - `base.height` y `base.pitch` están medidos en simulación. El robot tiene dos posturas de reposo (ver
    "Postura del robot"); hay que medirlas en el robot real y decidir cómo conocerlas.
  - Los ángulos solo son fiables con el robot parado (ver "Postura del robot").
  - Con la cámara a 5 cm del suelo, desde la posición de salida **solo se ve el tubo**: la escalera queda detrás y
    se publica `NaN`. El ángulo de la escalera está disponible cuando el tubo deja de taparla (al rodearlo o con el
    robot girado).
- **Distancia mínima:** sobre la huella, con la contrahuella siguiente a menos de 0.10 m, la escalera no se ve (la
  arista superior sale del campo vertical de 41.4° y la base se confunde con la huella). A 0.15 m la detecta. Por
  debajo de eso hay que usar el sonar.
- **Sombras:** con `floor_contrast`, la sombra dura de la luz direccional de Gazebo, pegada al tubo, puede desviar
  su rumbo hasta 13° (revisión de Justo). No se ha corregido: en el laboratorio la luz es difusa. `vertical_edges` no
  se ve afectado.
- **CPU:** por imagen, en un núcleo del PC de pruebas (i7-14700K): 1.35 ms con una postura y 1.79 ms con las dos;
  dos nodos serían 2.70 ms. El reparto: aristas 0.26 ms, obstáculo 1.0 ms. Un núcleo Cortex-A53 de la Pi 3B
  es mucho más lento y comparte la CPU con `camera_ros`, `ros2_control` y la locomoción: **medirlo en la Pi**
  (`top`). Como los ángulos solo se leen con el robot parado, 5-10 fps sobran: bajar los fps de `camera_ros` o
  subir `processing.every_n`. No bajar `processing.width` de 320 sin probar con imágenes reales.
- **Tubo, escalera y suelo:** el tubo es de PVC gris, de Ø 11 cm; la escalera es beige claro y el suelo del mismo color
  (dato del equipo, 2026-12-16). La altura del tubo no está confirmada. El mundo de Gazebo de `stair_climber_bringup`
  se actualiza a estos colores en otra PR (JustoDario/stair_climber#7).
  - Métodos que en las pruebas sintéticas encuentran el tubo en todas las posiciones: `vertical_edges`, `color` con
    el beige como fondo, y `floor_contrast` con el color del suelo dado. El método por defecto sigue siendo
    `floor_contrast` midiendo el suelo en la imagen, que no ve el tubo a 16 cm.
  - Los rangos HSV y el color del suelo (`obstacle.hsv_*`, `obstacle.floor_lab`) son **estimados**: medirlos con
    imágenes reales del laboratorio.
- **Escalera del color del suelo:** sus aristas solo se ven por la diferencia de luz entre la contrahuella y el suelo.
  En las pruebas sintéticas hace falta que la contrahuella salga un 10 % más oscura con los valores por defecto, o un
  3-6 % bajando `stairs.canny_high`. Comprobarlo con imágenes reales.
- **Intrínsecos:** son los nominales del datasheet; falta calibrar la cámara montada (`camera_calibration` con un
  tablero impreso). El rumbo del tubo y el ángulo de la escalera dependen de fx y cx.
- **Enfoque:** la v1.3 viene enfocada de 1 m a infinito y la escalera está a 20-60 cm. Comprobarlo y girar la lente
  si hace falta: un mal enfoque quita más aristas que cualquier umbral.
- **Imágenes reales:** falta ajustarlo con imágenes reales de la escalera del Lab III, como pide la tarea. Grabar un
  rosbag (`/camera/image_raw /camera/camera_info /front_distance /tf /tf_static`) con ángulos conocidos (cinta en el
  suelo a 0°, ±10°, ±20°), distancias de 0.2 a 0.6 m, el tubo en 3-4 posiciones, con luces encendidas y apagadas, y
  anotando la postura en cada toma. Reproducirlo con `ros2 bag play` y ajustar los umbrales solo con esos datos.
