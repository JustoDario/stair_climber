"""URDF -> JSON con la matriz mundo de cada malla visual, en una postura dada.
Uso: python3 fk.py calleja.urdf meshes_dir out.json [joint=valor ...]"""
import json
import math
import sys
import xml.etree.ElementTree as ET

import numpy as np


def rpy(r, p, y):
    cr, sr, cp, sp, cy, sy = math.cos(r), math.sin(r), math.cos(p), math.sin(p), math.cos(y), math.sin(y)
    return np.array([[cy * cp, cy * sp * sr - sy * cr, cy * sp * cr + sy * sr],
                     [sy * cp, sy * sp * sr + cy * cr, sy * sp * cr - cy * sr],
                     [-sp, cp * sr, cp * cr]])


def origin(el):
    T = np.eye(4)
    if el is None:
        return T
    xyz = [float(v) for v in el.get('xyz', '0 0 0').split()]
    r = [float(v) for v in el.get('rpy', '0 0 0').split()]
    T[:3, :3] = rpy(*r)
    T[:3, 3] = xyz
    return T


def axis_angle(ax, q):
    ax = np.array(ax) / np.linalg.norm(ax)
    K = np.array([[0, -ax[2], ax[1]], [ax[2], 0, -ax[0]], [-ax[1], ax[0], 0]])
    T = np.eye(4)
    T[:3, :3] = np.eye(3) + math.sin(q) * K + (1 - math.cos(q)) * K @ K
    return T


root = ET.parse(sys.argv[1]).getroot()
mdir, out = sys.argv[2], sys.argv[3]
q = {}
for ji in root.iter('joint'):
    pass
# initial values from ros2_control
for j in root.iter('joint'):
    for p in j.findall('state_interface/param') + j.findall('command_interface/param'):
        if p.get('name') == 'initial_value':
            q[j.get('name')] = float(p.text)
for a in sys.argv[4:]:
    k, v = a.split('=')
    q[k] = float(v)

joints = [j for j in root.findall('joint')]
child_of = {j.find('child').get('link'): j for j in joints}
links = {l.get('name'): l for l in root.findall('link')}
W = {}


def world(name):
    if name in W:
        return W[name]
    j = child_of.get(name)
    if j is None:
        W[name] = np.eye(4)
        return W[name]
    T = world(j.find('parent').get('link')) @ origin(j.find('origin'))
    if j.get('type') in ('revolute', 'continuous'):
        ax = [float(v) for v in j.find('axis').get('xyz').split()]
        T = T @ axis_angle(ax, q.get(j.get('name'), 0.0))
    W[name] = T
    return T


items = []
for name, l in links.items():
    for v in l.findall('visual'):
        m = v.find('geometry/mesh')
        if m is None:
            continue
        fn = m.get('filename').split('/')[-1]
        s = [float(x) for x in m.get('scale', '1 1 1').split()]
        T = world(name) @ origin(v.find('origin'))
        items.append({'link': name, 'mesh': f'{mdir}/{fn}', 'scale': s, 'matrix': T.tolist()})

# ---- bar linkage (no están en el URDF: no se puede modelar la transmisión). Paralelogramo:
# un extremo en el pivote de la tibia (P_B) y el otro en P_A = O_femur + (P_B - O_tibia): paralela al fémur.
BARRAS = {  # lado: (malla, pivote del lado del horn, pivote del lado de la tibia) en mm, coordenadas de la malla
    'left': ('left_bar_linkage001.dae', (-52.27, 21.38, 0), (54.16, -22.19, 0)),
    'right': ('right_bar_linkage.dae', (48.84, 28.34, 0), (-50.65, -29.34, 0)),
}
PIN_TIBIA = {'left': (25.7, 4.0, -7.0), 'right': (3.6, 25.0, 7.0)}  # agujero de Ø 3 de la tibia (mm, malla)
for lado, (malla, a_l, b_l) in BARRAS.items():
    tib = next(i for i in items if i['link'] == f'{lado}_tibia_link' and 'tibia' in i['mesh'])
    Mt = np.array(tib['matrix'])
    PB = (Mt @ np.array([*np.array(PIN_TIBIA[lado]) / 1000, 1]))[:3]
    Of, Ot = world(f'{lado}_femur_link')[:3, 3], world(f'{lado}_tibia_link')[:3, 3]
    PA = Of + (PB - Ot)
    ax = world(f'{lado}_tibia_link')[:3, :3] @ np.array([float(v) for v in child_of[f'{lado}_tibia_link'].find('axis').get('xyz').split()])
    a_l, b_l = np.array(a_l) / 1000, np.array(b_l) / 1000
    def base(e1, e3):
        e1 = e1 / np.linalg.norm(e1); e3 = e3 - e1 * (e3 @ e1); e3 /= np.linalg.norm(e3)
        return np.column_stack([e1, np.cross(e3, e1), e3])
    mejor = None
    for sgn in (1, -1):
        R = base(PB - PA, sgn * ax) @ base(b_l - a_l, np.array([0, 0, 1.0])).T
        t = PA - R @ a_l
        # la barra curvada se separa del fémur: su centro debe quedar del lado de (P_B - O_tibia)
        c = R @ np.zeros(3) + t
        score = (c - (PA + PB) / 2) @ (PB - Ot)
        if mejor is None or score > mejor[0]:
            mejor = (score, R, t)
    T = np.eye(4); T[:3, :3], T[:3, 3] = mejor[1], mejor[2]
    items.append({'link': f'{lado}_bar_linkage', 'mesh': f'{mdir}/{malla}', 'scale': [1, 1, 1], 'matrix': T.tolist()})
    print(lado, 'barra: |PA-PB| = %.1f mm (malla %.1f)' % (np.linalg.norm(PA - PB) * 1000, np.linalg.norm(b_l - a_l) * 1000))
json.dump({'q': q, 'items': items}, open(out, 'w'), indent=1)
print(len(items), 'mallas;', {k: round(v, 3) for k, v in q.items()})
