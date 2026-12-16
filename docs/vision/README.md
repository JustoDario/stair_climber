# Revisión de `stair_climber_vision`

[`informe_stair_climber_vision.pdf`](informe_stair_climber_vision.pdf) (2026-12-16): lo observado en Gazebo al usar el
nodo de visión desde `stairclimber_vision` y las mejoras propuestas, sin ajustar nada a la simulación:

1. los ángulos dependen del pitch configurado y el robot reposa en dos posturas;
2. coste de CPU para la Pi 3B;
3. falso obstáculo en la base de la contrahuella;
4. la sombra desplaza el rumbo del tubo;
5. distancia mínima a la contrahuella;
6. validación con la cámara real (calibración, enfoque y rosbag).

Las capturas de `img/` son de Gazebo (`p*_raw.png`: imagen cruda de la cámara; el resto, `/vision/debug_image`).
Regenerar el PDF (calcula la figura 2 a partir de las imágenes crudas):

```bash
python3 docs/vision/generar_informe_vision.py   # necesita matplotlib, numpy y opencv
```
