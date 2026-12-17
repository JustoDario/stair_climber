# CAD de las piernas de Calleja

STL con los que se imprimieron las piernas del robot real (diseño de Justo). Son las piezas montadas en el robot el
2026-12-17. Ajustes de impresión: [`../README.md`](../README.md#ajustes-de-impresión).

| Fichero (`stl/`) | Caja (mm) | Volumen | Pieza | Cant. |
|---|---|---|---|---|
| `left_femur1.stl` | 131.8 × 87.1 × 5.0 | 14.3 cm³ | Fémur izquierdo, parte 1 | 1 |
| `left_femur2.stl` | 131.8 × 87.1 × 17.9 | 25.1 cm³ | Fémur izquierdo, parte 2 | 1 |
| `right_femur1.stl` | 131.8 × 87.1 × 5.0 | 14.3 cm³ | Fémur derecho, parte 1 | 1 |
| `right_femur2.stl` | 131.8 × 87.1 × 17.9 | 25.1 cm³ | Fémur derecho, parte 2 | 1 |
| `tibia.stl` | 27.9 × 179.2 × 14.0 | 17.8 cm³ | Tibia | 2 (una por pierna, por confirmar) |
| `conexion_motores.stl` | 63.0 × 27.0 × 31.0 | 13.5 cm³ | Conexión de los motores | por confirmar |
| `barlinkage_principal.stl` | 77.1 × 48.2 × 4.0 | 1.0 cm³ | Bar linkage de la tibia, barra principal | por confirmar |
| `barlinkage_calcetin.stl` | 44.1 × 28.7 × 4.0 | 0.5 cm³ | Bar linkage de la tibia, barra del lado del calcetín | por confirmar |

Cajas y volúmenes medidos sobre los STL (mm; volumen de la malla cerrada, sin contar el relleno).

- **Material:** PA6-GF (nailon con fibra de vidrio). Los bar linkage llevan dentro **varillas de fibra de carbono**:
  2 varillas de ≈ 97 mm.
- **Rodamientos de la tibia:** 4 (2 por pierna), de Ø 10 mm exterior, Ø 3 mm interior y 3 mm de ancho.
- **Masa:** las dos piernas enteras, ≈ 150 g en total (dato de Justo).
- El modelo de la simulación usa las mallas de `stair_climber_description/meshes/` (fémures, tibia larga y calcetín de
  TPU), que no son estos ficheros de impresión.
