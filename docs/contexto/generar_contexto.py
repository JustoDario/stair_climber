#!/usr/bin/env python3
"""Generate the project context PDF for the team (and their AI agents).

Figures are drawn at scale with matplotlib, the text is HTML and Google Chrome (headless) prints it
to PDF, so the PDF text stays machine-readable. Geometry checks are computed from the parameters
below: update them when real measurements arrive and re-run.

Usage (from this folder): python3 generar_contexto.py
Output: contexto_calleja.pdf (next to this script)
"""
import html
import os
import shutil
import subprocess
import sys
import tempfile

import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402
from matplotlib.patches import Circle, FancyArrowPatch, Polygon, Rectangle  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_PDF = os.path.join(HERE, 'contexto_calleja.pdf')
VERSION = '1.3 (2026-12-07)'

# ---------------- parameters (cm) and their origin ----------------
L1 = 11.6         # femur, axis to axis. URDF
L2 = 12.0         # tibia, from its axis to the foot. Justo (120 mm)
HEAD_L = 10.7     # head length (side view). URDF mesh
HEAD_H = 5.3      # head height. URDF mesh
HEAD_W = 15.5     # head width. URDF mesh
HIP_BACK = 3.62   # femur axis behind the head centre. URDF: femur axis x = 0.0513 m, head mesh
                  # bounding box centre x = 0.0151 m (box x from -0.038 to 0.068 m)
HIP_DZ = 1.59     # femur axis above the head centre: 4.24 cm above the head bottom. URDF + mesh
HIP_Y = 8.7       # femur axis lateral offset (legs outside the head). URDF
CR = 0.75         # ball caster radius. ASSUMED (real size unknown)
CASTER_DX = 3.0   # caster offset from head centre along x. ASSUMED
RISER = 17.9      # first riser of the Lab III stairs (flight 1). Measured by the team (mean 17.8)
TAU = 38 * 0.00706155   # N·m, Parallax datasheet @ 6 V
M_TOTAL = 0.65    # kg, team preliminary estimate (CONTROL.pdf, Oct 2026)

C_HEAD, C_LEG, C_GHOST = '#4a90d9', '#e67e22', '#bbbbbb'
C_PUSH, C_WEIGHT, C_REACT, C_MOVE = '#27ae60', '#c0392b', '#8e44ad', '#2c3e50'
LEG = L1 + L2


# ---------------- geometry helpers ----------------
def head_cy(ground):
    return ground + 2 * CR + HEAD_H / 2


def hip_of(cx, cy):
    return np.array([cx - HIP_BACK, cy + HIP_DZ])


def ik(hip, foot, knee):
    """Planar 2-link IK. knee='back' -> knee with smaller x, 'up' -> higher knee."""
    hip, foot = np.asarray(hip, float), np.asarray(foot, float)
    d = foot - hip
    r = np.clip(np.linalg.norm(d), abs(L1 - L2) + 1e-6, LEG - 1e-6)
    u = d / np.linalg.norm(d)
    foot = hip + u * r
    a = (L1 ** 2 - L2 ** 2 + r ** 2) / (2 * r)
    h = np.sqrt(max(L1 ** 2 - a ** 2, 0.0))
    p = hip + a * u
    perp = np.array([-u[1], u[0]])
    k1, k2 = p + h * perp, p - h * perp
    if knee == 'back':
        k = k1 if k1[0] < k2[0] else k2
    else:
        k = k1 if k1[1] > k2[1] else k2
    return k, foot


def climb_geometry(cr=CR, cdx=CASTER_DX):
    """Margins of the rise/crest phases (all in cm)."""
    h_req = RISER + 2 * cr + HEAD_H / 2 + HIP_DZ
    hip_start = -(HEAD_L / 2 + HIP_BACK)
    front = -(HIP_BACK + cdx)
    rear = -(HIP_BACK - cdx)
    if h_req >= LEG:
        return dict(h_req=h_req, margin=LEG - h_req, half=0.0, hip_start=hip_start, hip_max=None,
                    front=front, rear=rear, rear_margin=None)
    half = np.sqrt(LEG ** 2 - h_req ** 2)
    hip_max = hip_start + 2 * half
    return dict(h_req=h_req, margin=LEG - h_req, half=half, hip_start=hip_start,
                hip_max=hip_max, front=front, rear=rear, rear_margin=hip_max - rear)


G = climb_geometry()
# Hip x used to draw F4-F5: the computed one if the rear caster reaches the tread, otherwise the target
# posture (rear caster just on the tread), which the text flags as not reachable with these numbers.
FEASIBLE = G['rear_margin'] is not None and G['rear_margin'] >= 0
HIP_X_LAND = G['hip_max'] if FEASIBLE else G['rear'] + 0.5


# ---------------- drawing ----------------
def draw_stair(ax, x0=-42, x1=34):
    ax.add_patch(Polygon([[x0, -4], [x0, 0], [0, 0], [0, RISER], [x1, RISER], [x1, -4]],
                         closed=True, fc='#e3e3e3', ec='none', zorder=0))
    ax.plot([x0, 0, 0, x1], [0, 0, RISER, RISER], color='k', lw=2.2, zorder=1)


