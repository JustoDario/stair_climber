#!/usr/bin/env python3
"""Envelope check of Calleja against the 25 x 25 x 25 cm cube, as a "Vitruvian" video.

Renders the robot (visual meshes of the URDF + forward kinematics) inside a 250 mm cube fixed to base_link, sweeps
every joint through its URDF limits and paints in red every triangle that is outside the cube. A side panel shows
the joint angles, the bounding box, how far the robot sticks out of each face and the % of frames fully inside.

Modes:
  plegado   folded pose -> walking standby -> joint sweeps -> walking gait -> climb_178 emote -> folded.
            Cube centred on the folded pose, its bottom on the bottom plane of the head.
  erguido   standing at maximum height (feet lifting the body), 5 s, then joint sweeps and 8 random configurations.
            Cube straight, its bottom on the floor (feet).
  diagonal  same sequence as "erguido", cube turned about the vertical axis (robot in diagonal): the yaw and the
            horizontal position are chosen to maximise the frames fully inside, with the standing pose inside.

Usage (workspace sourced, so that xacro can resolve the package):
  python3 envelope_video.py diagonal calleja_envelope_diagonal.mp4 [--np 8]
Needs numpy, scipy, matplotlib, pyyaml and ffmpeg. Self-collisions and collisions with the floor are not checked.
"""
import argparse, math, os, re, shutil, subprocess, sys, tempfile, xml.etree.ElementTree as ET
from multiprocessing import Pool
from pathlib import Path
import numpy as np
import yaml

PKG = Path(__file__).resolve().parents[2]                       # stair_climber_description
REPO = PKG.parent
MESH = PKG / 'meshes' / 'dae'
LOCO = REPO / 'stair_climber_locomotion' / 'config'
EDGE = 250.0
PI = math.pi
G = {}                                                          # state shared with the worker processes (fork)

# ---------------- URDF, meshes and kinematics ----------------

def rpy(r, p, y):
    cr, sr, cp, sp, cy, sy = np.cos(r), np.sin(r), np.cos(p), np.sin(p), np.cos(y), np.sin(y)
    return np.array([[cy * cp, cy * sp * sr - sy * cr, cy * sp * cr + sy * sr],
                     [sy * cp, sy * sp * sr + cy * cr, sy * sp * cr - cy * sr],
                     [-sp, cp * sr, cp * cr]])

def origin_T(el):
    T = np.eye(4); o = el.find('origin')
    if o is not None:
        T[:3, :3] = rpy(*map(float, o.get('rpy', '0 0 0').split())); T[:3, 3] = list(map(float, o.get('xyz', '0 0 0').split()))
    return T

def load_urdf(path):
    root = ET.parse(path).getroot(); J = {}
    for j in root.findall('joint'):
        a = j.find('axis'); l = j.find('limit')
        J[j.get('name')] = dict(parent=j.find('parent').get('link'), child=j.find('child').get('link'), T=origin_T(j),
                                type=j.get('type'),
                                axis=np.array(list(map(float, a.get('xyz').split()))) if a is not None else None,
                                lim=(float(l.get('lower')), float(l.get('upper'))) if l is not None else None)
    return root, J

def fk(J, link, q):
    by_child = {v['child']: (k, v) for k, v in J.items()}; T = np.eye(4)
    while link in by_child:
        name, j = by_child[link]; R = np.eye(4)
        if j['type'] == 'revolute':
            ax = j['axis']; th = q.get(name, 0.0)
            K = np.array([[0, -ax[2], ax[1]], [ax[2], 0, -ax[0]], [-ax[1], ax[0], 0]])
            R[:3, :3] = np.eye(3) + np.sin(th) * K + (1 - np.cos(th)) * K @ K
        T = j['T'] @ R @ T; link = j['parent']
    return T

