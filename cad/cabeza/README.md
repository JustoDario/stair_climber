# Calleja head CAD

The robot's head, lid and camera cover, designed by Andrés (Rosi) in FreeCAD 1.1 (task 2 of the work split). This is
the **latest version, the one that was printed** (15 Dec 2026): head lengthened 5.09 mm for the DS3225, openings for
the camera, the HC-SR04, the LEDs, the switch and the battery.

The legs and the motor couplings are in [`../piernas/`](../piernas/README.md).

| Folder / file | What it is |
|---|---|
| [`planos/head_drawings.pdf`](planos/head_drawings.pdf) | Technical sheet of each part: top, front, side and isometric views with the overall dimensions, and a hole table (diameter, position and depth). Spanish version in [`planos/spanish/`](planos/spanish/planos_cabeza.pdf) |
| `stl/` | **To print.** In mm, already placed with the print face down (Z up) |
| `step/` | The parts as STEP (to open them in any CAD tool) |
| `fuente/calleja_cabeza_tapa.FCStd` | Original FreeCAD file (head + lid) |
| `generar_planos.py` | Regenerates `stl/` and `planos/` from `step/` (see below) |

## Parts

| Part | Bounding box (mm, as printed) | Volume | Purpose |
|---|---|---|---|
| `Cabeza` (head) | 139.1 × 139.0 × 54.0 | 111.9 cm³ | Electronics box (battery, Raspberry Pi, PCA9685, UBEC, converter). Front face with the 2 ball casters, the camera and the HC-SR04; ear with the leg shaft bearing; switch housing |
| `Tapa` (lid) | 115.1 × 139.0 × 9.0 | 34.6 cm³ | Closes the head from above and holds the other side of the hip servos |
| `CubiertaCamara` (camera cover) | 7.3 × 24.3 × 29.3 (approx.) | 1.3 cm³ | Covers the front of the camera v1.3 board |

## Printing

Settings used to print the real head (those for every part: [`../README.md`](../README.md#print-settings)):

| Setting | Value |
|---|---|
| Printer | Bambu Lab H2D (from the RoboTech student association) |
| Material | PLA Aero |
| Nozzle / layer height | 0.4 mm / Bambu Studio default |
| Walls / infill | Default walls; 35 % infill, gyroid pattern |
| Supports | Tree |
| Grams | Head + lid ≈ 190 g (Justo's figure). Print time: not recorded |

Orientation: as the STL files come. The head is printed with its floor on the bed (its bottom edges have no fillet to
avoid overhangs) and the lid flat, with the servo blocks facing up.

Before assembly: the **2 bearings** of the leg shafts (Ø 11 mm outer, Ø 5 mm inner, 5 mm wide; Justo's figure) are
press-fitted into their housing (Ø 12 × 5 mm in the CAD; with Ø 11 the part cracked when pressing it in).

## Screws

Chosen from the size of each hole (table in the drawings PDF). All screws are M3, except the camera ones: the ≈ 4 mm
blind holes take an **M3 heat-set insert** (pressed in with the soldering iron before assembly). Length: the longest
standard one that does not exceed the thickness of the clamped part + hole depth − 0.5 mm (Justo, 2026-12-19;
replaces the previous list with ST4.2 self-tapping screws).

| Where | Holes | Screw | Qty. |
|---|---|---|---|
| Hip servos (DS3225) to the head and the lid | Ø 3.9 blind, 6 mm: 4 in the head and 4 in the lid | M3 insert + M3 × 6 (servo ear 2 mm + hole 6 mm) | 8 |
| Lid to the head (corner columns) | Ø 4 through in the lid (3 mm) + Ø 4 blind, 7 mm, in the column | M3 insert + M3 × 8 (lid 3 mm + hole 7 mm) | 4 |
| Ball casters, at the ends of the front face | Ø 3 through with a Ø 6.5 countersink on the inside: 2 per ball | M3 × 8 socket head (DIN 912) + M3 nut | 4 |
| Camera v1.3, at the top centre of the front face: cover + board to the head | Ø 2.2 through in the cover (7.3 mm) + Ø 1.8 blind, 6.5 mm, in the head | M2 × 12 self-tapping | 4 |
| HC-SR04, at the bottom centre of the front face | 4 slots of 2.2 mm for M2 with a nut | **Not used:** the sensor is glued with silicone (otherwise: M2 × 8 + M2 nut) | 0 |

Total: 12 M3 inserts, 8 M3 × 6, 4 M3 × 8 with insert, 4 M3 × 8 with nut and 4 M2 × 12.

Other openings: 3 × Ø 5.1 for the 5 mm **LEDs**, the one for the **switch** (round KCD1), the one for the HC-SR04 pins
and the one for the battery cable. There are also 4 Ø 3 holes, 3 mm deep, on the front face, between the balls and the
centre (see the PDF table), with no screw assigned.

## Regenerate the STL files and the drawings

If a STEP file changes, from the repo root and with FreeCAD 1.1 (AppImage):

```bash
./FreeCAD_1.1.4-Linux-x86_64-py311.AppImage freecadcmd cad/cabeza/generar_planos.py
```

The drawings carry the overall dimensions and the hole table, computed from the STEP. They are not complete
manufacturing drawings: for any other dimension, open the STEP or the FCStd.