def draw_robot(ax, cx, cy, foot, knee, ghost=False, labels=False):
    fc, lc = (C_GHOST, C_GHOST) if ghost else (C_HEAD, C_LEG)
    ec = '#999' if ghost else 'k'
    z = 3 if ghost else 5
    ax.add_patch(Rectangle((cx - HEAD_L / 2, cy - HEAD_H / 2), HEAD_L, HEAD_H, fc=fc, ec=ec,
                           lw=1.2, zorder=z))
    # front face marker (the face that touches the riser)
    ax.plot([cx + HEAD_L / 2] * 2, [cy - HEAD_H / 2, cy + HEAD_H / 2], color='#f1c40f' if not ghost
            else '#ddd', lw=3, zorder=z + 1)
    for dx in (-CASTER_DX, CASTER_DX):
        ax.add_patch(Circle((cx + dx, cy - HEAD_H / 2 - CR), CR, fc='#222' if not ghost else '#aaa',
                            zorder=z))
    hip = hip_of(cx, cy)
    k, f = ik(hip, foot, knee)
    # legs are outside the head (lateral), so they are drawn in front of it
    ax.plot([hip[0], k[0], f[0]], [hip[1], k[1], f[1]], '-', color=lc, lw=4,
            solid_capstyle='round', zorder=z + 2)
    for p, mk in ((hip, 'o'), (k, 'o'), (f, 's')):
        ax.plot(*p, mk, color=ec, ms=5 if mk == 'o' else 4, zorder=z + 3)
    if labels and not ghost:
        for p, t, off in ((hip, 'eje fémur', (-5, 4)), (k, 'rodilla', (-3, 3.5)), (f, 'pie', (-4, 3))):
            ax.annotate(t, p, (p[0] + off[0], p[1] + off[1]), fontsize=7, ha='center',
                        arrowprops=dict(arrowstyle='-', lw=0.6), zorder=12)
    return hip, k, f


def arrow(ax, p, v, color, text=None, tx=None, ty=None, fs=7.5):
    p = np.asarray(p, float)
    ax.add_patch(FancyArrowPatch(p, p + np.asarray(v, float), arrowstyle='-|>', mutation_scale=13,
                                 lw=2, color=color, zorder=11))
    if text:
        q = p + np.asarray(v, float)
        ax.text(q[0] + 0.6 if tx is None else tx, q[1] + 0.6 if ty is None else ty, text,
                color=color, fontsize=fs, zorder=12)


def note(ax, text):
    ax.text(-41, 30, text, fontsize=6.8, color='#666')


def setup(ax):
    ax.set_xlim(-42, 30)
    ax.set_ylim(-3, 32)
    ax.set_aspect('equal')
    ax.set_xticks(np.arange(-42, 31, 6))
    ax.set_yticks(np.arange(0, 31, 6))
    ax.grid(True, lw=0.4, color='#d0d7e2')
    ax.tick_params(labelsize=6)
    ax.set_xlabel('x [cm] (contrahuella en x = 0)', fontsize=7)
    ax.set_ylabel('altura [cm]', fontsize=7)


def limit25(ax):
    ax.axhline(25, color='#c0392b', lw=0.8, ls=':')
    ax.text(-41, 25.5, '25 cm', color='#c0392b', fontsize=6.5)


def f0(ax):
    cy = head_cy(0)
    cx = -12
    hip = hip_of(cx, cy)
    draw_robot(ax, cx - 4, cy, (hip[0] - 4 - 11, 0), 'up', ghost=True)
    draw_robot(ax, cx, cy, (hip[0] - 16, 0), 'up', labels=True)
    arrow(ax, (hip[0] - 16, 1.2), (-4, 0), C_PUSH)
    ax.text(hip[0] - 23, 6.5, 'pies empujan\nhacia atrás', fontsize=7, color=C_PUSH)
    arrow(ax, (cx + HEAD_L / 2 + 1, cy), (5, 0), C_MOVE, 'la cabeza rueda', ty=cy + 1.2)
    note(ax, 'gris = inicio del empuje · amarillo = cara frontal')


def f1(ax):
    cy = head_cy(0)
    cx = -HEAD_L / 2
    hip = hip_of(cx, cy)
    draw_robot(ax, cx, cy, (hip[0] - 15, 0), 'up')
    arrow(ax, (cx - 8, cy + 8), (5, 0), C_MOVE, 'gatea hasta tocar', tx=cx - 15, ty=cy + 9.5)
    ax.text(1, 8, 'cara frontal\ncontra la\ncontrahuella', fontsize=7, color='#b7950b', zorder=12)
    note(ax, 'cara frontal = la más alejada del eje del fémur')


