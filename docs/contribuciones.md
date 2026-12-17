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
| 2026-12-17 | Andrés (Rosi) | CAD de la cabeza, la tapa y la cubierta de la cámara (FreeCAD 1.1): STEP, STL listos para imprimir, planos con cotas y tabla de agujeros (`cad/cabeza/`, generados con `generar_planos.py`) y tornillería. Lista de componentes del robot (`docs/bom.md`), a partir del esquema de conexiones y del estudio de la electrónica de la tarea 1 | — |
| 2026-12-17 | Justo Valverde | STL de las piernas impresas (`cad/piernas/`: fémures, tibia, bar linkage y conexión de los motores), ajustes de impresión de todas las piezas (`cad/README.md`) y datos de la BOM: dónde se compró cada componente, rodamientos, varillas de fibra de carbono, materiales y masas impresas | #18 |
