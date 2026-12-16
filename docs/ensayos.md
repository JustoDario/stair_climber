# Registro de ensayos

Ensayos de simulación y del robot real, incluidos los fallidos (regla 3.5 de `CONTRIBUTING.md`). El detalle de
cada uno (tablas de resultados, parámetros y explicación) está en el README que se enlaza.

## Simulación (Gazebo Harmonic, sin GUI)

Condiciones comunes, salvo que se indique otra cosa:
- hasta el 2026-12-09, `servo_effort:=5.0` (sin saturación de par); desde el 2026-12-13, cabeza nueva y
  `servo_effort:=2.40` (DS3225 a 5 V);
- `front_ballast_kg:=0.1`;
- fricción del suelo y de la escalera μ = 1;
- escalera de prueba `test_stairs_150` (3 × 150 mm, y = 2 m).

| Fecha | Ensayo | Resultado | Detalle |
|---|---|---|---|
| 2026-12-07 | Subida F2 con casters (9 intentos) | Falla: la cabeza pivota morro abajo | `CLAUDE.md` |
| 2026-12-07 | Subida sin casters, con 0 / 50 / 100 g de lastre | Solo sube con 100 g; con 0 y 50 g cae hacia atrás | [locomotion](../stair_climber_locomotion/README.md#subida-emote-climb_150-estimado-calibrado-en-simulación-el-2026-12-08) |
| 2026-12-08 | Gateo con zancada larga y con zancada corta delante del centro de masas | Larga: +50° de giro en 12 s. Corta: +161 mm/16 s con 1.1° | [locomotion](../stair_climber_locomotion/README.md#gait-de-gateo-estimado-ajustado-en-simulación-el-2026-12-08) |
| 2026-12-08 | Alineación contra la contrahuella desde 0°, +10°, −15° y +28° | Yaw final 0.6-0.8° | locomotion |
| 2026-12-08 | `climb_150` × 3 con la cabeza sin tapa (fondo abierto) | Sube los 3 peldaños (2 de 2) | locomotion |
| 2026-12-08 | `climb_150` × 3 con tapa inferior, empuje a z = −190 | Falla en el peldaño 1 (5 de 5; también con 7 y 40 g de tapa, malla fina y `box`) | locomotion |
| 2026-12-08 | `climb_150` × 3 con tapa, empuje a z = −196 / −200 | Sube los 3 peldaños (4 de 4, arrancando a +10° y 0°) | locomotion |
| 2026-12-08 | Retroceder y girar con la nueva postura de reposo | Retroceder: −449 mm/30 s, < 1°. Girar: 4-4.5°/s | [locomotion](../stair_climber_locomotion/README.md#retroceder-y-girar-sobre-sí-mismo-2026-12-08-con-la-tapa-inferior-de-la-cabeza) |
| 2026-12-08 | Avanzar en arco (vx = 0.05, wz = ±0.15) | Gira ≈ 3 veces menos de lo pedido | locomotion |
| 2026-12-08 | Cubo de 25 cm (FK sobre las mallas) | De pie recto no cabe (280 mm de ancho). En diagonal sí. Reposo/marcha: 370 mm | [envolvente](envolvente/README.md) |
| 2026-12-09 | Tibia larga + calcetín normal: `climb_150` antiguo en la escalera de 179 mm | No arranca (puntos fuera del alcance de la IK nueva) | [locomotion](../stair_climber_locomotion/README.md#subida-emotes-climb_178-y-climb_150-estimado-calibrado-en-simulación-el-2026-12-09-tibia-larga) |
| 2026-12-09 | Tibia larga: elevación con los pies en x = −8 / −14 / −18, escalera de 179 mm | −8 vuelca hacia atrás; −14 y −18 suben el peldaño | locomotion |
| 2026-12-09 | Tibia larga: `climb_178` × 3 en la escalera del Lab III (0° y +10°; y la grabación del vídeo) | Sube los 3 peldaños (3 de 3), yaw final ≈ 17° | locomotion |
| 2026-12-09 | Tibia larga: `climb_150` × 1 en la escalera de prueba | Sube | locomotion |
| 2026-12-09 | Showcase (avanzar, retroceder, giros, `lift_feet`, `climb_178` × 3) | Todo correcto; sube los 3 peldaños | [vídeos](videos/README.md) |
| 2026-12-09 | Tibia larga: avanzar, retroceder, girar y arco con el teleop | +138 mm/16 s (1.9°), −416 mm/28 s (0.9°), ≈ 3.8°/s | locomotion |
| 2026-12-13 | Cabeza nueva + DS3225 (2.40 N·m): avanzar, retroceder y girar con el teleop | +184 mm/20 s (0.7°), −222 mm/18 s (0°), ≈ 3.8°/s | [locomotion](../stair_climber_locomotion/README.md#con-la-cabeza-nueva-y-los-servos-ds3225-2026-12-13) |
| 2026-12-13 | Cabeza nueva: `climb_178` de la tibia larga (elevación con x = −18) y con x = −35 | Cae hacia atrás (los casters ruedan por la contrahuella y no sujetan) | locomotion |
| 2026-12-13 | Elevación con x = −50, avance anterior: 1 peldaño / × 3 a 0° / × 3 a −10° | Sube / sube los 3 / vuelca al re-apoyar en el peldaño 1 | locomotion |
| 2026-12-13 | `climb_178` final (x = −50, avance −90/−115) × 3 a 0° (×3: prueba y 2 grabaciones), −10° y +5° (showcase) | Sube los 3 peldaños en 5 de 5; 122 s por peldaño | locomotion |
| 2026-12-13 | `climb_178` arrancando a +10° (6 pruebas, distintas variantes) | Se cuadra en 1 de 6; en las demás se desliza a lo largo de la contrahuella y cae | locomotion |
| 2026-12-13 | `climb_150`: empuje al máximo y 20 / 28 / 34 mm por encima | Al máximo y a 20 mm cae; a 28 y 34 mm sube; 28 mm × 3: sube los 3 | locomotion |
| 2026-12-13 | HC-SR04 simulado (`hc_sr04_sim`) frente a la contrahuella a 3 distancias, con suelo libre (parado y gateando) y con el robot 21° morro abajo | Contrahuella: 0.168 / 0.267 / 0.368 m (±2 mm, 15.3 Hz). Suelo: `+inf` siempre | [sim_sensors](../stair_climber_sim_sensors/README.md) |
| 2026-12-13 | Calibración del gateo para la autonomía: girar ±0.5 rad/s durante 5 / 10 / 20 s y avanzar durante 5 / 10 / 20 s, midiendo 4 s después de parar | Giro ≈ 5.0°/s en los dos sentidos (22 / 44 / 101°); avance ≈ 10.5 mm/s (53 / 123 / 217 mm), incluido lo que sigue moviéndose al parar | [manager](../stair_climber_manager/README.md) |
| 2026-12-13 | `stairclimber_simple`, tubo de Ø 10 cm × 50 cm a x = 0.40, girar 90° sin retroceder | La pierna izquierda golpea el tubo y el robot pivota sobre él | [manager](../stair_climber_manager/README.md) |
| 2026-12-13 | `stairclimber_simple` buscando el tubo al girar desde el frente (giro estimado a 3.8°/s) | Gira de más, toma la escalera de prueba (2.2 m) por el tubo y el barrido elige el tubo como contrahuella: lanza la subida contra el tubo | [manager](../stair_climber_manager/README.md) |
| 2026-12-13 | `stairclimber_simple` por tramos, sin corregir el rumbo con la contrahuella | Rodea el tubo (3 desplazamientos laterales) y llega girado ≈ 20°; sube 2 peldaños (no se esperó al tercero) | [manager](../stair_climber_manager/README.md) |
| 2026-12-13 | `stairclimber_simple` actual (tramos + barrido contra la contrahuella), 3 ensayos: tubo fijo, tubo dinámico de 0.5 kg y grabación del vídeo | Rodea el tubo sin tocarlo (el dinámico no se mueve; holgura mínima base-tubo 0.18 m) y sube los 3 peldaños en 3 de 3. ≈ 4.5 min rodeando el tubo, ≈ 2 min por peldaño | [manager](../stair_climber_manager/README.md) |
| 2026-12-13 | Cubo de 25 cm con la cabeza nueva | Plegado cabe (242 × 214 × 125 mm); de pie 168 × 280 × 277 mm, no cabe | [envolvente](envolvente/README.md) |

| 2026-12-14 | Calibración de servos (`servo_calibration.launch.py dry_run:=true`) en un PC, con una pantalla virtual: cadera izquierda normal (+3.5°), fémur izquierdo invertido (+2°), resto saltados, guardar | Comandos correctos en el hardware interface (cadera 0.148-2.065 rad, fémur invertido 3.019-0.052 rad), PARAR congela la posición, YAML escrito con los valores correctos y copia `.bak`. Antes de corregir `lsrc_hardware`, `/joint_states` se quedaba en el valor inicial | [bringup](../stair_climber_bringup/README.md#calibración-de-los-servos-robot-real) |
| 2026-12-14 | `robot.launch.py dry_run:=true sensors:=false` + `/cmd_vel` hacia delante | Controladores activos y el gateo mueve las articulaciones (fémur izq. 0.89-1.13 rad); sin errores | [bringup](../stair_climber_bringup/README.md) |
| 2026-12-15 | Visión (`stair_vision_node`), escenario de la prueba: casters a 20 cm de la contrahuella y tubo de Ø 10 cm en medio, de frente, girado y con el tubo desplazado | Rumbo del tubo con error ≤ 3.7°. De frente la escalera no se ve (la tapa el tubo) | [vision](../stair_climber_vision/README.md#resultados) |
| 2026-12-15 | Visión: robot parado, desplazado 20 cm tras esquivar y girado −40° a +40°, y ciclo girar-parar-medir (14 pasos) | Ángulo de la escalera con error ≤ 2.3° (≤ 1.4° en el ciclo). Gateando: 14-17° de error medio | [vision](../stair_climber_vision/README.md#resultados) |
| 2026-12-15 | Visión: 75 combinaciones de suelo, escalera e iluminación (solo la cámara) | Escalera 60/75, obstáculo 65/75. Falla con suelo de madera del color del tubo y con la escalera a ≥ 45 cm | [vision](../stair_climber_vision/README.md#robustez-a-texturas-e-iluminación-solo-la-cámara) |
| 2026-12-15 | Postura de reposo del robot (mismos ángulos de articulación) tras avanzar, retroceder y girar | Dos posturas: morro 12.5° abajo (tras avanzar o retroceder) u 11.3° arriba (tras girar; a veces al aparecer) | [vision](../stair_climber_vision/README.md#postura-del-robot-importante) |
| 2026-12-16 | Visión tras la revisión de Justo, con imágenes sintéticas (sin Gazebo): contrahuella vista de frente sin detectar la escalera (4 vistas), tubo de 25 a 55 cm, dos posturas en una pasada, tiempo por imagen (i7-14700K, 320 × 240) | La contrahuella ya no es un obstáculo (antes, falso obstáculo a −32°…+9° en las 4); el tubo se sigue detectando (error ≤ 2°). Dos posturas: 1.79 ms por imagen frente a 1.35 ms con una y 2.70 ms con dos nodos. Sin probar en Gazebo ni en la Pi | [vision](../stair_climber_vision/README.md#dos-posturas) |
| 2026-12-16 | Visión, método nuevo `vertical_edges` (lados del tubo = aristas verticales en 3D), con imágenes sintéticas: aspecto del laboratorio (tubo de PVC gris Ø 11 cm; escalera y suelo beige claro; 7 posiciones), tubo gris en suelo gris, suelo del color del tubo, sombra dura, contrahuella sin escalera detectada, escalera del color del suelo | `vertical_edges`: rumbo en 7 de 7 con error ≤ 0.3°; sin falsos obstáculos en la contrahuella; la sombra no le afecta. `floor_contrast`: 5 de 7 (no ve el tubo a 16 cm). Escalera del color del suelo: se detecta con la contrahuella un 10 % más oscura (sombreado **estimado**); con menos contraste hay que bajar `stairs.canny_high`. 0.45-1.24 ms por imagen frente a 1.55 ms. Sin probar en Gazebo ni con imágenes reales | [vision](../stair_climber_vision/README.md#obstáculo-vertical_edges) |
| 2026-12-16 | Visión, método `color` con rango HSV del fondo (`obstacle.hsv_background`) y `floor_contrast` con el color del suelo dado, en el aspecto del laboratorio (tubo gris, escalera y suelo beige, 7 posiciones, rangos **estimados**) y con la sombra dura del tubo | `color` con el beige como fondo: 7 de 7, error ≤ 1.7°, también con la sombra. `floor_contrast` con `floor_lab`: 7 de 7 (5 de 7 midiendo el suelo en la imagen; no ve el tubo con la sombra). Rangos por medir con imágenes reales | [vision](../stair_climber_vision/README.md#obstáculo-color) |

| 2026-12-14 | Calibración en modo separado (`gui:=false` + `robot:=false`, dos launch en el mismo PC, `dry_run`) y GUI sin `DISPLAY` | La GUI pasa de SIN CONEXIÓN a Conectado al arrancar el robot y el barrido llega al hardware (cadera 1.571 → 2.003 rad); sin pantalla sale con el mensaje de ayuda. Falta probar `ssh -X` con la Raspberry real | [bringup](../stair_climber_bringup/README.md#calibración-de-los-servos-robot-real) |

| 2026-12-15 | Calibración por Arduino Mega (`servo_calibration_arduino.launch.py`) contra una Arduino simulada en un pseudo-terminal; sketch compilado para la Mega 2560 | Pulsos correctos por serie (90° = 1500 µs; barrido de la cadera 1500-1775 µs), nada antes del `READY`, la desconexión se detecta. Falta probarlo con la Mega y la PCA9685 reales | [bringup](../stair_climber_bringup/README.md#calibración-de-los-servos-robot-real) |

| 2026-12-16 | Visión con el robot colocado (`set_pose`) a 20-30 cm de la contrahuella, girado −20° a +20°: gatear 1.5-5 s adelante o atrás, parar y mediana de 1.5 s; GT de la inclinación | Tras avanzar queda **morro arriba en 6 de 6**; tras retroceder, unas veces una postura y otras otra. Con la postura equivocada el ángulo de la escalera sale 15-50° mal. Un emote corto (pies 20 mm atrás y 25 mm abajo) la deja morro abajo en 4 de 8. Una segunda instancia de la visión configurada morro arriba acierta con < 1.5° cuando el robot está morro arriba | [manager](../stair_climber_manager/README.md#el-problema-de-la-postura-y-por-qué-hay-dos-nodos-de-visión) |
| 2026-12-16 | Visión: contrahuella vista de frente a 20-30 cm sin detectar la escalera | Falso obstáculo en la base de la contrahuella (rumbos de −7° a +17°) | [manager](../stair_climber_manager/README.md#limitaciones-y-ensayos-fallidos) |
| 2026-12-16 | `stairclimber_vision`, versiones previas (tubo centrado, 4 ensayos): giros de corrección sobre la huella y una medida del tubo tras retroceder sin filtrar | Rodea el tubo y sube el primer peldaño en 4 de 4. Holgura 0.224 m en 2 (aceptó un falso tubo). Sobre la huella del segundo peldaño, en 2 de 3 el robot se desliza hacia atrás hasta el borde y se atasca; 1 sube los 3 peldaños | [manager](../stair_climber_manager/README.md#stairclimber_vision-sonar--cámara) |
| 2026-12-16 | `stairclimber_vision` final, tubo dinámico de 0.5 kg: centrado, a +8 cm, a −8 cm y robot girado +10° | 4 de 4 rodean el tubo sin moverlo (holgura 0.305-0.351 m) y suben el primer peldaño; 120-138 s hasta mandar la subida | [manager](../stair_climber_manager/README.md#mejora-respecto-a-stairclimber_simple) |
| 2026-12-16 | `stairclimber_simple` (mismo código que el 2026-12-13), tubo dinámico: centrado, a +8 cm y robot girado +10° | Centrado: 325 s hasta la subida, sube 2 peldaños y en el tercero se desliza hacia atrás y cae al suelo. Tubo a +8 cm: el sonar ve la contrahuella, no retrocede y al girar empuja el tubo 9.4 cm (`FAILED`). Girado: 261 s, sube el primero | [manager](../stair_climber_manager/README.md#mejora-respecto-a-stairclimber_simple) |
| 2026-12-16 | `stairclimber_vision` final, ejecución completa con el tubo centrado y dinámico (3 ejecuciones grabadas) | Rodea el tubo sin moverlo (holgura 0.29-0.31 m) y manda la primera subida a los 118-126 s. Sube los 3 peldaños en 2 de 3; en la otra sube 2 y en la tercera subida cae hacia atrás hasta la primera huella, y el nodo acaba en `DONE` igualmente. Vídeo: [`calleja_autonomia_vision_x8.mp4`](videos/calleja_autonomia_vision_x8.mp4) | [manager](../stair_climber_manager/README.md#stairclimber_vision-sonar--cámara) |
| 2026-12-16 | Red de la Pi real (robot montado, servos sin conectar): Pi solo en eduroam y portátil en `Robotech_5G`, por Tailscale | `ssh root@calleja` funciona; Tailscale conecta directo por UDP (21 ms) | [red_pi](red_pi/README.md) |
| 2026-12-16 | Red de la Pi: hotspot del iPhone (2.4 GHz), portátil en `Robotech_5G` | `ssh root@calleja` funciona por Tailscale (servidor de relevo, sin conexión directa) | [red_pi](red_pi/README.md) |
| 2026-12-16 | Red de la Pi: reinicio sin cable | Vuelve sola a `Robotech` (prioridad 30) y es accesible por SSH a los 96 s, todos los servicios activos | [red_pi](red_pi/README.md) |
| 2026-12-16 | Red de la Pi: eduroam con la contraseña como hash NT (`hash:` de wpa_supplicant) | Falla: NetworkManager la manda como texto y el servidor la rechaza (2 intentos). Con la contraseña en claro, conecta | [red_pi](red_pi/README.md) |
| 2026-12-16 | Red de la Pi: red de rescate `Calleja-AP` (NetworkManager, modo AP del brcmfmac) | Falla: sin `pmf disable` no se crea; con él se crea, pero el portátil se desasocia al instante (motivo 17). Desactivada | [red_pi](red_pi/README.md) |

Sin probar todavía:
- DS3225 a 6.8 V (2.75 N·m) y sensores de la cabeza nueva en la locomoción;
- calcetín grande (`foot:=large`);
- subida con tapa a μ = 0.4 o con menos lastre.

## Robot real

Raspberry Pi 3B (`calleja`), PCA9685 en `/dev/i2c-1`, 6 DS3225 con el robot montado. Guía: [`docs/robot_real/`](robot_real/README.md).

| Fecha | Ensayo | Resultado | Detalle |
|---|---|---|---|
| 2026-12-16 | Bus I2C de la Pi con la PCA9685 conectada (`i2cdetect -y 1`) | Responde en 0x40 (y 0x70, la dirección general de la placa) | [`docs/robot_real`](robot_real/README.md) |
| 2026-12-16 | Compilación en la Pi (`MAKEFLAGS=-j1`, un paquete a la vez, 2 GB de swap) | `lsrc_interfaces` 8 min 17 s, `lsrc_hardware` 2 min 2 s, `stair_climber_description` 23 s, `stair_climber_bringup` 2 min 41 s. `lsrc_mov_control` seguía compilando tras 22 min, usando ≈ 1 GB de swap: se paró para calibrar | [`docs/robot_real`](robot_real/README.md#1-workspace-en-la-pi) |
| 2026-12-16 | `servo_calibration.launch.py` en la Pi, GUI en el portátil con `ssh -X` | Driver con 6 servos y 1 placa, `joint_state_broadcaster` y `legs_position_controller` activos, GUI conectada. Primer intento cancelado: los servos estaban enchufados en otro orden (0-2 derecha, 3-5 izquierda); se cambió `channel` en `servos.yaml` y se repitió | [`docs/robot_real`](robot_real/README.md#4-calibrar-los-servos) |
| 2026-12-16 | Calibración de los 6 servos con el robot montado | Guardada (17:36). Ningún servo invertido. Offsets: cadera izq. −0.1047 rad (−6°), fémur izq. −0.0873 (−5°), cadera der. −0.0349 (−2°); fémur der., tibias 0 | [`servos.yaml`](../stair_climber_description/config/servos.yaml) |
| 2026-12-16 | Descubrimiento ROS 2 portátil ↔ Pi (dominio 42): Pi en `Robotech` (2.4 GHz), portátil en `Robotech_5G` | Por multicast, ningún mensaje en ningún sentido (2 intentos, 60 s). Con `ROS_STATIC_PEERS` y las IP de Tailscale, llegan en los dos sentidos (ping de Tailscale directo por la LAN, 20 ms) | [`docs/robot_real`](robot_real/README.md#6-teleoperar-con-el-teclado) |