def f2(ax):
    cx = -HEAD_L / 2
    cy0 = head_cy(0)
    hip0 = hip_of(cx, cy0)
    draw_robot(ax, cx, cy0, (hip0[0] - 15, 0), 'up', ghost=True)
    cy = 13.0
    draw_robot(ax, cx, cy, (-9, 0), 'back')
    arrow(ax, (cx - 2, cy), (2.5, 5), C_PUSH, 'empuje\narriba-adelante', tx=cx - 13, ty=cy + 5)
    arrow(ax, (cx + 1, cy), (0, -6), C_WEIGHT, 'peso', tx=cx + 1.6, ty=cy - 6.5)
    arrow(ax, (4.5, cy + 1.2), (-4, 0), C_REACT)
    ax.text(1.2, cy + 2.4, 'normal pared', fontsize=7, color=C_REACT, zorder=12)
    arrow(ax, (0.8, cy - 1), (0, -3.5), C_REACT, 'rozamiento', tx=1.4, ty=cy - 5.5)
    arrow(ax, (cx + 2, cy + HEAD_H / 2 + 0.5), (0, 5), C_MOVE, 'sube deslizando', tx=cx + 2.6,
          ty=cy + 7)
    note(ax, 'gris = postura de F1')


def f3(ax):
    cx = -HEAD_L / 2
    cy = G['h_req'] - HIP_DZ
    foot = (G['hip_start'] + G['half'], 0)
    draw_robot(ax, cx, cy, foot, 'back')
    arrow(ax, (cx + HEAD_L / 2 + 0.6, cy + 1), (6, 0), C_MOVE, 'avanza sobre\nla huella', ty=cy + 2)
    ax.plot([-14, 2], [RISER, RISER], ls='--', lw=0.8, color='k')
    ax.annotate(f'casters > {RISER:g} cm', (cx + CASTER_DX, cy - HEAD_H / 2 - 2 * CR), (6, 10),
                fontsize=7, arrowprops=dict(arrowstyle='->', lw=0.7))
    note(ax, f'postura objetivo, piernas rectas; parte superior de la cabeza ≈ {cy + HEAD_H / 2:.1f} cm')
    limit25(ax)


def f4(ax):
    hip_x = HIP_X_LAND
    cy = head_cy(RISER)
    cx = hip_x + HIP_BACK
    foot = (G['hip_start'] + G['half'], 0)
    draw_robot(ax, cx, cy, foot, 'back', labels=True)
    arrow(ax, (cx, cy + 1), (0, -7), C_WEIGHT)
    ax.text(cx + 6.5, cy + 3.2, 'peso (cabeza)', fontsize=7.5, color=C_WEIGHT)
    arrow(ax, (cx + CASTER_DX, RISER - 4.5), (0, 3.6), C_REACT)
    ax.text(cx + CASTER_DX + 1, RISER - 4.5, 'apoyo en\nla huella', fontsize=7, color=C_REACT)
    note(ax, 'postura objetivo' + ('' if FEASIBLE else
             ': con las medidas actuales la pierna NO llega al suelo (ver sección 5)'))
    limit25(ax)


def f5(ax):
    hip_x = HIP_X_LAND
    cy = head_cy(RISER)
    cx = hip_x + HIP_BACK
    draw_robot(ax, cx, cy, (hip_x - 5, 4), 'back', ghost=True)
    draw_robot(ax, cx, cy, (hip_x - 5, 14), 'back', ghost=True)
    draw_robot(ax, cx, cy, (max(hip_x, 0.6), RISER), 'back')
    ax.text(hip_x - 7.5, 2.5, '1', fontsize=10, color='#888', weight='bold')
    ax.text(hip_x - 7.5, 12, '2', fontsize=10, color='#888', weight='bold')
    ax.text(max(hip_x, 0.6) + 0.5, 14.8, '3', fontsize=10, weight='bold')
    ax.add_patch(FancyArrowPatch((hip_x - 5, 4.5), (max(hip_x, 0.6) - 0.2, RISER + 0.5),
                                 connectionstyle='arc3,rad=-0.6', arrowstyle='-|>',
                                 mutation_scale=12, lw=1.5, color=C_MOVE, ls='--', zorder=11))
    note(ax, 'pierna plegada en "V" hacia atrás; pie lo más cerca posible del eje del fémur')
    limit25(ax)


def f6(ax):
    cy = head_cy(RISER)
    cx = 12
    draw_robot(ax, cx - 4, cy, (0.8, RISER), 'up', ghost=True)
    draw_robot(ax, cx, cy, (0.8, RISER), 'up')
    arrow(ax, (cx + HEAD_L / 2 + 0.6, cy), (5, 0), C_MOVE, 'gateo', ty=cy + 1.2)
    note(ax, 'robot entero sobre el escalón: vuelve a F0/F1')


def top_view(ax):
    ax.set_aspect('equal')
    ax.set_xlim(-30, 12)
    ax.set_ylim(-16, 16)
    ax.grid(True, lw=0.4, color='#d0d7e2')
    ax.tick_params(labelsize=6)
    ax.add_patch(Rectangle((-HEAD_L / 2, -HEAD_W / 2), HEAD_L, HEAD_W, fc=C_HEAD, ec='k'))
    ax.plot([HEAD_L / 2] * 2, [-HEAD_W / 2, HEAD_W / 2], color='#f1c40f', lw=3)
    for sy in (-1, 1):
        hip = (-HIP_BACK, sy * HIP_Y)
        for foot, ghost in (((-20, sy * HIP_Y), True), ((-20, sy * HIP_Y - 5), False)):
            ax.plot([hip[0], foot[0]], [hip[1], foot[1]], color=C_GHOST if ghost else C_LEG, lw=4)
            ax.plot(*foot, 's', color='#999' if ghost else 'k', ms=4)
        ax.plot(*hip, 'ko', ms=5)
        for dx in (-CASTER_DX, CASTER_DX):
            ax.add_patch(Circle((dx, sy * 4), CR, fc='#222'))
    ax.add_patch(FancyArrowPatch((-20, -HIP_Y - 5.5), (-20, -HIP_Y - 9), arrowstyle='-|>',
                                 mutation_scale=12, color=C_PUSH, lw=2))
    ax.add_patch(FancyArrowPatch((7.5, 0), (7.5, 6), arrowstyle='-|>', mutation_scale=12,
                                 color=C_MOVE, lw=2))
    ax.text(8, 1.5, 'desplaza-\nmiento', fontsize=7, color=C_MOVE)
    ax.set_xlabel('hacia la escalera → [cm]', fontsize=7)


