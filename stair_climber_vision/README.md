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
| `/vision/debug_image` | `sensor_msgs/Image` | Imagen con las detecciones dibujadas. Solo se publica si alguien se suscribe |

- **Entradas:** `/camera/image_raw` y `/camera/camera_info`. En el robot real vienen de `camera_ros`; en
  simulación, de la cámara de Gazebo (`stair_climber_description/urdf/sensors.urdf.xacro`). Los nombres son los
  mismos en los dos casos.
- **Pose de la cámara:** se toma de TF (`base_link` → `camera_optical_frame`).
- **Frecuencia:** publica un valor por cada fotograma procesado (a la frecuencia de la cámara, o 1 de cada
  `processing.every_n`).
- **Convenciones:** unidades SI y REP-103 (x adelante, y izquierda, ángulos positivos a la izquierda).

## Uso

```bash
cd ~/calleja_ws && colcon build --packages-select stair_climber_vision && source install/setup.bash
ros2 launch stair_climber_vision vision.launch.py                     # robot real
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
- **Intrínsecos:** nominales del datasheet. FoV horizontal 53.5° → fx = fy = 634.8 px
  (`stair_climber_bringup/config/camera_info/rpi_camera_v13.yaml`). Hay que sustituirlos por una calibración real.
- **Procesado:** el nodo reduce la imagen a **320 × 240** (`processing.width`) antes de procesarla, para la Pi 3B.
  Todas las pruebas de abajo están hechas a esa resolución.
- **Pose:** la cámara está en la cara frontal de la cabeza, horizontal respecto a `base_link`. Al gatear,
  `base_link` va a ≈ 4.1 cm del suelo con el morro 12.6° hacia abajo. Este dato está **estimado** en Gazebo, con el
  robot parado en la postura de gateo; hay que medirlo en el robot real.
  - Como TF no da la altura ni la inclinación respecto al suelo, van en los parámetros `base.height` y `base.pitch`.
  - Resultado: la lente queda a **≈ 5 cm del suelo**, mirando 12.6° hacia abajo.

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
     borde no depende de la fila. Se toma la mediana por filas, y el eje queda en medio de los dos bordes.
   - La distancia al eje sale del punto de contacto con el suelo y de la anchura angular. No hace falta saber el
     diámetro del tubo.
   - Si un borde se sale de la imagen, se usa el otro borde y el radio del tubo (`obstacle.tube_radius`).
   - Se toma el acimut que comparten más filas (±1°), no la mediana: así una sombra pegada al tubo no lo desplaza.
5. **Solo objetos altos:** se aceptan manchas que suben por encima del horizonte. El tubo (50 cm) siempre lo hace con
   la cámara a 5 cm; las marcas del suelo (juntas, vetas, manchas de luz) nunca. Las filas cubiertas de lado a lado
   (una contrahuella vista de frente) no cuentan.

Cuando se sepa el color del tubo, `obstacle.method: color` con un rango HSV es más robusto.

## Parámetros

Todos están en [`config/vision.yaml`](config/vision.yaml), comentados. Los principales:

| Parámetro | Valor | Notas |
|---|---|---|
| `use_tf`, `base_frame` | `true`, `base_link` | Pose de la cámara por TF |
| `camera.xyz`, `camera.rpy` | `[0.0393, 0.0001, 0.0185]`, `[0, 0, 0]` | Respaldo sin TF: `camera_link` en `base_link` (CAD, `sensors.urdf.xacro`) |
| `base.height`, `base.pitch` | 0.041 m, 0.219 rad | **Estimado** en Gazebo (postura de gateo). Medir en el robot real |
| `processing.width` / `every_n` / `smoothing` | 320 / 1 / 0.5 | Velocidad y filtrado |
| `stairs.canny_low/high` | 20 / 60 | Bajos: contrahuella y huella suelen ser del mismo material |
| `stairs.max_angle` | 1.0 rad | Mayor \|ángulo\| plausible: el robot está de cara a la escalera |
| `stairs.min_support` | 0.1 | Súbelo si ve "escaleras" en juntas del suelo |
| `obstacle.method` | `floor_contrast` | `color` + `obstacle.hsv_low/high` cuando se sepa el color |
| `obstacle.chroma/bright/dark_threshold` | 12 / 40 / 90 | Diferencia Lab con el suelo |
| `obstacle.vertical_step/drift_threshold` | 10 / 25 | Detección de columnas tapadas por un objeto vertical (0 = desactivada) |
| `obstacle.floor_lab` | auto | Color del suelo fijo `[L, a, b]`, si hace falta |
| `obstacle.max_distance` | 0.8 m | Zona de búsqueda en el suelo |
| `obstacle.require_vertical` | `true` | Solo obstáculos que suben por encima del horizonte (nunca marcas del suelo) |
| `obstacle.tube_radius` | 0.05 m | **Estimado**. Solo si un borde del tubo sale de la imagen |

## Pruebas

### Unitarias

`test/test_detectors.cpp`, sin ROS. Un pequeño trazador de rayos dibuja el suelo, una escalera girada un ángulo
conocido y un tubo. Comprueba que los ángulos recuperados coinciden: escalera ±1.5° y obstáculo ±2°, con la cámara
por encima y por debajo del borde del peldaño, y casos sin nada a la vista.

```bash
colcon test --packages-select stair_climber_vision && colcon test-result --verbose
```

### Gazebo, solo la cámara

`test/sim/`: un mundo con la cámara fija a la altura y la inclinación del robot gateando, la escalera del Lab III
(contrahuella 179 mm, huella 298 mm) y un tubo de Ø 10 cm. Para probar la robustez se puede elegir:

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

Todas las pruebas son del 2026-12-15, a 320 × 240 y en Gazebo Harmonic, salvo las unitarias. Error = medido − real.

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

Robot con los casters a 20 cm de la contrahuella y tubo de Ø 10 cm en medio.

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

En Gazebo, con **los mismos ángulos de articulación**, el robot reposa en dos posturas distintas, según cómo
haya acabado el último movimiento:

- **morro 12.5° hacia abajo** (casters en el suelo);
- **morro 11.3° hacia arriba** (casters en el aire). Ocurre tras girar y a veces al aparecer.

Mientras gatea, la inclinación pasa por todo ese rango.

- No hay IMU, y la postura no se puede deducir de TF ni de `joint_states`, así que el nodo usa un valor fijo
  (`base.pitch`).
- Con el valor de la otra postura, el error en la escalera llega a 20-40°.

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
- **Tubo:** tamaño y color sin confirmar (en la simulación, Ø 10 cm × 50 cm, naranja). Si se sabe el color, mejor
  el método `color`.
- **Intrínsecos:** son los nominales del datasheet; falta calibrar la cámara montada.
- **Imágenes reales:** falta ajustarlo con imágenes reales de la escalera del Lab III (rosbag), como pide la tarea.