def dae_tris(path):
    t = open(path).read()
    P = np.array(re.search(r'positions-array" count="\d+">([^<]*)<', t).group(1).split(), float).reshape(-1, 3)
    out = []
    for m in re.finditer(r'<(triangles|polylist)([^>]*)>(.*?)</\1>', t, re.S):
        body = m.group(3); inputs = re.findall(r'<input semantic="(\w+)"[^>]*offset="(\d+)"', body)
        stride = max(int(o) for _, o in inputs) + 1; vo = [int(o) for s, o in inputs if s == 'VERTEX'][0]
        out.append(np.array(re.search(r'<p>([^<]*)</p>', body).group(1).split(), int).reshape(-1, stride)[:, vo].reshape(-1, 3))
    mats = re.findall(r'<matrix[^>]*>([^<]*)</matrix>', t)
    M = np.array(mats[0].split(), float).reshape(4, 4) if mats else np.eye(4)
    return ((M[:3, :3] @ P.T).T + M[:3, 3])[np.vstack(out)]

def link_tris(root, link):
    l = [x for x in root.findall('link') if x.get('name') == link][0]; out = []
    for v in l.findall('visual'):
        g = v.find('geometry/mesh')
        if g is None: continue
        tr = dae_tris(MESH / g.get('filename').split('/')[-1])
        sc = g.get('scale'); tr = tr * (np.array(list(map(float, sc.split()))) if sc else 1)
        T = origin_T(v); out.append(np.einsum('ij,nkj->nki', T[:3, :3], tr) + T[:3, 3])
    return np.vstack(out) * 1000 if out else None

def decimate(tr, cell=2.5):
    """Vertex clustering, only for drawing (the checks use the full meshes)."""
    v = tr.reshape(-1, 3); _, inv = np.unique(np.round(v / cell).astype(np.int64), axis=0, return_inverse=True)
    inv = inv.reshape(-1, 3); ok = (inv[:, 0] != inv[:, 1]) & (inv[:, 1] != inv[:, 2]) & (inv[:, 0] != inv[:, 2])
    _, keep = np.unique(np.sort(inv[ok], axis=1), axis=0, return_index=True)
    reps = np.zeros((inv.max() + 1, 3)); np.add.at(reps, inv.ravel(), v)
    reps /= np.maximum(np.bincount(inv.ravel(), minlength=len(reps)), 1)[:, None]
    return reps[inv[ok][keep]]

# Leg IK: Python port of stair_climber_locomotion/src/stair_climber_leg_ik.cpp, parameters from the locomotion YAML.
IKP = yaml.safe_load(open(LOCO / 'stair_climber_locomotion.yaml'))['/**']['ros__parameters']['ik']
JN = {leg: [f'{leg}_hip_joint', f'{leg}_femur_joint', f'{leg}_tibia_joint'] for leg in ('left', 'right')}

def wrap(a):
    while a >= 1.5 * PI: a -= 2 * PI
    while a < -0.5 * PI: a += 2 * PI
    return a

def ik_leg(leg, x, y, z):
    g = IKP[leg]; d = g['lateral_offset_mm']; r = math.hypot(y, z)
    if r < abs(d): return None
    gamma = -math.acos(d / r) - math.atan2(z, y); pz = y * math.sin(gamma) + z * math.cos(gamma)
    u = x - g['femur_pivot_mm'][0]; w = pz - g['femur_pivot_mm'][1]; L1, L2 = g['femur_length_mm'], g['tibia_length_mm']
    c = (u * u + w * w - L1 * L1 - L2 * L2) / (2 * L1 * L2)
    if abs(c) > 1 + 1e-6: return None
    knee = g['knee_sign'] * math.acos(max(-1, min(1, c)))
    fd = math.atan2(w, u) - math.atan2(L2 * math.sin(knee), L1 + L2 * math.cos(knee))
    q = [wrap(PI / 2 - g['hip_sign'] * gamma), wrap((fd - g['femur_zero_rad']) * g['femur_sign']),
         wrap((knee - g['tibia_zero_rad']) * g['tibia_sign'])]
    if any(not (G['lim'][j][0] - 1e-3 <= a <= G['lim'][j][1] + 1e-3) for j, a in zip(JN[leg], q)): return None
    return dict(zip(JN[leg], q))