def torque_plot(ax):
    m = np.linspace(0.4, 1.2, 50)
    ax.plot(m, 100 * TAU / (m * 9.81 / 2), color=C_WEIGHT, lw=2)
    ax.axvline(M_TOTAL, color='#777', ls=':', lw=1)
    ax.text(M_TOTAL + 0.01, 12.5, f'estimación\n{M_TOTAL} kg', fontsize=7, color='#555')
    ax.set_xlabel('masa total del robot [kg]', fontsize=8)
    ax.set_ylabel('distancia horizontal máx.\narticulación-pie [cm]', fontsize=8)
    ax.tick_params(labelsize=7)
    ax.grid(True, lw=0.4)


def save(fig_fn, path, size=(6.4, 3.4), phase=True):
    fig = plt.figure(figsize=size)
    ax = fig.add_axes([0.08, 0.13, 0.9, 0.85] if phase else [0.17, 0.17, 0.8, 0.8])
    if phase:
        draw_stair(ax)
        fig_fn(ax)
        setup(ax)
    else:
        fig_fn(ax)
    fig.savefig(path)
    plt.close(fig)


# ---------------- content ----------------
def esc(s):
    return html.escape(s)


PHASES = [
    ('F0', 'Gateo en llano', f0, [
        'La cabeza (<code>base_link</code>), que lleva dentro la batería, la Raspberry y la electrónica, '
        'apoya en el suelo sobre 2 ball casters y rueda libremente en cualquier dirección.',
        'Las piernas se articulan en la parte trasera de la cabeza (eje del fémur) y van por fuera de ella, '
        'detrás, con la rodilla hacia arriba.',
        'Ciclo: apoyar los pies detrás → empujar (la cabeza rueda hacia delante) → levantar los pies y '
        'adelantarlos → repetir. El gait está por determinar; probablemente las dos piernas a la vez, para '
        'más empuje y fuerzas equilibradas.',
        'No hay equilibrio activo: el robot siempre apoya en los casters y en los pies.',
        'Desplazamiento lateral (omnidireccional): la cadera (abducción) lleva los pies hacia un lado y '
        'empuja; los casters permiten que la cabeza se desplace (ver la vista superior).',
        'Navegación: teleoperada por ahora; en el futuro, OAK-D Lite para detectar escaleras y obstáculos.',
    ]),
    ('F1', 'Aproximación y contacto con la contrahuella', f1, [
        'Gatea hasta que la <b>cara frontal</b> de la cabeza (la más alejada del eje del fémur) toca la '
        'contrahuella.',
        'Detección (propuesta, sin decidir): el ultrasonidos mide la distancia a la pared.',
    ]),
    ('F2', 'Erguirse apoyado en la pared', f2, [
        'Las piernas se estiran y levantan la cabeza; la cara frontal <b>desliza por la contrahuella</b>.',
        'El empuje apunta arriba-adelante: la componente vertical sube la cabeza y la horizontal la mantiene '
        'pegada a la pared, que es el apoyo que evita que el robot caiga hacia atrás.',
        'El rozamiento con la pared se opone a la subida. Para reducirlo, la cara frontal tendrá pequeños '
        'salientes (tarea de CAD pendiente, sección 7).',
        f'Fin de fase: la parte inferior de los casters supera los {RISER:g} cm.',
    ]),
    ('F3', 'Coronar el borde', f3, [
        'Cuando la cabeza supera el nivel del escalón, la pared deja de absorber la componente horizontal '
        'del empuje y esta lleva la cabeza hacia delante, sobre la huella.',
        'Es la postura de máxima altura: las piernas van casi rectas y la parte superior de la cabeza queda '
        'a unos 24 cm del suelo inferior (estimación de Justo a ojo).',
        'Ver la comprobación geométrica de la sección 5: con las medidas del CAD, el margen de esta '
        'fase es de milímetros (o negativo, según los casters). Las figuras F3-F5 muestran la postura '
        'objetivo.',
    ]),
    ('F4', 'Apoyo en la huella y transferencia del peso', f4, [
        'Los casters apoyan en la huella. El fémur queda inclinado hacia atrás y la tibia baja casi vertical '
        'hasta el suelo inferior.',
        'Todo el peso pasa a la cabeza, que es donde está casi toda la masa (batería, Raspberry y '
        'electrónica). Como el eje del fémur está en la parte trasera, la cabeza entera queda sobre la '
        'huella, por delante del borde.',
    ]),
    ('F5', 'Recoger las piernas', f5, [
        'Con el peso en la cabeza, los pies se despegan del suelo inferior.',
        'Las piernas se pliegan (rodilla muy cerrada, en "V" hacia atrás) y giran hacia atrás y arriba hasta '
        'que los pies pasan por encima del borde.',
        'Los pies se apoyan en la huella <b>lo más cerca posible del eje del fémur</b> (depende de lo que '
        'permita el montaje real). El objetivo es que puedan apoyarse y volver a empujar.',
        'El robot <b>no</b> se pone de pie: el boceto original de esta fase era de cuando el robot iba a '
        'caminar. Ahora sigue gateando.',
    ]),
    ('F6', 'Seguir gateando y repetir', f6, [
        'Los pies empujan desde junto al borde y el robot sigue gateando hasta la siguiente contrahuella '
        '(vuelve a F1).',
        'Restricción del enunciado: como máximo 60 s por peldaño.',
    ]),
]

