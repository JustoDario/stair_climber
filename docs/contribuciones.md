# Registro de contribuciones

Base para el informe de autoevaluación (la rúbrica exige ≥250 caracteres de justificación por
miembro; si falta, todo el grupo tiene un 1 en ese apartado). Cada integrante añade sus filas en
el mismo PR en el que hace el trabajo.

| Fecha | Integrante | Tarea | PR / commit |
|-------|------------|-------|-------------|
| — | Justo Valverde | CAD del robot y export a URDF con Phobos (`stair_climber_description`) | d8ba36c |
| — | Juansnm | Simulación inicial en PyBullet con escalera de 6 peldaños (`simulacion/`) | bd74fdb |
| 2026-12-03 | Justo Valverde | Reglas del proyecto, CI y plantilla de PR | — |
| 2026-12-03 | Justo Valverde | Concepto de locomoción (gateo) y subida validado; documento de contexto (`docs/contexto/`) y `CLAUDE.md` | — |
| 2026-12-04 | Justo Valverde | Paquetes ROS 2 `stair_climber_description` y `stair_climber_bringup` (xacro, ros2_control, Gazebo con escalera); PDF de contexto v1.1 con la geometría del CAD | — |
| 2026-12-06 | Justo Valverde | Límites articulares y cero de tibias y fémures en el modelo; servo de cadera fijo a la cabeza; nueva postura de gateo en simulación | — |
| 2026-12-07 | Justo Valverde | Convención de ángulos de servo en los 6 joints ([0, π], derecha = π − izquierda); nuevo rango del fémur (puede apuntar hacia abajo); postura de gateo renumerada | — |
| 2026-12-07 | Justo Valverde | Gateo (F0) en simulación con el framework `legged_servo_robot_control` (`thirdparty.repos`): paquete `stair_climber_locomotion` con la IK de la pierna, el gait (las dos piernas a la vez) y un emote de prueba; `simulation.launch.py` lanza el gateo; CI importa el framework | — |
| 2026-12-07 | Justo Valverde | Mundo de Gazebo con la escalera medida del Lab III (11 peldaños, contrahuella 179/178 mm, huella 298.2 mm con chaflán, ancho 1.95 m); gateo recto en simulación con trim por pierna y arcos; teleop con el teclado; PDF de contexto v1.3 con la contrahuella medida | — |
| 2026-12-15 | Erik Aymat | Paquete `stair_climber_vision` (nodo C++ con OpenCV): publica el ángulo del robot respecto a la escalera (`/vision/stairs/angle`) y el rumbo del tubo (`/vision/obstacle/angle`) a partir de `/camera/image_raw`; medida en Gazebo de las dos posturas de reposo del robot (morro abajo / morro arriba) y de su efecto en los ángulos | #4 |
| 2026-12-16 | Erik Aymat | Visión, arreglos de la revisión en Gazebo: un solo nodo mide cada imagen con las dos posturas (`/vision/nose_up/*`), postura cambiable en marcha, topic de calidad `/vision/stairs/quality`, descarte de la base de la contrahuella como falso tubo y −32 % de CPU frente a dos nodos | #5 |
| 2026-12-16 | Erik Aymat | Visión: método `vertical_edges` para detectar el tubo por su forma (sus lados son aristas verticales en 3D) y rango de color de fondo para el método `color`, con el tubo de PVC gris de Ø 11 cm | #6 |
| 2026-12-16 | Erik Aymat | Simulación y manager con los datos del equipo: tubo de PVC gris de Ø 11 cm y escalera y suelo beige en Gazebo; radio del obstáculo en `stairclimber_simple` y `stairclimber_vision` | #7 |
| 2026-12-16 | Erik Aymat | Cámara del robot real en la Pi: imagen girada 180° en el sensor (`camera_orientation`) y libcamera 0.8.0 compilada en la Pi, porque la de apt no publica imágenes (módulo IPA con firma no válida) | #8 |
| 2026-12-16 | Erik Aymat | Calibración de la cámara real (45 imágenes, RMS 0.17 px, distorsión `plumb_bob`) y postura de reposo del robot real para la visión (`real_robot:=true`), con el proceso documentado paso a paso | #11 (en revisión) |
| 2026-12-17 | Erik Aymat | Torneo de controllers: `controllers/erik/subida_rapida` (candidato de subida: aproximación con el HC-SR04, emote `climb_178` re-temporizado con un generador, giro corrector entre peldaños y vigilante de la aproximación; **100/100** en la batería oficial con el modelo congelado `b939848`, 54.8 s por peldaño, frente a 39.3 de la referencia) y `controllers/erik/autonomia_lateral` (candidato de autonomía: rodea el tubo desplazándose de lado con `side_left`/`side_right`, llega a la contrahuella en 43-51 s sin tocar el tubo y sube los 3 peldaños; **100/100**). Ensayos, también los fallidos, en sus README | #17 |
| 2026-12-17 | Andrés (Rosi) | CAD de la cabeza, la tapa y la cubierta de la cámara (FreeCAD 1.1): STEP, STL listos para imprimir, planos con cotas y tabla de agujeros (`cad/cabeza/`, generados con `generar_planos.py`) y tornillería. Lista de componentes del robot (`docs/bom.md`), a partir del esquema de conexiones y del estudio de la electrónica de la tarea 1 | — |
| 2026-12-17 | Justo Valverde | STL de las piernas impresas (`cad/piernas/`: fémures, tibia, bar linkage y conexión de los motores), ajustes de impresión de todas las piezas (`cad/README.md`) y datos de la BOM: dónde se compró cada componente, rodamientos, varillas de fibra de carbono, materiales y masas impresas | #18 |
