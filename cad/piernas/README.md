# Calleja leg CAD

STL files used to print the legs of the real robot (Justo's design). These are the parts mounted on the robot on
2026-12-17. Print settings: [`../README.md`](../README.md#print-settings).

| File (`stl/`) | Bounding box (mm) | Volume | Part | Qty. |
|---|---|---|---|---|
| `left_femur1.stl` | 131.8 × 87.1 × 5.0 | 14.3 cm³ | Left femur, part 1 | 1 |
| `left_femur2.stl` | 131.8 × 87.1 × 17.9 | 25.1 cm³ | Left femur, part 2 | 1 |
| `right_femur1.stl` | 131.8 × 87.1 × 5.0 | 14.3 cm³ | Right femur, part 1 | 1 |
| `right_femur2.stl` | 131.8 × 87.1 × 17.9 | 25.1 cm³ | Right femur, part 2 | 1 |
| `tibia.stl` | 27.9 × 179.2 × 14.0 | 17.8 cm³ | Tibia | 2 (one per leg) |
| `conexion_motores.stl` | 63.0 × 27.0 × 31.0 | 13.5 cm³ | Motor coupling | — |
| `barlinkage_principal.stl` | 77.1 × 48.2 × 4.0 | 1.0 cm³ | Tibia bar linkage, main bar | — |
| `barlinkage_calcetin.stl` | 44.1 × 28.7 × 4.0 | 0.5 cm³ | Tibia bar linkage, bar on the sock side | — |

Bounding boxes and volumes measured on the STL files (mm; volume of the closed mesh, infill not counted).

- **Material:** PA6-GF (glass-fibre nylon). The bar linkages carry **carbon-fibre rods** inside: 2 rods of ≈ 97 mm.
- **Tibia bearings:** 4 (2 per leg), Ø 10 mm outer, Ø 3 mm inner, 3 mm wide.
- **Mass:** both complete legs, ≈ 150 g in total (Justo's figure).
- The simulation model uses the meshes in `stair_climber_description/meshes/` (femurs, long tibia and TPU sock), not
  these print files.