HARDWARE = [
    ('6× servo Parallax Standard #900-00005',
     '180°; 38 oz-in ≈ 0.27 N·m a 6 V; 44 g; 4-6 V; PWM 0.75-2.25 ms cada 20 ms; 140±50 mA sin carga '
     '(datasheet)',
     'Velocidad: 0.19 s/60° según el diseño preliminar, no aparece en el datasheet → medir'),
    ('Raspberry Pi 3B', 'Ordenador de a bordo, dentro de la cabeza', 'Alimentación 5 V'),
    ('Controlador de servos (AliExpress)', 'PCA9685, 16 canales, I2C (según el diseño preliminar)',
     'Confirmar con la placa real'),
    ('Sensor de ultrasonidos', 'Básico', 'Modelo exacto'),
    ('LEDs', 'Interfaz visual de inicio/parada', 'Cantidad y pines'),
    ('Batería LiPo 2S 7.4 V 2200 mAh', 'Dentro de la cabeza (Zeee 50C, XT60 según el diseño preliminar)', '—'),
    ('Reductor 5 V (Raspberry) y UBEC (servos)', 'Uno de los dos sale a 5 V (Justo)',
     'Tensión de cada uno. El par del servo solo está especificado a 6 V'),
    ('2 ball casters bajo la cabeza', 'Necesarios para el gateo; no son definitivos', 'Diámetro y posición'),
    ('Kit de rodamientos, kit de cables', '—', 'Uso de los rodamientos'),
    ('OAK-D Lite (futuro)', 'Detección de escaleras y obstáculos', '—'),
]

LATERAL = '''<div class="phase"><h3>F0 · Gateo lateral (vista superior)</h3>
<img src="{fig_dir}/top.svg" style="width:55%; display:block; margin:0 auto">
<ul><li>La abducción de la cadera desplaza los pies hacia un lado; al empujar, los casters dejan que la
cabeza se mueva lateralmente. Sirve para esquivar el obstáculo de la prueba 2.</li></ul></div>'''

ROSI_TASK = [
    '«Editar el CAD de la cabeza para que tenga un par de pequeños salientes diminutos de esa cara de la '
    'cabeza [la cara frontal, la que toca la contrahuella] para reducir la superficie de contacto y la '
    'fricción y que sea más fácil subir la cabeza en contacto. Aparte, habría que cambiar de lado los '
    'huecos que hay en la cabeza a la cara opuesta.»',
    '«Añadir los huecos para la tapa de la cabeza, muro de sujeción de los tornillos superiores del servo '
    'del fémur y diseño de la tapa en sí.»',
]


def geometry_table():
    rows = []
    for d, cdx in ((1.5, 3.0), (1.0, 3.0), (1.0, 1.0), (0.5, 3.0), (0.0, 3.0)):
        g = climb_geometry(d / 2, cdx)
        if g['hip_max'] is None:
            rows.append((d, cdx, g['h_req'], g['margin'], '—', 'no alcanza la altura'))
            continue
        ok = 'sí' if g['rear_margin'] >= 0 else 'no'
        rows.append((d, cdx, g['h_req'], g['margin'], f"{g['rear_margin']:+.1f}", ok))
    out = ['<table><tr><th>Ø caster</th><th>casters a ±x del centro</th><th>altura de cadera '
           'necesaria</th><th>margen de pierna</th><th>margen del caster trasero</th>'
           '<th>¿apoya entero?</th></tr>']
    for d, cdx, h, mg, rm, ok in rows:
        out.append(f'<tr><td>{d:.1f} cm</td><td>{cdx:.1f} cm</td><td>{h:.2f} cm</td><td>{mg:.2f} cm</td>'
                   f'<td>{rm}{"" if rm == "—" else " cm"}</td><td>{ok}</td></tr>')
    out.append('</table>')
    return '\n'.join(out)


