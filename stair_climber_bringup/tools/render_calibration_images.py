#!/usr/bin/env python3
"""Images of the servo calibration GUI (servo_calibration.launch.py), rendered from the URDF meshes.

For each of the 6 leg joints, with every other joint at 90 deg (pi/2, the mounting pose):
  <joint>_mount.png  the joint at 90 deg: how the robot must look after mounting the horn
  <joint>_dir.png    the joint at 90 deg + dir_deg (grey: 90 deg) and an arrow: direction of an increasing angle
  <joint>_range.png  the joint at its lower and upper URDF limits (or limit_margin_deg inside, 0 by default)
Each image has a 3D view and a view along the joint axis (from behind the robot for the hips, from the side of the
leg for the femur and tibia). It also writes poses.yaml with the angles used, which the GUI reads, so the GUI moves
the servos exactly to the poses of the images.

Run it again after changing a mesh, a joint origin or a limit:
  python3 src/stair_climber/stair_climber_bringup/tools/render_calibration_images.py      (workspace sourced)
Needs numpy, matplotlib, pyyaml and xacro. Uses the mesh/FK code of stair_climber_description/tools/envelope.
"""
import argparse, importlib.util, math, subprocess, tempfile
from pathlib import Path
import numpy as np
import yaml

BRINGUP = Path(__file__).resolve().parents[1]
REPO = BRINGUP.parent
_spec = importlib.util.spec_from_file_location(
    'envelope_video', REPO / 'stair_climber_description' / 'tools' / 'envelope' / 'envelope_video.py')
ev = importlib.util.module_from_spec(_spec); _spec.loader.exec_module(ev)

JOINTS = ['left_hip_joint', 'left_femur_joint', 'left_tibia_joint',
          'right_hip_joint', 'right_femur_joint', 'right_tibia_joint']
NAMES = {'hip': 'cadera (coxa)', 'femur': 'fémur', 'tibia': 'tibia'}
REF = math.pi / 2
BODY, HIGH, GHOST, INK, PAPER, ARROW = (np.array([0.62, 0.62, 0.64]), np.array([0.95, 0.45, 0.05]),
                                        (0.55, 0.55, 0.6, 0.25), '#202020', '#ffffff', '#0060d0')
LIGHT = np.array([0.4, -0.5, 0.75]) / np.linalg.norm([0.4, -0.5, 0.75])


def subtree(J, joint):
    """Links moved by a joint (its child and everything below)."""
    out, todo = set(), [J[joint]['child']]
    while todo:
        l = todo.pop(); out.add(l)
        todo += [v['child'] for v in J.values() if v['parent'] == l]
    return out


def shade(tris, base):
    n = np.cross(tris[:, 1] - tris[:, 0], tris[:, 2] - tris[:, 0])
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    return np.clip(base * (0.45 + 0.55 * np.abs(n @ LIGHT))[:, None], 0, 1)


def scene(J, dec, q, moving, hide=()):
    tris, cols = [], []
    for l, tr in dec.items():
        if l in hide:
            continue
        T = ev.fk(J, l, q); w = np.einsum('ij,nkj->nki', T[:3, :3], tr) + T[:3, 3] * 1000
        tris.append(w); cols.append(shade(w, HIGH if l in moving else BODY))
    return np.vstack(tris), np.vstack(cols)


def axis_frame(J, joint, q):
    T = ev.fk(J, J[joint]['child'], q)
    return T[:3, 3] * 1000, T[:3, :3] @ J[joint]['axis']


def rot(axis, th):
    K = np.array([[0, -axis[2], axis[1]], [axis[2], 0, -axis[0]], [-axis[1], axis[0], 0]])
    return np.eye(3) + math.sin(th) * K + (1 - math.cos(th)) * K @ K


def arc(J, joint, q_from, q_to, ref_pts, radius=80.0):
    """3D points of an arc around the joint axis from q_from to q_to, on the side of the moving links."""
    q = dict(ref_pts); q[joint] = q_from
    o, a = axis_frame(J, joint, q)
    c = ref_pts['_centroid'] - o; v = c - (c @ a) * a
    v = v / max(np.linalg.norm(v), 1e-9) * radius
    return np.array([o + rot(a, t) @ v for t in np.linspace(0.0, q_to - q_from, 40)])


def other_leg(dec, joint):
    """In the side views (femur, tibia) the other leg would hide this one."""
    other = 'right_' if joint.startswith('left_') else 'left_'
    return set() if 'hip' in joint else {l for l in dec if l.startswith(other)}


def view_basis(joint):
    d = np.array([1.0, 0, 0]) if 'hip' in joint else (np.array([0, -1.0, 0]) if 'left' in joint else np.array([0, 1.0, 0]))
    up = np.array([0, 0, 1.0]); right = np.cross(d, up)
    return d, right, up


