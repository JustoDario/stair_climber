#!/usr/bin/env python3
"""Generate the project context PDF for the team (and their AI agents).

Figures are drawn at scale with matplotlib, the text is HTML and Google Chrome (headless) prints it
to PDF, so the PDF text stays machine-readable. Geometry checks are computed from the parameters
below: update them when real measurements arrive and re-run. The original Spanish edition is
spanish/contexto_calleja.pdf (built by an earlier version of this script, see git history).

Usage (from this folder): python3 generar_contexto.py
Output: calleja_context.pdf (next to this script)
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
OUT_PDF = os.path.join(HERE, 'calleja_context.pdf')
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
        for p, t, off in ((hip, 'femur axis', (-5, 4)), (k, 'rodilla', (-3, 3.5)), (f, 'pie', (-4, 3))):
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
    ax.set_xlabel('x [cm] (riser at x = 0)', fontsize=7)
    ax.set_ylabel('height [cm]', fontsize=7)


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
    ax.text(hip[0] - 23, 6.5, 'feet push\nbackwards', fontsize=7, color=C_PUSH)
    arrow(ax, (cx + HEAD_L / 2 + 1, cy), (5, 0), C_MOVE, 'the head rolls', ty=cy + 1.2)
    note(ax, 'grey = start of the push · yellow = front face')


def f1(ax):
    cy = head_cy(0)
    cx = -HEAD_L / 2
    hip = hip_of(cx, cy)
    draw_robot(ax, cx, cy, (hip[0] - 15, 0), 'up')
    arrow(ax, (cx - 8, cy + 8), (5, 0), C_MOVE, 'crawls until it touches', tx=cx - 15, ty=cy + 9.5)
    ax.text(1, 8, 'front face\nagainst the\nriser', fontsize=7, color='#b7950b', zorder=12)
    note(ax, 'front face = the one furthest from the femur axis')


def f2(ax):
    cx = -HEAD_L / 2
    cy0 = head_cy(0)
    hip0 = hip_of(cx, cy0)
    draw_robot(ax, cx, cy0, (hip0[0] - 15, 0), 'up', ghost=True)
    cy = 13.0
    draw_robot(ax, cx, cy, (-9, 0), 'back')
    arrow(ax, (cx - 2, cy), (2.5, 5), C_PUSH, 'push\nup-forward', tx=cx - 13, ty=cy + 5)
    arrow(ax, (cx + 1, cy), (0, -6), C_WEIGHT, 'peso', tx=cx + 1.6, ty=cy - 6.5)
    arrow(ax, (4.5, cy + 1.2), (-4, 0), C_REACT)
    ax.text(1.2, cy + 2.4, 'wall normal', fontsize=7, color=C_REACT, zorder=12)
    arrow(ax, (0.8, cy - 1), (0, -3.5), C_REACT, 'rozamiento', tx=1.4, ty=cy - 5.5)
    arrow(ax, (cx + 2, cy + HEAD_H / 2 + 0.5), (0, 5), C_MOVE, 'slides up', tx=cx + 2.6,
          ty=cy + 7)
    note(ax, 'grey = F1 pose')


def f3(ax):
    cx = -HEAD_L / 2
    cy = G['h_req'] - HIP_DZ
    foot = (G['hip_start'] + G['half'], 0)
    draw_robot(ax, cx, cy, foot, 'back')
    arrow(ax, (cx + HEAD_L / 2 + 0.6, cy + 1), (6, 0), C_MOVE, 'moves onto\nthe tread', ty=cy + 2)
    ax.plot([-14, 2], [RISER, RISER], ls='--', lw=0.8, color='k')
    ax.annotate(f'casters > {RISER:g} cm', (cx + CASTER_DX, cy - HEAD_H / 2 - 2 * CR), (6, 10),
                fontsize=7, arrowprops=dict(arrowstyle='->', lw=0.7))
    note(ax, f'target pose, straight legs; top of the head ≈ {cy + HEAD_H / 2:.1f} cm')
    limit25(ax)


def f4(ax):
    hip_x = HIP_X_LAND
    cy = head_cy(RISER)
    cx = hip_x + HIP_BACK
    foot = (G['hip_start'] + G['half'], 0)
    draw_robot(ax, cx, cy, foot, 'back', labels=True)
    arrow(ax, (cx, cy + 1), (0, -7), C_WEIGHT)
    ax.text(cx + 6.5, cy + 3.2, 'weight (head)', fontsize=7.5, color=C_WEIGHT)
    arrow(ax, (cx + CASTER_DX, RISER - 4.5), (0, 3.6), C_REACT)
    ax.text(cx + CASTER_DX + 1, RISER - 4.5, 'support on\nthe tread', fontsize=7, color=C_REACT)
    note(ax, 'target pose' + ('' if FEASIBLE else
             ': with the current measurements the leg does NOT reach the ground (see section 5)'))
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
    note(ax, 'leg folded in a "V" backwards; foot as close as possible to the femur axis')
    limit25(ax)


def f6(ax):
    cy = head_cy(RISER)
    cx = 12
    draw_robot(ax, cx - 4, cy, (0.8, RISER), 'up', ghost=True)
    draw_robot(ax, cx, cy, (0.8, RISER), 'up')
    arrow(ax, (cx + HEAD_L / 2 + 0.6, cy), (5, 0), C_MOVE, 'gateo', ty=cy + 1.2)
    note(ax, 'whole robot on the step: back to F0/F1')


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
    ax.text(8, 1.5, 'displace-\nment', fontsize=7, color=C_MOVE)
    ax.set_xlabel('towards the staircase → [cm]', fontsize=7)


def torque_plot(ax):
    m = np.linspace(0.4, 1.2, 50)
    ax.plot(m, 100 * TAU / (m * 9.81 / 2), color=C_WEIGHT, lw=2)
    ax.axvline(M_TOTAL, color='#777', ls=':', lw=1)
    ax.text(M_TOTAL + 0.01, 12.5, f'estimate\n{M_TOTAL} kg', fontsize=7, color='#555')
    ax.set_xlabel('total robot mass [kg]', fontsize=8)
    ax.set_ylabel('max. horizontal distance\njoint-foot [cm]', fontsize=8)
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
    ('F0', 'Crawling on flat ground', f0, [
        'The head (<code>base_link</code>), which holds the battery, the Raspberry Pi and the electronics, '
        'rests on the floor on 2 ball casters and rolls freely in any direction.',
        'The legs are hinged at the back of the head (femur axis) and sit outside it, behind, with the knee '
        'up.',
        'Cycle: put the feet down behind → push (the head rolls forward) → lift the feet and bring them '
        'forward → repeat. The gait is still to be decided; probably both legs at once, for more push and '
        'balanced forces.',
        'There is no active balance: the robot always rests on the casters and the feet.',
        'Sideways motion (omnidirectional): the hip (abduction) moves the feet to one side and pushes; the '
        'casters let the head move (see the top view).',
        'Navigation: teleoperated for now; in the future, OAK-D Lite to detect stairs and obstacles.',
    ]),
    ('F1', 'Approach and contact with the riser', f1, [
        'It crawls until the <b>front face</b> of the head (the one furthest from the femur axis) touches '
        'the riser.',
        'Detection (proposal, not decided): the ultrasonic sensor measures the distance to the wall.',
    ]),
    ('F2', 'Rising against the wall', f2, [
        'The legs stretch and lift the head; the front face <b>slides along the riser</b>.',
        'The push points up and forward: the vertical component lifts the head and the horizontal one keeps '
        'it against the wall, which is the support that keeps the robot from falling backwards.',
        'Friction with the wall opposes the climb. To reduce it, the front face will have small bumps '
        '(pending CAD task, section 7).',
        f'End of phase: the bottom of the casters passes {RISER:g} cm.',
    ]),
    ('F3', 'Cresting the edge', f3, [
        'When the head passes the step level, the wall no longer takes the horizontal component of the push, '
        'which carries the head forward, onto the tread.',
        'This is the highest pose: the legs are almost straight and the top of the head is about 24 cm above '
        "the lower floor (Justo's estimate by eye).",
        'See the geometric check in section 5: with the CAD measurements, the margin of this phase is a few '
        'millimetres (or negative, depending on the casters). Figures F3-F5 show the target pose.',
    ]),
    ('F4', 'Support on the tread and weight transfer', f4, [
        'The casters rest on the tread. The femur leans backwards and the tibia goes down almost vertically '
        'to the lower floor.',
        'All the weight goes to the head, where almost all the mass is (battery, Raspberry Pi and '
        'electronics). Since the femur axis is at the back, the whole head sits on the tread, ahead of the '
        'edge.',
    ]),
    ('F5', 'Tucking the legs', f5, [
        'With the weight on the head, the feet leave the lower floor.',
        'The legs fold (knee tightly closed, in a "V" backwards) and rotate back and up until the feet pass '
        'over the edge.',
        'The feet are placed on the tread <b>as close as possible to the femur axis</b> (depending on what '
        'the real assembly allows). The goal is for them to rest there and push again.',
        'The robot does <b>not</b> stand up: the original sketch of this phase dates from when the robot was '
        'going to walk. Now it keeps crawling.',
    ]),
    ('F6', 'Keep crawling and repeat', f6, [
        'The feet push from next to the edge and the robot keeps crawling to the next riser (back to F1).',
        'Assignment constraint: at most 60 s per step.',
    ]),
]

HARDWARE = [
    ('6× Parallax Standard #900-00005 servo',
     '180°; 38 oz-in ≈ 0.27 N·m at 6 V; 44 g; 4-6 V; PWM 0.75-2.25 ms every 20 ms; 140±50 mA no load '
     '(datasheet)',
     'Speed: 0.19 s/60° according to the preliminary design, not in the datasheet → measure'),
    ('Raspberry Pi 3B', 'On-board computer, inside the head', '5 V supply'),
    ('Servo controller (AliExpress)', 'PCA9685, 16 channels, I2C (according to the preliminary design)',
     'Confirm with the real board'),
    ('Ultrasonic sensor', 'Basic', 'Exact model'),
    ('LEDs', 'Visual start/stop interface', 'Number and pins'),
    ('2S LiPo battery 7.4 V 2200 mAh', 'Inside the head (Zeee 50C, XT60 according to the preliminary design)', '—'),
    ('5 V step-down (Raspberry Pi) and UBEC (servos)', 'One of the two outputs 5 V (Justo)',
     'Voltage of each one. The servo torque is only specified at 6 V'),
    ('2 ball casters under the head', 'Needed for crawling; not final', 'Diameter and position'),
    ('Bearing kit, cable kit', '—', 'What the bearings are for'),
    ('OAK-D Lite (future)', 'Stair and obstacle detection', '—'),
]

LATERAL = """<div class="phase"><h3>F0 · Sideways crawl (top view)</h3>
<img src="{fig_dir}/top.svg" style="width:55%; display:block; margin:0 auto">
<ul><li>Hip abduction moves the feet to one side; when pushing, the casters let the
head move sideways. It is used to avoid the obstacle in test 2.</li></ul></div>"""

ROSI_TASK = [
    '«Edit the head CAD so that it has a couple of tiny bumps on that face of the head [the front face, the '
    'one touching the riser] to reduce the contact surface and the friction and make it easier to lift the '
    'head in contact. Also, the openings in the head should be moved to the opposite face.»',
    '«Add the holes for the head lid, a wall to hold the upper screws of the femur servo and the design of '
    'the lid itself.»',
]


def geometry_table():
    rows = []
    for d, cdx in ((1.5, 3.0), (1.0, 3.0), (1.0, 1.0), (0.5, 3.0), (0.0, 3.0)):
        g = climb_geometry(d / 2, cdx)
        if g['hip_max'] is None:
            rows.append((d, cdx, g['h_req'], g['margin'], '—', 'does not reach the height'))
            continue
        ok = 'yes' if g['rear_margin'] >= 0 else 'no'
        rows.append((d, cdx, g['h_req'], g['margin'], f"{g['rear_margin']:+.1f}", ok))
    out = ['<table><tr><th>Caster Ø</th><th>casters at ±x from the centre</th><th>required hip '
           'height</th><th>leg margin</th><th>rear caster margin</th><th>fully supported?</th></tr>']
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
        geom = (f"With the current assumptions (Ø {2 * CR:.1f} cm casters) the leg <b>does not reach</b>: the "
                f"hip needs {G['h_req']:.2f} cm and the leg is {LEG:.1f} cm long, so it is "
                f"{-G['margin'] * 10:.1f} mm short.")
    elif G['rear_margin'] < 0:
        geom = (f"With the current assumptions (Ø {2 * CR:.1f} cm, ±{CASTER_DX:.0f} cm), the rear caster is "
                f"≈ {-G['rear_margin']:.1f} cm short of resting on the tread.")
    else:
        geom = f"With the current assumptions there is a margin of ≈ {G['rear_margin']:.1f} cm."
    return f'''<!DOCTYPE html><html lang="en"><head><meta charset="utf-8">
<title>Calleja - context document</title><style>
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

<h1>Calleja (stair_climber): context document</h1>
<div class="sub">Version {VERSION} · Repo: <code>github.com/JustoDario/stair_climber</code> ·
Spokesperson: Justo Valverde</div>
<div class="box"><b>What it is for:</b> give it to your AI agent (or read it yourselves) before working
on the project. The source of truth is the repo's <code>CLAUDE.md</code> and <code>CONTRIBUTING.md</code>;
this document adds the detailed description of how the robot moves and climbs. Notation: data marked as
<i>assumed</i> or <i>estimate</i> is not measured. For any question about the design, <b>ask
Justo</b>.</div>

<h2>1. Project</h2>
<p>Stair-climbing robot for the Mechatronics course (URJC). Ground locomotion <b>without wheels</b> and a
self-designed structure. Dates: <b>rehearsal on 16 December 2026</b> and <b>official demo on 21 December
2026</b>.</p>
<table><tr><th>Test</th><th>What is asked</th><th>Time</th><th>Grade</th></tr>
<tr><td>1. Climbing steps</td><td>At least one step of the indoor staircase of Lab III (Fuenlabrada),
measured riser of 17.8 cm on average (the first one, 17.9 cm), 29.8 cm tread, 11 steps; climbing more and
stability are valued</td><td>≤ 1 min/step</td><td>20 %</td></tr>
<tr><td>2. Avoidance and autonomy</td><td>From 20 cm from the riser, avoid an obstacle and detect the
riser autonomously</td><td>≤ 1 min</td><td>20 %</td></tr></table>
<p><b>Constraints</b> (if one is broken, the maximum grade is 50 %): 25 × 25 × 25 cm envelope;
rechargeable batteries, no cables; own structure with technical justification; start/stop button or
wireless interface (visual elements are valued). The rest of the grade is the manuals and technical
report, which can be the repo (20 %), the defence (20 %), the self-assessment (10 %; ≥ 250 characters per
member, or the whole group gets a 1) and the questions (10 %).</p>

<h2>2. Team rules (summary of CONTRIBUTING.md)</h2>
<ul>
<li>Branches + Pull Request with green CI and review by another member. No direct push to
<code>main</code>.</li>
<li><b>AI agents are not listed as authors or collaborators</b>: no <code>Co-Authored-By</code>
and no "Generated with…". CI rejects it. Agents do not commit or push unless you ask them to.</li>
<li>Every significant change is documented in the corresponding README, and each person logs their work
in <code>docs/contribuciones.md</code>.</li>
<li>A single copy of the model (<code>stair_climber_description</code>). Every physical parameter states its
origin (measured / datasheet / estimated). Same joint and topic names in simulation and on the real robot.</li>
<li>Do not make up data: if one is missing, ask.</li>
</ul>

<h2>3. Robot and hardware</h2>
<p><b>Architecture:</b> a <b>head</b> (body, <code>base_link</code>) that holds the battery, the Raspberry Pi
and the electronics, and <b>two legs</b> hinged at its back, outside it. Each leg has 3 servos:
<b>hip</b> (abduction, moves the leg sideways), <b>femur</b> (flexion) and <b>tibia</b> (flexion). The tibia
servo sits at the top, next to the femur one, on the structure the femur moves. From there it drives the
tibia through a <b>bar linkage</b> that copies its rotation. If the femur moves and the tibia servo does
not, the tibia follows the femur.</p>
<p><b>Dimensions:</b> head 10.7 × 15.5 × 5.3 cm (URDF); femur ≈ 11.6 cm axis to axis (URDF); tibia 120 mm
from its axis (Justo). The femur axis is ≈ 3.6 cm behind the centre of the head (≈ 1.7 cm from its back
face). <b>Estimated total mass ≈ {M_TOTAL} kg</b> (team preliminary design; the assembled robot still has to
be weighed). The robot is printed but not yet assembled.</p>
<table><tr><th>Component</th><th>Data</th><th>To be confirmed</th></tr>{hw}</table>

<h2 class="pb">4. Locomotion: crawling and climbing one step</h2>
<div class="box"><b>General idea:</b> controlling a biped that walks balancing is too complex, so Calleja
<b>crawls</b>. The head rests on the floor on ball casters (no driven wheels) and the legs take pushing
steps without worrying about stability. To climb, the head touches the riser, the legs stretch and the
head goes up leaning on the wall until it passes the edge; then it drops onto the tread, the weight goes
to the head and the legs are tucked behind to crawl again.
<br><br>Side view to scale, in cm. The robot moves to the right and the riser is at x = 0. The head is
blue (yellow = front face), the legs orange (● femur axis and knee, ■ foot) and the casters black.
Arrows: green = push, red = weight, purple = reactions, dark grey = motion. Only one leg is drawn. Caster
diameter and position: <i>assumed</i> (Ø {2 * CR:.1f} cm, at ±{CASTER_DX:.0f} cm from the centre).</div>
{''.join(ph)}
<h2 class="pb">5. Feasibility checks (estimates, to be validated in simulation)</h2>
<h3>Geometry of F2-F4</h3>
<p>For the casters to pass over {RISER:g} cm, the femur axis has to rise to {RISER:g} + caster Ø + 4.24 cm
(axis height above the base of the head, from the CAD), and the leg is {LEG:.1f} cm long. Then, with the
feet on the lower floor, the hip can only move a little towards the tread. {geom} The result is <b>very
sensitive</b> to the size and position of the casters:</p>
{geometry_table()}
<div class="warn"><b>Conclusion:</b> with the CAD measurements the margin is a few millimetres. Ø 1.5 cm
casters do not make it; they need to be very low (or recessed into the head) and close to the centre.
Otherwise the design has to change (for example, slightly longer legs within the 25 cm, or letting the head
tilt when cresting). The casters must be chosen with this calculation in mind and checked in simulation
(and on the real robot) as soon as their dimensions are known. The calculation assumes a horizontal head
and the leg as 2 straight segments. The script recomputes the table when the parameters change.</div>
<h3>Servo torque</h3>
<img class="fig" src="{fig_dir}/torque.svg" style="width:62%">
<p>If each leg carries m·g/2, the horizontal distance between a joint and the foot cannot exceed
τ / (m·g/2). With τ = {TAU:.2f} N·m (at 6 V) and {M_TOTAL} kg, the limit is ≈ {dmax:.1f} cm. Also, the femur
servo holds the head cantilevered, because its centre of mass is ahead of the axis. For example, 0.4 kg
5 cm ahead means ≈ 0.1 N·m per servo (≈ 36 %). At 5 V the torque is lower (the datasheet does not give it),
so the servos should be powered at 6 V. Also, the 180° range of each servo limits the poses: the blue lines
in the original sketch are a freehand estimate of those limits.</p>
<h3>25 cm envelope</h3>
<p>Standing up in F3, the robot is ≈ 24-25 cm tall. When crawling, head plus legs can exceed 25 cm in
length. It has to be confirmed whether the envelope is only measured in the start position.</p>

<div class="phase"><h2>6. Software plan (current phase: simulation)</h2>
<p>Stack: Ubuntu 24.04, ROS 2 Jazzy, Gazebo Harmonic, <code>gz_ros2_control</code> (no MoveIt). Nodes in
C++; Python only for launch files. Milestones: <b>M1</b> <code>stair_climber_description</code> package (xacro,
inertials, real limits, simple collisions) → <b>M2</b> Gazebo + position controllers → <b>M3</b> world with
staircase, obstacle and ultrasonic sensor → <b>M4</b> crawl and climb (phases F0-F6) → <b>M5</b> autonomous
state machine. Then, the PCA9685 hardware interface on the Raspberry Pi, with the same joints and
controllers. The simulation goes <b>in parallel</b> with the assembly, without blocking it.</p></div>
<p>For the simulation: casters as spheres with almost zero friction; the bumps on the front face with low
friction; the feet with high friction. Servos with a position interface and the torque/speed of the real
servo.</p>
<p><b>Status (v0.1 of the packages):</b> <code>ros2 launch stair_climber_bringup simulation.launch.py</code>
opens Gazebo with the staircase and the robot, and leaves <code>joint_state_broadcaster</code> and
<code>legs_controller</code> active. The inertial of <code>left_femur_link</code>, the servo torque and
speed, the mesh paths and the orientation of <code>base_link</code> (REP-103) are already fixed, and the
assumed casters have been added. The limits and zero of each joint are already defined in the model (to be
checked with the servos mounted) and the hip servo is fixed to the head. Still pending: the tibia servo
(44 g), the battery and the electronics, simplified collisions, reviewing the Phobos inertias and the
ultrasonic sensor. Details in each package README and in <code>CLAUDE.md</code>.</p>

<h2>7. Pending tasks</h2>
<div class="box"><b>Head CAD · Owner: Rosi</b> (Justo's text, translated):
<ul>{rosi}</ul>
<b>Questions: ask Justo.</b></div>
<ul>
<li>Measure the real servo speed and weigh the assembled robot.</li>
<li>Define the ball casters (diameter and position) with the table in section 5.</li>
<li>Confirm the voltage of the UBEC and the step-down, the ultrasonic sensor model and the servo board.</li>
<li>Find out what the obstacle will be like.</li>
<li>Tune the crawl gait on the real robot (in simulation it already crawls with both legs at once; see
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
    page = os.path.join(tmp, 'context.html')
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