def build_html(fig_dir):
    ph = []
    for code, title, _, bullets in PHASES:
        lis = ''.join(f'<li>{b}</li>' for b in bullets)
        ph.append(f'''<div class="phase"><h3>{code} · {esc(title)}</h3>
<img src="{fig_dir}/{code}.svg"><ul>{lis}</ul></div>''')
        if code == 'F0':
            ph.append(LATERAL.format(fig_dir=fig_dir))
    hw = ''.join(f'<tr><td>{esc(a)}</td><td>{esc(b)}</td><td>{esc(c)}</td></tr>' for a, b, c in HARDWARE)
    rosi = ''.join(f'<li>{esc(t)}</li>' for t in ROSI_TASK)
    dmax = 100 * TAU / (M_TOTAL * 9.81 / 2)
    if G['hip_max'] is None:
        geom = (f"Con los supuestos actuales (casters de Ø {2 * CR:.1f} cm) la pierna <b>no llega</b>: la "
                f"cadera necesita {G['h_req']:.2f} cm y la pierna mide {LEG:.1f} cm, así que faltan "
                f"{-G['margin'] * 10:.1f} mm.")
    elif G['rear_margin'] < 0:
        geom = (f"Con los supuestos actuales (Ø {2 * CR:.1f} cm, ±{CASTER_DX:.0f} cm), al caster trasero le "
                f"faltan ≈ {-G['rear_margin']:.1f} cm para apoyar en la huella.")
    else:
        geom = f"Con los supuestos actuales hay un margen de ≈ {G['rear_margin']:.1f} cm."
    return f'''<!DOCTYPE html><html lang="es"><head><meta charset="utf-8">
<title>Calleja - documento de contexto</title><style>
@page {{ size: A4; margin: 15mm 15mm 15mm 15mm; }}
body {{ font-family: "DejaVu Sans", Arial, sans-serif; font-size: 9.6pt; line-height: 1.38; color: #222; }}
h1 {{ font-size: 19pt; margin: 0 0 2mm 0; }}
h2 {{ font-size: 13pt; border-bottom: 2px solid #4a90d9; padding-bottom: 1mm; margin-top: 7mm; }}
h3 {{ font-size: 11pt; margin: 3mm 0 1mm 0; }}
.sub {{ color: #555; margin-bottom: 4mm; }}
.box {{ background: #f3f7fc; border-left: 4px solid #4a90d9; padding: 2.5mm 4mm; margin: 3mm 0; }}
.warn {{ background: #fdf3f2; border-left: 4px solid #c0392b; padding: 2.5mm 4mm; margin: 3mm 0; }}
table {{ border-collapse: collapse; width: 100%; font-size: 8.6pt; margin: 2mm 0; }}
th, td {{ border: 1px solid #ccc; padding: 1.3mm 2mm; text-align: left; vertical-align: top; }}
th {{ background: #eef2f7; }}
.phase {{ page-break-inside: avoid; margin-bottom: 3mm; }}
.phase img {{ width: 100%; }}
.phase ul {{ margin-top: 0; }}
img.fig {{ width: 80%; display: block; margin: 0 auto; }}
code {{ font-size: 8.8pt; background: #f2f2f2; padding: 0 1mm; }}
.pb {{ page-break-before: always; }}
</style></head><body>

<h1>Calleja (stair_climber): documento de contexto</h1>
<div class="sub">Versión {VERSION} · Repo: <code>github.com/JustoDario/stair_climber</code> ·
Vocero: Justo Valverde</div>
<div class="box"><b>Para qué sirve:</b> pasárselo a vuestro agente de IA (o leerlo vosotros) antes de
trabajar en el proyecto. La fuente de verdad son <code>CLAUDE.md</code> y <code>CONTRIBUTING.md</code> del
repo; este documento añade la descripción detallada de cómo se mueve y sube el robot. Notación: los
datos marcados como <i>supuesto</i> o <i>estimación</i> no están medidos. Ante cualquier duda sobre el
diseño, <b>preguntar a Justo</b>.</div>

<h2>1. Proyecto</h2>
<p>Robot sube-escaleras para la asignatura de Mecatrónica (URJC). Locomoción terrestre <b>sin ruedas</b> y
estructura de diseño propio. Fechas: <b>simulacro el 16 de diciembre de 2026</b> y <b>demo oficial el 21
de diciembre de 2026</b>.</p>
<table><tr><th>Prueba</th><th>Qué se pide</th><th>Tiempo</th><th>Nota</th></tr>
<tr><td>1. Subir escalones</td><td>Al menos un peldaño de la escalera interior del Lab III (Fuenlabrada),
contrahuella medida de 17.8 cm de media (la primera, 17.9 cm), huella de 29.8 cm, 11 peldaños; se valora
subir más y la estabilidad</td><td>≤ 1 min/peldaño</td><td>20 %</td></tr>
<tr><td>2. Evasión y autonomía</td><td>Desde 20 cm de la contrahuella, esquivar un obstáculo y detectar la
contrahuella de forma autónoma</td><td>≤ 1 min</td><td>20 %</td></tr></table>
<p><b>Restricciones</b> (si se incumple una, la nota máxima es el 50 %): envolvente de 25 × 25 × 25 cm;
baterías recargables sin cables; estructura propia con justificación técnica; botón o interfaz
inalámbrica de inicio/parada (se valoran los elementos visuales). El resto de la nota corresponde a los
manuales e informe técnico, que pueden ser el repo (20 %), la defensa (20 %), la autoevaluación (10 %;
≥ 250 caracteres por miembro, o todo el grupo saca un 1) y las preguntas (10 %).</p>

<h2>2. Reglas del equipo (resumen de CONTRIBUTING.md)</h2>
<ul>
<li>Ramas + Pull Request con la CI en verde y revisión de otro integrante. Nada de push directo a
<code>main</code>.</li>
<li><b>Los agentes de IA no figuran como autores ni colaboradores</b>: nada de <code>Co-Authored-By</code>
ni de "Generated with…". La CI lo rechaza. Los agentes no hacen commit ni push salvo que se lo pidáis.</li>
<li>Cada cambio significativo se documenta en el README correspondiente, y cada uno apunta su trabajo en
<code>docs/contribuciones.md</code>.</li>
<li>Una sola copia del modelo (<code>stair_climber_description</code>). Cada parámetro físico indica su
origen (medido / datasheet / estimado). Mismos nombres de joints y topics en simulación y en el robot real.</li>
<li>No inventar datos: si falta uno, se pregunta.</li>
</ul>

<h2>3. Robot y hardware</h2>
<p><b>Arquitectura:</b> una <b>cabeza</b> (cuerpo, <code>base_link</code>) que contiene batería, Raspberry
y electrónica, y <b>dos piernas</b> articuladas en su parte trasera, por fuera de ella. Cada pierna tiene
3 servos: <b>cadera</b> (abducción, mueve la pierna hacia un lado), <b>fémur</b> (flexión) y
<b>tibia</b> (flexión). El servo de la tibia va arriba, junto al del fémur, sobre la estructura que mueve
el fémur. Desde ahí acciona la tibia mediante un <b>bar linkage</b> que replica su giro. Si el fémur se
mueve y el servo de la tibia no, la tibia acompaña al fémur.</p>
<p><b>Medidas:</b> cabeza 10.7 × 15.5 × 5.3 cm (URDF); fémur ≈ 11.6 cm de eje a eje (URDF); tibia 120 mm
desde su eje (Justo). El eje del fémur está ≈ 3.6 cm por detrás del centro de la cabeza (a ≈ 1.7 cm de su cara
trasera. <b>Masa total estimada ≈ {M_TOTAL} kg</b> (diseño preliminar del equipo; falta pesar el robot
montado). El robot está impreso pero todavía sin ensamblar.</p>
<table><tr><th>Componente</th><th>Dato</th><th>Por confirmar</th></tr>{hw}</table>

<h2 class="pb">4. Locomoción: gateo y subida de un peldaño</h2>
<div class="box"><b>Idea general:</b> controlar un bípedo que camina en equilibrio es demasiado complejo,
así que Calleja <b>gatea</b>. La cabeza va apoyada en el suelo sobre ball casters (sin ruedas motrices) y
las piernas dan pasos de empuje sin preocuparse de la estabilidad. Para subir, la cabeza toca la
contrahuella, las piernas se estiran y la cabeza sube apoyada en la pared hasta pasar el borde; entonces
cae sobre la huella, el peso pasa a la cabeza y las piernas se recogen por detrás para volver a gatear.
<br><br>Vista lateral a escala, en cm. El robot avanza hacia la derecha y la contrahuella está en x = 0.
La cabeza es azul (amarillo = cara frontal), las piernas naranja (● eje del fémur y rodilla, ■ pie) y
los casters negros. Flechas: verde = empuje, rojo = peso, morado = reacciones, gris oscuro = movimiento.
Solo se dibuja una pierna. Diámetro y posición de los casters: <i>supuestos</i> (Ø {2 * CR:.1f} cm, a
±{CASTER_DX:.0f} cm del centro).</div>
{''.join(ph)}
<h2 class="pb">5. Comprobaciones de viabilidad (estimaciones, a validar en simulación)</h2>
<h3>Geometría de F2-F4</h3>
<p>Para que los casters pasen por encima de los {RISER:g} cm, el eje del fémur tiene que subir a
{RISER:g} + Ø caster + 4.24 cm (altura del eje sobre la base de la cabeza, del CAD), y la pierna mide
{LEG:.1f} cm. Después, con los pies en el suelo inferior, la cadera solo puede avanzar un poco hacia la
huella. {geom} El resultado es <b>muy sensible</b> al tamaño y la posición de los casters:</p>
{geometry_table()}
<div class="warn"><b>Conclusión:</b> con las medidas del CAD, el margen es de pocos milímetros. Unos casters
de Ø 1.5 cm no llegan; hace falta que sean muy bajos (o empotrados en la cabeza) y estén cerca del
centro. Si no, hay que cambiar el diseño (por ejemplo, piernas algo más largas dentro de los 25 cm, o que
la cabeza se incline al coronar). Hay que elegir los casters con este cálculo en mente y
comprobarlo en simulación (y con el robot real) en cuanto se conozcan sus medidas. El cálculo supone la
cabeza horizontal y la pierna como 2 segmentos rectos. El script recalcula la tabla al cambiar los
parámetros.</div>
<h3>Par de los servos</h3>
<img class="fig" src="{fig_dir}/torque.svg" style="width:62%">
<p>Si cada pierna soporta m·g/2, la distancia horizontal entre una articulación y el pie no puede superar
τ / (m·g/2). Con τ = {TAU:.2f} N·m (a 6 V) y {M_TOTAL} kg, el límite es ≈ {dmax:.1f} cm. Además, el servo
del fémur sostiene la cabeza en voladizo, porque su centro de masas está por delante del eje. Por ejemplo,
0.4 kg a 5 cm por delante supone ≈ 0.1 N·m por servo (≈ 36 %). A 5 V el par es menor (el datasheet no lo
da), así que conviene alimentar los servos a 6 V. Además, el rango de 180° de cada servo limita las
posturas: las líneas azules del boceto original son una estimación a mano alzada de esos límites.</p>
<h3>Envolvente de 25 cm</h3>
<p>Erguido en F3, el robot mide ≈ 24-25 cm de alto. En gateo, cabeza más piernas pueden superar 25 cm de
fondo. Hay que confirmar si la envolvente se mide solo en la posición de salida.</p>

<div class="phase"><h2>6. Plan de software (fase actual: simulación)</h2>
<p>Stack: Ubuntu 24.04, ROS 2 Jazzy, Gazebo Harmonic, <code>gz_ros2_control</code> (sin MoveIt). Nodos en
C++; Python solo para los launch. Hitos: <b>M1</b> paquete <code>stair_climber_description</code> (xacro,
inerciales, límites reales, colisiones simples) → <b>M2</b> Gazebo + controladores de posición → <b>M3</b>
mundo con escalera, obstáculo y ultrasonidos → <b>M4</b> gateo y subida (fases F0-F6) → <b>M5</b> máquina de
estados autónoma. Después, el hardware interface para PCA9685 en la Raspberry, con los mismos joints y
controladores. La simulación avanza <b>en paralelo</b> al montaje, sin bloquearlo.</p></div>
<p>Para la simulación: los casters, como esferas con fricción casi nula; los salientes de la cara frontal,
con fricción baja; los pies, con fricción alta. Los servos, con interfaz de posición y par/velocidad del
servo real.</p>
<p><b>Estado (v0.1 de los paquetes):</b> <code>ros2 launch stair_climber_bringup simulation.launch.py</code>
abre Gazebo con la escalera y el robot, y deja activos <code>joint_state_broadcaster</code> y
<code>legs_controller</code>. Ya están corregidos el inercial de <code>left_femur_link</code>, el par y la
velocidad de los servos, las rutas de meshes y la orientación de <code>base_link</code> (REP-103), y se
han añadido los casters supuestos. Los límites y el cero de cada joint ya están definidos en el modelo
(falta comprobarlos con los servos montados) y el servo de cadera va fijo a la cabeza. Quedan pendientes el
servo de la tibia (44 g), la batería y la electrónica, las colisiones simplificadas, revisar las inercias de
Phobos y el ultrasonidos. Detalle en los README de cada paquete y en <code>CLAUDE.md</code>.</p>

<h2>7. Tareas pendientes</h2>
<div class="box"><b>CAD de la cabeza · Responsable: Rosi</b> (texto de Justo):
<ul>{rosi}</ul>
<b>Dudas: preguntar a Justo.</b></div>
<ul>
<li>Medir la velocidad real de los servos y pesar el robot montado.</li>
<li>Definir los ball casters (diámetro y posición) con la tabla de la sección 5.</li>
<li>Confirmar la tensión del UBEC y del reductor, el modelo de ultrasonidos y la placa de servos.</li>
<li>Averiguar cómo será el obstáculo.</li>
<li>Ajustar el gait del gateo en el robot real (en simulación ya gatea con las dos piernas a la vez; ver
<code>stair_climber_locomotion</code>).</li>
</ul>
</body></html>'''