def draw(fig, rect3d, rect2d, J, dec, joint, q, moving, ghost_q=None, arc_pts=None, label=''):
    from mpl_toolkits.mplot3d.art3d import Poly3DCollection
    from matplotlib.collections import PolyCollection
    tris, cols = scene(J, dec, q, moving)
    ax = fig.add_axes(rect3d, projection='3d', facecolor=PAPER); ax.set_axis_off()
    ax.add_collection3d(Poly3DCollection(tris, facecolors=cols, edgecolors='none'))
    c = (tris.reshape(-1, 3).min(0) + tris.reshape(-1, 3).max(0)) / 2; r = 150
    ax.set_xlim(c[0] - r, c[0] + r); ax.set_ylim(c[1] - r, c[1] + r); ax.set_zlim(c[2] - r, c[2] + r)
    ax.set_box_aspect((1, 1, 1))
    ax.view_init(elev=25, azim=(-140 if 'left' in joint else 140) if 'hip' not in joint else 200)
    if arc_pts is not None:
        ax.plot(*arc_pts.T, color=ARROW, lw=4)
    d, right, up = view_basis(joint)
    hide = other_leg(dec, joint); tris, cols = scene(J, dec, q, moving, hide)
    a2 = fig.add_axes(rect2d, facecolor=PAPER); a2.set_aspect('equal'); a2.axis('off')
    if ghost_q is not None:
        gt, _ = scene(J, dec, ghost_q, moving, hide)
        a2.add_collection(PolyCollection(np.stack([gt @ right, gt @ up], axis=2), facecolors=[GHOST], edgecolors='none'))
    order = np.argsort(-(tris @ d).mean(1))
    a2.add_collection(PolyCollection(np.stack([tris[order] @ right, tris[order] @ up], axis=2),
                                     facecolors=cols[order], edgecolors='none'))
    if arc_pts is not None:
        p = np.stack([arc_pts @ right, arc_pts @ up], axis=1)
        a2.plot(p[:-3, 0], p[:-3, 1], color=ARROW, lw=4)
        a2.annotate('', xy=p[-1], xytext=p[-4], arrowprops=dict(arrowstyle='-|>', color=ARROW, lw=3, mutation_scale=30))
    pts = np.stack([tris.reshape(-1, 3) @ right, tris.reshape(-1, 3) @ up], axis=1)
    m = (pts.min(0) + pts.max(0)) / 2; h = max(pts.max(0) - pts.min(0)) / 2 + 30
    a2.set_xlim(m[0] - h, m[0] + h); a2.set_ylim(m[1] - h, m[1] + h)
    view = 'desde detrás del robot' if 'hip' in joint else f"desde el lado {'izquierdo' if 'left' in joint else 'derecho'}"
    a2.set_title(f'{label}\nvista a lo largo del eje, {view}', color=INK, fontsize=11)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--out', default=str(BRINGUP / 'calibration' / 'images'))
    ap.add_argument('--dir-deg', type=float, default=25.0, help='direction test: degrees from 90 (at most)')
    ap.add_argument('--limit-margin-deg', type=float, default=0.0, help='travel test: degrees inside the URDF limits (0: exactly the limits)')
    a = ap.parse_args()
    import matplotlib; matplotlib.use('Agg')
    import matplotlib.pyplot as plt
    urdf = tempfile.mktemp(suffix='.urdf')
    subprocess.run(['xacro', str(REPO / 'stair_climber_description' / 'robots' / 'stair_climber.urdf.xacro'),
                    '-o', urdf], check=True)
    root, J = ev.load_urdf(urdf)
    links = [l.get('name') for l in root.findall('link')]
    full = {l: t for l in links if (t := ev.link_tris(root, l)) is not None}
    dec = {l: ev.decimate(t, 3.0) for l, t in full.items()}
    out = Path(a.out); out.mkdir(parents=True, exist_ok=True)
    ref_q = {j: REF for j in JOINTS}
    margin = math.radians(a.limit_margin_deg)
    poses = {'reference_rad': REF, 'joints': {}}
    for joint in JOINTS:
        lo, hi = J[joint]['lim']
        moving = subtree(J, joint)
        dir_rad = min(math.radians(a.dir_deg), REF - lo - margin, hi - REF - margin)
        lo_t, hi_t = lo + margin, hi - margin
        poses['joints'][joint] = {'direction_test_rad': round(dir_rad, 4), 'travel_lower_rad': round(lo_t, 4),
                                  'travel_upper_rad': round(hi_t, 4), 'urdf_limits_rad': [lo, hi]}
        part = NAMES[joint.split('_')[1]]; side = 'izquierda' if 'left' in joint else 'derecha'
        title = f'{joint}  ({part} {side})'
        # centroid of the moving links at the reference pose (side of the arc)
        mv = np.vstack([np.einsum('ij,nkj->nki', ev.fk(J, l, ref_q)[:3, :3], dec[l]) + ev.fk(J, l, ref_q)[:3, 3] * 1000
                        for l in moving if l in dec]).reshape(-1, 3).mean(0)
        refc = dict(ref_q); refc['_centroid'] = mv

        fig = plt.figure(figsize=(10, 5), dpi=90, facecolor=PAPER)
        fig.text(0.02, 0.93, f'{title}: 90°', fontsize=15, color=INK, weight='bold')
        fig.text(0.02, 0.88, 'Todos los servos a 90°. En naranja, lo que mueve este joint.', fontsize=11, color=INK)
        draw(fig, [0.0, 0.0, 0.52, 0.86], [0.52, 0.04, 0.46, 0.78], J, dec, joint, ref_q, moving, label='90°')
        fig.savefig(out / f'{joint}_mount.png', facecolor=PAPER); plt.close(fig)

        q = dict(ref_q); q[joint] = REF + dir_rad
        pts = arc(J, joint, REF, REF + dir_rad, refc)
        fig = plt.figure(figsize=(10, 5), dpi=90, facecolor=PAPER)
        fig.text(0.02, 0.93, f'{title}: 90° → {math.degrees(REF + dir_rad):.0f}°', fontsize=15, color=INK, weight='bold')
        fig.text(0.02, 0.88, 'Sentido en el que debe girar al aumentar el ángulo (flecha azul; en gris, 90°).',
                 fontsize=11, color=INK)
        draw(fig, [0.0, 0.0, 0.52, 0.86], [0.52, 0.04, 0.46, 0.78], J, dec, joint, q, moving, ghost_q=ref_q,
             arc_pts=pts, label=f'{math.degrees(REF + dir_rad):.0f}°')
        fig.savefig(out / f'{joint}_dir.png', facecolor=PAPER); plt.close(fig)

        fig = plt.figure(figsize=(10, 5), dpi=90, facecolor=PAPER)
        fig.text(0.02, 0.93, f'{title}: recorrido {math.degrees(lo_t):.0f}° ↔ {math.degrees(hi_t):.0f}°', fontsize=15,
                 color=INK, weight='bold')
        margin_txt = f', {a.limit_margin_deg:.0f}° por dentro' if a.limit_margin_deg > 0 else ' (hasta el límite)'
        fig.text(0.02, 0.88, f'Límites del URDF {math.degrees(lo):.0f}°-{math.degrees(hi):.0f}°{margin_txt}. '
                 'En gris, 90°.', fontsize=11, color=INK)
        for k, t in enumerate((lo_t, hi_t)):
            q = dict(ref_q); q[joint] = t
            ax_r = [0.02 + 0.49 * k, 0.04, 0.46, 0.78]
            # only the view along the axis (it shows the direction without ambiguity)
            from matplotlib.collections import PolyCollection
            d, right, up = view_basis(joint)
            hide = other_leg(dec, joint)
            tris, cols = scene(J, dec, q, moving, hide); gt, _ = scene(J, dec, ref_q, moving, hide)
            a2 = fig.add_axes(ax_r, facecolor=PAPER); a2.set_aspect('equal'); a2.axis('off')
            a2.add_collection(PolyCollection(np.stack([gt @ right, gt @ up], axis=2), facecolors=[GHOST], edgecolors='none'))
            order = np.argsort(-(tris @ d).mean(1))
            a2.add_collection(PolyCollection(np.stack([tris[order] @ right, tris[order] @ up], axis=2),
                                             facecolors=cols[order], edgecolors='none'))
            p3 = arc(J, joint, REF, t, refc); p = np.stack([p3 @ right, p3 @ up], axis=1)
            a2.plot(p[:-3, 0], p[:-3, 1], color=ARROW, lw=4)
            a2.annotate('', xy=p[-1], xytext=p[-4], arrowprops=dict(arrowstyle='-|>', color=ARROW, lw=3, mutation_scale=30))
            allp = np.vstack([np.stack([tris.reshape(-1, 3) @ right, tris.reshape(-1, 3) @ up], 1),
                              np.stack([gt.reshape(-1, 3) @ right, gt.reshape(-1, 3) @ up], 1)])
            m = (allp.min(0) + allp.max(0)) / 2; h = max(allp.max(0) - allp.min(0)) / 2 + 30
            a2.set_xlim(m[0] - h, m[0] + h); a2.set_ylim(m[1] - h, m[1] + h)
            a2.set_title(f"{'mínimo' if k == 0 else 'máximo'}: {math.degrees(t):.0f}°", color=INK, fontsize=12)
        fig.savefig(out / f'{joint}_range.png', facecolor=PAPER); plt.close(fig)
        print(joint, poses['joints'][joint])
    with open(out / 'poses.yaml', 'w') as f:
        f.write('# Written by tools/render_calibration_images.py: angles of the images, read by servo_calibration.\n')
        yaml.safe_dump(poses, f, sort_keys=False)


if __name__ == '__main__':
    main()
