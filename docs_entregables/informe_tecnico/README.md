# Calleja technical report

[`technical_report.pdf`](technical_report.pdf): cover + 10 pages, in an engineering-blueprint style (`plano.sty`). The
links inside the PDF (component names on the mechanical-design cover and packages in the software diagram) jump to the
sheet of each part. Spanish version: [`spanish/informe.pdf`](spanish/informe.pdf).

| File | What it is |
|---|---|
| `technical_report.tex` | Cover, mechanical-design cover and head sheet |
| `sections/` | Introduction, leg, electrical assembly, software and tests (one part per file) |
| `spanish/informe.tex`, `spanish/secciones/` | The same report in Spanish |
| `plano.sty` | Style: grid background, title block, headings, `\recorte` (taped photo) and `anotado` (drawing with holes). The title-block texts are `\cajetinrobot`, `\cajetinasignatura` and `\cajetinhoja` (Spanish by default, redefined in the English report) |
| `figuras/render/` | Realistic renders (Blender Cycles) of the URDF meshes and of the STLs in `cad/` |
| `figuras/esquema/` | Line drawings: white Freestyle strokes on a transparent background |
| `figuras/fotos/`, `fase_inicial/`, `sim/`, `electrico/`, `software/` | Robot photos, initial-phase sketches, frames from the videos in `docs/videos`, figures from `docs/cableado` and GUI screenshots |
| `herramientas/` | Scripts to regenerate the figures (see below) |

## Build

```bash
pdflatex technical_report.tex && pdflatex technical_report.tex          # twice, for the links
cd spanish && pdflatex informe.tex && pdflatex informe.tex             # Spanish version (uses ../plano.sty and ../figuras)
```

## Regenerating the figures

It needs Blender 4.2 and, for the mesh analysis, `trimesh`, `pycollada`, `scipy` and `shapely` in a venv.

```bash
# 1. URDF and pose (world matrices of each mesh; bar linkages placed as a parallelogram)
xacro stair_climber_description/robots/stair_climber.urdf.xacro hardware:=gazebo > calleja.urdf
python3 herramientas/fk.py calleja.urdf <meshes_dir> pose.json
# 2. Realistic render (transparent background) and line drawing
blender -b --factory-startup -P herramientas/render.py -- pose.json $PWD/robot.png real iso
blender -b --factory-startup -P herramientas/render.py -- pose.json $PWD/robot_esq.png esquema iso
bash herramientas/estudio.sh robot.png robot.jpg   # grey studio background
# 3. Holes of an STL (diameter, depth, through or blind) for the screw tables
python3 herramientas/agujeros.py cad/piernas/stl/left_femur2.stl
```

Next to each image, `render.py` writes `<image>_anclas.json` with the position of each part and hole in the image
(fractions, origin at the bottom left): those are the coordinates of the arrows and labels in the `.tex`.

## Screws

All screws are M3, except the camera ones (M2 × 12, self-tapping). The ≈ 4-4.5 mm holes take an M3 heat-set insert.
Length: the longest standard one not exceeding the thickness of the part it holds + hole depth − 0.5 mm. Still to be
confirmed: hole `I` of the femur and the horn thickness (motor coupler).
