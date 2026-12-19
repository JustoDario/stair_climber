"""Agujeros circulares de un STL: corta en planos perpendiculares a cada eje y junta los círculos interiores.
Uso: agujeros.py pieza.stl  -> JSON en stdout: [{eje, centro(mm), diametro, profundidad, pasante}]"""
import json, sys
import numpy as np, trimesh
m = trimesh.load(sys.argv[1], force='mesh')
res = []
for ax in range(3):
    lo, hi = m.bounds[0][ax], m.bounds[1][ax]
    paso = 0.25
    zs = np.arange(lo + paso / 2, hi, paso)
    hits = []
    for z in zs:
        o = np.zeros(3); o[ax] = z; n = np.zeros(3); n[ax] = 1
        s = m.section(plane_origin=o, plane_normal=n)
        if s is None: continue
        p, T = s.to_2D()
        for poly in p.polygons_full:
            for it in poly.interiors:
                P = trimesh.path.polygons.Polygon(it)
                r = np.sqrt(P.area / np.pi)
                # circular: perímetro ~ 2πr
                if abs(P.length - 2 * np.pi * r) / (2 * np.pi * r) > 0.06 or r > 8: continue
                c = (T @ np.array([*P.centroid.coords[0], 0, 1]))[:3]
                hits.append((z, c, 2 * r))
    # agrupar por centro (en las otras dos coordenadas) y diámetro
    grupos = []
    for z, c, d in hits:
        k = [i for i in range(3) if i != ax]
        for g in grupos:
            if np.linalg.norm(g['c'][k] - c[k]) < 0.6 and abs(g['d'] - d) < 0.35:
                g['z'].append(z); break
        else:
            grupos.append({'c': c, 'd': d, 'z': [z]})
    for g in grupos:
        prof = (max(g['z']) - min(g['z'])) + paso
        pas = min(g['z']) - lo < 0.6 and hi - max(g['z']) < 0.6
        if prof < 0.9: continue
        res.append({'eje': 'xyz'[ax], 'centro': [round(v, 1) for v in g['c']], 'diametro': round(g['d'], 2),
                    'profundidad': round(prof, 1), 'pasante': bool(pas)})
print(json.dumps(res))