def main():
    chrome = shutil.which('google-chrome') or shutil.which('chromium') or shutil.which('chromium-browser')
    if not chrome:
        sys.exit('Google Chrome/Chromium not found')
    tmp = tempfile.mkdtemp(prefix='calleja_ctx_')
    figs = os.path.join(tmp, 'figs')
    os.makedirs(figs)
    for code, _, fn, _ in PHASES:
        save(fn, os.path.join(figs, f'{code}.svg'))
    save(top_view, os.path.join(figs, 'top.svg'), size=(5.0, 3.8), phase=False)
    save(torque_plot, os.path.join(figs, 'torque.svg'), size=(5.0, 2.6), phase=False)
    page = os.path.join(tmp, 'contexto.html')
    with open(page, 'w', encoding='utf-8') as fh:
        fh.write(build_html('figs'))
    subprocess.run([chrome, '--headless=new', '--disable-gpu', f'--user-data-dir={tmp}/profile',
                    '--no-pdf-header-footer', '--print-to-pdf-no-header',
                    f'--print-to-pdf={OUT_PDF}', 'file://' + page],
                   check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    shutil.rmtree(tmp, ignore_errors=True)
    print('written', OUT_PDF)
    print(f"geometry: hip needs {G['h_req']:.2f} cm (leg {LEG} cm), rear caster margin {G['rear_margin']}")


if __name__ == '__main__':
    main()
