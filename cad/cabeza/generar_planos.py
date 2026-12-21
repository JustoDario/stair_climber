"""Generate the printable STLs and the drawings PDF of Calleja's head from the STEP files in step/.

Runs with FreeCAD's Python (1.1), headless:
    <FreeCAD>.AppImage freecadcmd cad/cabeza/generar_planos.py      # from the repo root

Outputs: stl/<part>.stl (in mm, already rotated with the print face down, Z up) and planos/head_drawings.pdf
(three views with the overall dimensions of each part and the hole table). Holes are detected in the STEP:
concave cylindrical faces of Ø < 10 mm that go all the way round (90° fillets do not count). The original Spanish
drawings are planos/spanish/planos_cabeza.pdf.
"""
import collections
import math
import os

import FreeCAD
import Mesh
import MeshPart
import Part
import TechDraw
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.backends.backend_pdf import PdfPages  # noqa: E402

AQUI = os.path.dirname(os.path.abspath(__file__))
PIEZAS = [
    ('Cabeza', 'Head (one part: box, ball-caster plate, bearing ear, switch housing)'),
    ('Tapa', 'Head lid'),
    ('CubiertaCamara', 'Camera cover (covers the Raspberry Pi Camera v1.3 board)'),
]
# En el CAD la altura es Y. Para imprimir, Y pasa a ser Z (giro de +90° alrededor de X).
GIRO = FreeCAD.Placement(FreeCAD.Vector(0, 0, 0), FreeCAD.Rotation(FreeCAD.Vector(1, 0, 0), 90))


def agujeros(forma):
    """{(diámetro, eje): [(centro_xyz, profundidad)]} de los agujeros cilíndricos completos."""
    res = collections.defaultdict(list)
    for f in forma.Faces:
        s = f.Surface
        if not isinstance(s, Part.Cylinder) or s.Radius >= 5:
            continue
        u0, u1, v0, v1 = f.ParameterRange
        if u1 - u0 < 2 * math.pi - 1e-3:
            continue
        p = f.valueAt((u0 + u1) / 2, (v0 + v1) / 2)
        n = f.normalAt((u0 + u1) / 2, (v0 + v1) / 2)
        d = p - s.Center
        d = d - s.Axis * d.dot(s.Axis)
        if n.dot(d) >= 0:  # convexa: un pilar, no un agujero
            continue
        a = s.Axis
        eje = 'XYZ'[max(range(3), key=lambda i: abs((a.x, a.y, a.z)[i]))]
        bb = f.BoundBox
        prof = {'X': bb.XLength, 'Y': bb.YLength, 'Z': bb.ZLength}[eje]
        res[(round(2 * s.Radius, 1), eje)].append((bb.Center, round(prof, 1)))
    return res


def vista(ax, forma, direccion, titulo, girar=False, cotas=True):
    """girar: la proyección de TechDraw deja la altura (Z) en horizontal en el alzado y el perfil; se gira 90°."""
    vis = TechDraw.projectEx(forma, direccion)[0]
    xs, ys = [], []
    for e in vis.Edges:
        pts = [(p.y, -p.x) if girar else (p.x, p.y) for p in e.discretize(Deflection=0.05)]
        ax.plot([p[0] for p in pts], [p[1] for p in pts], 'k-', lw=0.5)
        xs += [p[0] for p in pts]
        ys += [p[1] for p in pts]
    x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
    m = 0.08 * max(x1 - x0, y1 - y0)
    if not cotas:
        ax.set_title(titulo, fontsize=8)
        ax.set_aspect('equal')
        ax.axis('off')
        return
    # Cota horizontal (abajo) y vertical (izquierda)
    ax.annotate('', xy=(x0, y0 - m), xytext=(x1, y0 - m), arrowprops=dict(arrowstyle='<->', lw=0.6))
    ax.text((x0 + x1) / 2, y0 - m * 1.25, f'{x1 - x0:.2f}', ha='center', va='top', fontsize=7)
    ax.annotate('', xy=(x0 - m, y0), xytext=(x0 - m, y1), arrowprops=dict(arrowstyle='<->', lw=0.6))
    ax.text(x0 - m * 1.25, (y0 + y1) / 2, f'{y1 - y0:.2f}', ha='right', va='center', fontsize=7, rotation=90)
    ax.set_title(titulo, fontsize=8)
    ax.set_aspect('equal')
    ax.axis('off')
    ax.set_xlim(x0 - 2.5 * m, x1 + m)
    ax.set_ylim(y0 - 2.5 * m, y1 + m)


def main():
    pdf_path = os.path.join(AQUI, 'planos', 'head_drawings.pdf')
    with PdfPages(pdf_path) as pdf:
        for nombre, desc in PIEZAS:
            forma = Part.read(os.path.join(AQUI, 'step', nombre + '.step'))
            impresa = forma.copy()
            impresa.Placement = GIRO
            impresa = impresa.copy()  # aplica el giro a la geometría
            bb = impresa.BoundBox
            impresa.translate(FreeCAD.Vector(-bb.XMin, -bb.YMin, -bb.ZMin))
            malla = MeshPart.meshFromShape(Shape=impresa, LinearDeflection=0.02, AngularDeflection=0.2,
                                           Relative=False)
            malla.write(os.path.join(AQUI, 'stl', nombre + '.stl'))
            bb = impresa.BoundBox

            fig = plt.figure(figsize=(11.69, 8.27))  # A4 apaisado
            fig.suptitle(f'Calleja · {desc}\nDimensions in mm · STEP: cad/cabeza/step/{nombre}.step · '
                         f'volume {impresa.Volume / 1000:.1f} cm³ · '
                         f'box {bb.XLength:.1f} × {bb.YLength:.1f} × {bb.ZLength:.1f} mm (as printed)',
                         fontsize=9)
            vista(fig.add_subplot(2, 3, 1), impresa, FreeCAD.Vector(0, 0, 1), 'Top view (from above)')
            vista(fig.add_subplot(2, 3, 2), impresa, FreeCAD.Vector(0, -1, 0), 'Front view', girar=True)
            vista(fig.add_subplot(2, 3, 3), impresa, FreeCAD.Vector(1, 0, 0), 'Side view', girar=True)
            vista(fig.add_subplot(2, 3, 4), impresa, FreeCAD.Vector(1, -1, 1), 'Isometric', cotas=False)
            ax = fig.add_subplot(2, 3, (5, 6))
            ax.axis('off')
            filas = []
            for (diam, eje), lista in sorted(agujeros(impresa).items()):
                for c, prof in sorted(lista, key=lambda t: (round(t[0].x, 1), round(t[0].y, 1), round(t[0].z, 1))):
                    filas.append([f'Ø {diam:.1f}', eje, f'{c.x:.1f}', f'{c.y:.1f}', f'{c.z:.1f}', f'{prof:.1f}'])
            if filas:
                t = ax.table(cellText=filas[:28], colLabels=['Hole', 'Axis', 'X', 'Y', 'Z', 'Depth'],
                             loc='upper center', cellLoc='center')
                t.auto_set_font_size(False)
                t.set_fontsize(6.5)
                t.scale(1, 1.05)
                ax.set_title('Holes (centre, from the bottom corner of the print box; Z = height)',
                             fontsize=8)
            pdf.savefig(fig)
            plt.close(fig)
            print(nombre, 'ok:', len(filas), 'holes')


main()
