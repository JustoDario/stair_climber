# Informe técnico de Calleja

`informe.pdf`: portada + 10 páginas, con estilo de plano de ingeniería (`plano.sty`). Lo enlazado en el PDF (nombres
de la portada del diseño mecánico y paquetes del diagrama del software) lleva a la ficha de cada parte.

| Archivo | Qué es |
|---|---|
| `informe.tex` | Portada, portada del diseño mecánico y ficha de la cabeza |
| `secciones/` | Introducción, pierna, montaje eléctrico, software y pruebas (una parte por fichero) |
| `plano.sty` | Estilo: fondo con cuadrícula, cajetín, títulos, `\recorte` (foto con celo) y `anotado` (esquema con agujeros) |
| `figuras/render/` | Renders realistas (Blender Cycles) de las mallas del URDF y de los STL de `cad/` |
| `figuras/esquema/` | Esquemáticos: trazo blanco con Freestyle sobre fondo transparente |
| `figuras/fotos/`, `fase_inicial/`, `sim/`, `electrico/`, `software/` | Fotos del robot, bocetos de la fase inicial, fotogramas de los vídeos de `docs/videos`, figuras de `docs/cableado` y capturas de las GUIs |
| `herramientas/` | Scripts para regenerar las figuras (ver abajo) |

## Compilar

```bash
pdflatex informe.tex && pdflatex informe.tex   # dos veces, por los enlaces
```

## Regenerar las figuras

Necesita Blender 4.2 y, para el análisis de mallas, `trimesh`, `pycollada`, `scipy` y `shapely` en un venv.

```bash
# 1. URDF y postura (matrices mundo de cada malla; bar linkage colocados como paralelogramo)
xacro stair_climber_description/robots/stair_climber.urdf.xacro hardware:=gazebo > calleja.urdf
python3 herramientas/fk.py calleja.urdf <meshes_dir> pose.json
# 2. Render realista (fondo transparente) y esquemático
blender -b --factory-startup -P herramientas/render.py -- pose.json $PWD/robot.png real iso
blender -b --factory-startup -P herramientas/render.py -- pose.json $PWD/robot_esq.png esquema iso
bash herramientas/estudio.sh robot.png robot.jpg   # fondo gris de estudio
# 3. Agujeros de un STL (diámetro, profundidad, pasante o ciego) para las tablas de tornillería
python3 herramientas/agujeros.py cad/piernas/stl/left_femur2.stl
```

`render.py` escribe junto a cada imagen `<imagen>_anclas.json` con la posición de cada pieza y agujero en la imagen
(fracciones, origen abajo a la izquierda): son las coordenadas de las flechas y de las etiquetas del `.tex`.

## Tornillería

Todos los tornillos son M3, salvo los de la cámara (M2 × 12, rosca chapa). En los agujeros de ≈ 4-4.5 mm va un
inserto térmico M3. Largo: el mayor estándar que no pasa de grosor de la pieza que sujeta + profundidad del agujero
− 0.5 mm. Pendiente de confirmar: el agujero `I` del fémur y el grosor del horn (conexión de los motores).