def ik(feet):
    q = {}
    for leg, p in feet.items():
        s = ik_leg(leg, *p)
        if s is None: raise ValueError(f'no IK within limits for {leg} {p}')
        q.update(s)
    return q

def mirror(l3):   # left (hip, femur, tibia) -> both legs (convention A: q_right = pi - q_left)
    return {**dict(zip(JN['left'], l3)), **dict(zip(JN['right'], [PI - a for a in l3]))}

def placed(q, src):
    out = []
    for l, tr in src.items():
        T = fk(G['J'], l, q); out.append(np.einsum('ij,nkj->nki', T[:3, :3], tr) + T[:3, 3] * 1000)
    return np.vstack(out)

def verts(q): return placed(q, G['full']).reshape(-1, 3)

# ---------------- sequences ----------------

def build_seq(mode):
    seq = []
    def hold(q, sec, cap): seq.extend([(q, cap)] * int(sec * 15))
    def move(qa, qb, sec, cap):
        n = int(sec * 15)
        for i in range(1, n + 1):
            s = 0.5 - 0.5 * math.cos(PI * i / n); seq.append(({k: qa[k] + s * (qb[k] - qa[k]) for k in qa}, cap))
    def sweeps(ref):
        for k, name in enumerate(('coxa (hip)', 'fémur', 'tibia')):
            lim = G['lim'][JN['left'][k]]; base = [ref[j] for j in JN['left']]; cap = f'Barrido de la {name} por todo su rango (las dos piernas, en espejo)'
            a = list(base); a[k] = lim[0]; b = list(base); b[k] = lim[1]
            move(ref, mirror(a), 2.0, cap); move(mirror(a), mirror(b), 3.5, cap); move(mirror(b), ref, 2.0, cap)
    if mode == 'plegado':
        fold, rest = G['fold'], G['walk']
        hold(fold, 2.0, 'Postura plegada'); move(fold, rest, 2.5, 'Desplegar hasta la postura de reposo / marcha')
        hold(rest, 1.5, 'Postura de reposo / marcha (standby del YAML de locomoción)'); sweeps(rest)
        cap = 'Marcha (avanzar), parámetros "forward" del YAML de locomoción'
        mv = G['loco']['movement']['forward']; sb = G['loco']['leg']
        L, h, df = mv['step_length_mm'], mv['step_height_mm'], mv['duty_factor']; n = int(15 / mv['frequency_hz'] * 1.5)
        for _ in range(3):
            for i in range(n):
                ph = i / n
                if ph < df: dx, dz = L / 2 - L * ph / df, 0.0
                else: u = (ph - df) / (1 - df); dx, dz = -L / 2 + L * u, h * math.sin(PI * u)
                seq.append((ik({leg: (sb[leg]['standby_mm'][0] + dx, sb[leg]['standby_mm'][1], sb[leg]['standby_mm'][2] + dz)
                                for leg in ('left', 'right')}), cap))
        E = yaml.safe_load(open(LOCO / 'stair_climber_emotes.yaml'))['emotes'].get('climb_178')
        if E:
            cap = 'Subida de un peldaño (emote climb_178, sin la aproximación), x6'
            pts = [p for p in E['points'] if p['time_s'] >= 38.4][::4]   # skip the approach (16 walking cycles)
            qs = [ik({'left': tuple(p['positions_mm'][:3]), 'right': tuple(p['positions_mm'][3:])}) for p in pts]
            move(seq[-1][0], qs[0], 1.0, cap); seq.extend((q, cap) for q in qs)
        move(seq[-1][0], fold, 2.5, 'Volver a la postura plegada'); hold(fold, 1.5, 'Postura plegada')
    else:
        ref = G['stand']; cap0 = 'Postura de referencia: erguido a su máxima altura, los pies lo levantan del suelo'
        hold(ref, 5.0, cap0); sweeps(ref)
        rng = np.random.default_rng(7); last = ref
        for c in range(8):
            sym = c % 2 == 0; q = {j: rng.uniform(*G['lim'][j]) for leg in JN for j in JN[leg]}
            if sym: q = mirror([q[j] for j in JN['left']])
            cap = f"Configuración {c + 1} de 8 ({'simétrica' if sym else 'asimétrica'}, ángulos al azar dentro de los límites)"
            move(last, q, 2.0, cap); hold(q, 0.8, cap); last = q
        move(last, ref, 2.5, 'Vuelta a la postura de referencia'); hold(ref, 1.5, cap0)
    return seq

def standing_pose():
    """Feet straight down, coxa closed: the deepest foot (within the joint limits) over a grid of x."""
    best = None
    for x in np.arange(-140, 81, 5.0):
        for z in np.arange(-260, -60, 1.0):
            try: q = ik({'left': (x, IKP['left']['lateral_offset_mm'], z), 'right': (x, IKP['right']['lateral_offset_mm'], z)})
            except ValueError: continue
            low = verts(q)[:, 2].min()
            if best is None or low < best[0]: best = (low, q)
            break
    return best[1]

# ---------------- cube placement ----------------

def place_cube(mode, seq):
    R = np.eye(3)
    if mode == 'plegado':
        v = verts(G['fold']); lo, hi = v.min(0), v.max(0)
        return R, np.array([(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, lo[2] + EDGE / 2])
    v = verts(G['stand']); lo, hi = v.min(0), v.max(0)
    print(f'standing reference pose: {hi[0] - lo[0]:.0f} x {hi[1] - lo[1]:.0f} x {hi[2] - lo[2]:.0f} mm (x y z, base_link axes)',
          flush=True)
    if mode == 'erguido':
        return R, np.array([(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, lo[2] + EDGE / 2])
    # diagonal: hull of every frame, yaw 0-90 deg in 1 deg steps, centre on a 1 mm grid, cube bottom on the floor
    from scipy.spatial import ConvexHull
    with Pool(G['np']) as p: H = p.map(_hull, range(len(seq)), chunksize=8)
    allp = np.vstack(H); idx = np.cumsum([0] + [len(h) for h in H])[:-1]; floor = lo[2]; best = None
    for yaw in np.radians(np.arange(0, 90.5, 1.0)):
        Rz = np.array([[math.cos(yaw), -math.sin(yaw), 0], [math.sin(yaw), math.cos(yaw), 0], [0, 0, 1]])
        p = allp @ Rz; mn = np.minimum.reduceat(p, idx); mx = np.maximum.reduceat(p, idx)
        if (mx[0] - mn[0] > EDGE).any(): continue                     # the standing pose must fit
        cz = floor + EDGE / 2; ok = (mx[:, 2] <= cz + EDGE / 2 + 0.5) & (mn[:, 2] >= cz - EDGE / 2 - 0.5)
        a = mx[:, :2] - EDGE / 2; b = mn[:, :2] + EDGE / 2               # feasible centre per frame
        ok &= (a <= b).all(1)
        o = a[0] - 0.0; ia = np.ceil(a - o).astype(int); ib = np.floor(b - o).astype(int) + 1
        lo_c, hi_c = ia[0], ib[0]                                       # keep the standing pose inside
        ia = np.clip(ia, lo_c, hi_c); ib = np.clip(ib, lo_c, hi_c); ok &= (ib > ia).all(1)
        n = hi_c - lo_c + 1; D = np.zeros((n[0] + 1, n[1] + 1), int)
        for k in np.where(ok)[0]:
            (x0, y0), (x1, y1) = ia[k] - lo_c, ib[k] - lo_c
            D[x0, y0] += 1; D[x1, y0] -= 1; D[x0, y1] -= 1; D[x1, y1] += 1
        C = D.cumsum(0).cumsum(1); k = np.unravel_index(C.argmax(), C.shape)
        if best is None or C[k] > best[0]:
            best = (C[k], Rz, np.array([o[0] + lo_c[0] + k[0], o[1] + lo_c[1] + k[1], cz]))
    if best is None:   # no yaw keeps the standing pose inside (e.g. taller than the cube): show it at 45 deg
        yaw = math.radians(45); Rz = np.array([[math.cos(yaw), -math.sin(yaw), 0], [math.sin(yaw), math.cos(yaw), 0], [0, 0, 1]])
        p = v @ Rz; c = (p.min(0) + p.max(0)) / 2
        print('diagonal: WARNING the standing pose does not fit the cube at any yaw; cube at 45 deg, centred on it',
              flush=True)
        return Rz, np.array([c[0], c[1], floor + EDGE / 2])
    print(f'diagonal: yaw {math.degrees(math.atan2(best[1][1, 0], best[1][0, 0])):.0f} deg', flush=True)
    return best[1], best[2]

def _hull(i):
    from scipy.spatial import ConvexHull
    v = verts(G['seq'][i][0]); return v[ConvexHull(v).vertices]

def _inside(i):
    v = verts(G['seq'][i][0]) @ G['R']
    return bool(((v >= G['C0'] - 0.5) & (v <= G['C1'] + 0.5)).all())

# ---------------- drawing ----------------

PAPER, INK, OUTC = '#f1e2bd', '#5a3d1e', '#c0150c'
RED, BODY = np.array([0.82, 0.08, 0.05]), np.array([0.56, 0.49, 0.40])
LIGHT = np.array([0.4, -0.5, 0.75]) / np.linalg.norm([0.4, -0.5, 0.75])

def frame(i):
    import matplotlib; matplotlib.use('Agg')
    import matplotlib.pyplot as plt
    from mpl_toolkits.mplot3d.art3d import Poly3DCollection
    from matplotlib.collections import PolyCollection
    from matplotlib.patches import Circle, Rectangle
    q, cap = G['seq'][i]; R, C0, C1 = G['R'], G['C0'], G['C1']
    D = placed(q, G['dec']) @ R; F = verts(q) @ R
    out = ((D < C0 - 0.5) | (D > C1 + 0.5)).any(axis=2).any(axis=1)
    nrm = np.cross(D[:, 1] - D[:, 0], D[:, 2] - D[:, 0]); nrm /= np.maximum(np.linalg.norm(nrm, axis=1, keepdims=True), 1e-9)
    col = np.clip(np.where(out[:, None], RED, BODY) * (0.45 + 0.55 * np.abs(nrm @ LIGHT))[:, None], 0, 1)
    sides = G['sides']
    prot = {name: max(0.0, float((F[:, ax] - C1[ax]).max() if s > 0 else (C0[ax] - F[:, ax]).max())) for name, ax, s in sides}
    size = F.max(0) - F.min(0)
    fig = plt.figure(figsize=(12.8, 7.2), dpi=100, facecolor=PAPER)
    ax = fig.add_axes([-0.04, 0.03, 0.66, 0.92], projection='3d', facecolor=PAPER); ax.set_axis_off()
    ax.add_collection3d(Poly3DCollection(D, facecolors=col, edgecolors='none', linewidths=0))
    c = [np.array([x, y, z]) for x in (C0[0], C1[0]) for y in (C0[1], C1[1]) for z in (C0[2], C1[2])]
    for a_, b_ in [(a_, b_) for k_, a_ in enumerate(c) for b_ in c[k_ + 1:] if np.isclose(np.abs(a_ - b_), 0).sum() == 2]:
        ax.plot(*zip(a_, b_), color=INK, lw=1.1)
    ctr = (C0 + C1) / 2; r = EDGE / 2 + 25
    ax.set_xlim(ctr[0] - r, ctr[0] + r); ax.set_ylim(ctr[1] - r, ctr[1] + r); ax.set_zlim(ctr[2] - r, ctr[2] + r)
    ax.set_box_aspect((1, 1, 1)); ax.view_init(elev=22, azim=-58)
    for k, (title, h, v, d, flip) in enumerate(G['views']):
        a2 = fig.add_axes([0.585, 0.665 - k * 0.305, 0.2, 0.285], facecolor=PAPER); a2.set_aspect('equal'); a2.axis('off')
        order = np.argsort(D[:, :, d].mean(1))
        poly = D[order][:, :, [h, v]].copy()
        if flip < 0: poly[:, :, 0] *= -1
        a2.add_collection(PolyCollection(poly, facecolors=col[order], edgecolors='none'))
        x0, x1 = (C0[h], C1[h]) if flip > 0 else (-C1[h], -C0[h])
        a2.add_patch(Rectangle((x0, C0[v]), EDGE, EDGE, fill=False, ec=INK, lw=1.0))
        if v == 2 and G['floor']: a2.plot([x0 - 75, x1 + 75], [C0[v], C0[v]], color=INK, lw=0.8, ls=(0, (4, 3)))
        if k == 0: a2.add_patch(Circle(((x0 + x1) / 2, C0[v] + EDGE / 2), EDGE / 2 * math.sqrt(2), fill=False, ec=INK, lw=0.6, alpha=0.6))
        a2.set_xlim(x0 - 75, x1 + 75); a2.set_ylim(C0[v] - 75, C0[v] + EDGE + 75); a2.set_title(title, color=INK, fontsize=9, fontfamily='serif')
    fig.text(0.02, 0.95, 'Calleja dentro de un cubo de 250 mm', color=INK, fontsize=20, fontfamily='serif', style='italic')
    fig.text(0.02, 0.905, cap, color=INK, fontsize=12, fontfamily='serif')
    tx, y = 0.79, 0.88
    def t(s, **kw):
        nonlocal y; fig.text(tx, y, s, **{'color': INK, 'fontsize': 10, 'family': 'monospace', **kw}); y -= 0.03
    t('Articulaciones (rad)', fontsize=11, family='serif', weight='bold'); y -= 0.005
    for leg in ('left', 'right'): t(f"{'izq' if leg == 'left' else 'der'}: " + '  '.join(f'{q[j]:5.2f}' for j in JN[leg]))
    t('        coxa fémur tibia', fontsize=8, alpha=0.7); y -= 0.02
    t('Caja envolvente (mm)', fontsize=11, family='serif', weight='bold'); y -= 0.005
    for lab, s in zip(G['axis_names'], size): t(f'{lab}: {s:6.1f}', color=OUTC if s > EDGE else INK)
    y -= 0.02; t('Fuera del cubo (mm)', fontsize=11, family='serif', weight='bold'); y -= 0.005
    outs = [(n, v_) for n, v_ in prot.items() if v_ > 0.5]
    for n, v_ in outs: t(f'{n:9s} {v_:6.1f}', color=OUTC)
    if not outs: t('nada: dentro', color='#2f6b2a', fontsize=11, weight='bold')
    k = sum(G['inside'][:i + 1]); y -= 0.02
    t('Dentro del cubo', fontsize=11, family='serif', weight='bold'); y -= 0.005
    t(f'{k}/{i + 1} fotogramas ({100 * k / (i + 1):.1f} %)'); t(f"total: {100 * sum(G['inside']) / len(G['inside']):.1f} %")
    fig.text(0.02, 0.02, G['note'] + ' Mallas visuales del URDF + FK; la protrusión se mide con la malla completa. En rojo: '
             'triángulos fuera del cubo. No comprueba colisiones entre piezas ni con el suelo.', color=INK, fontsize=8,
             fontfamily='serif', wrap=True)
    fig.savefig(f"{G['dir']}/f{i:05d}.png", facecolor=PAPER); plt.close(fig)

# ---------------- main ----------------

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('mode', choices=['plegado', 'erguido', 'diagonal']); ap.add_argument('out', help='output .mp4')
    ap.add_argument('--urdf', help='URDF file (default: xacro of robots/stair_climber.urdf.xacro)')
    ap.add_argument('--np', type=int, default=max(1, (os.cpu_count() or 2) - 2), help='worker processes')
    ap.add_argument('--fold', type=float, nargs=3, default=[0.2, 2.0, 2.30472],
                    help='folded pose of the left leg (hip femur tibia, rad); the right one is mirrored. Default: the '
                         'most compact folded pose found for the long tibia + normal sock (222 x 214 x 122 mm)')
    a = ap.parse_args()
    urdf = a.urdf
    if not urdf:
        urdf = tempfile.mktemp(suffix='.urdf')
        subprocess.run(['xacro', str(PKG / 'robots' / 'stair_climber.urdf.xacro'), '-o', urdf], check=True)
    root, J = load_urdf(urdf)
    G.update(J=J, np=a.np, lim={k: v['lim'] for k, v in J.items() if v['type'] == 'revolute'})
    links = [l.get('name') for l in root.findall('link')]
    G['full'] = {l: tr for l in links if (tr := link_tris(root, l)) is not None}
    G['dec'] = {l: (decimate(tr) if len(tr) > 3000 else tr) for l, tr in G['full'].items()}
    G['loco'] = yaml.safe_load(open(LOCO / 'stair_climber_locomotion.yaml'))['/**']['ros__parameters']
    G['fold'] = mirror(a.fold)
    G['walk'] = ik({leg: tuple(G['loco']['leg'][leg]['standby_mm']) for leg in ('left', 'right')})
    if a.mode != 'plegado': G['stand'] = standing_pose()
    G['seq'] = build_seq(a.mode)
    R, c = place_cube(a.mode, G['seq'])
    G.update(R=R, C0=c - EDGE / 2, C1=c + EDGE / 2, floor=a.mode != 'plegado')
    if a.mode == 'diagonal':
        G['sides'] = [('cara -x', 0, -1), ('cara +x', 0, 1), ('cara -y', 1, -1), ('cara +y', 1, 1), ('abajo', 2, -1), ('arriba', 2, 1)]
        G['views'] = [('Alzado (cara +x del cubo)', 1, 2, 0, -1), ('Perfil (cara +y del cubo)', 0, 2, 1, 1), ('Planta (desde arriba)', 0, 1, 2, 1)]
        G['axis_names'] = ('cubo x ', 'cubo y ', 'cubo z ')
        G['note'] = 'Cubo solidario a base_link, girado en vertical (robot en diagonal) para maximizar los fotogramas dentro; base en el suelo.'
    else:
        G['sides'] = [('detrás', 0, -1), ('delante', 0, 1), ('derecha', 1, -1), ('izquierda', 1, 1), ('abajo', 2, -1), ('arriba', 2, 1)]
        G['views'] = [('Alzado frontal (desde delante)', 1, 2, 0, -1), ('Perfil izquierdo (delante a la derecha)', 0, 2, 1, 1),
                      ('Planta (desde arriba, delante a la derecha)', 0, 1, 2, 1)]
        G['axis_names'] = ('largo x', 'ancho y', 'alto z ')
        G['note'] = ('Cubo solidario a base_link: base en el plano inferior de la cabeza, centrado en la postura plegada.' if a.mode == 'plegado'
                     else 'Cubo solidario a base_link: base en el suelo (los pies en la postura de referencia), centrado en ella.')
    with Pool(a.np) as p: G['inside'] = p.map(_inside, range(len(G['seq'])), chunksize=8)
    G['dir'] = tempfile.mkdtemp(prefix='calleja_envelope_')
    print(f"{a.mode}: {len(G['seq'])} frames, {100 * sum(G['inside']) / len(G['inside']):.1f} % inside", flush=True)
    with Pool(a.np) as p: p.map(frame, range(len(G['seq'])), chunksize=4)
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-framerate', '15', '-i', f"{G['dir']}/f%05d.png", '-c:v', 'libx264',
                    '-preset', 'slow', '-crf', '24', '-pix_fmt', 'yuv420p', a.out], check=True)
    segs = {}
    for (q, cap), ins in zip(G['seq'], G['inside']): segs.setdefault(cap, []).append(ins)
    for cap, v in segs.items(): print(f'  {100 * sum(v) / len(v):5.1f} %  {cap}')
    shutil.rmtree(G['dir'], ignore_errors=True)
    if not a.urdf: os.remove(urdf)
    print('video:', a.out)

if __name__ == '__main__':
    main()
