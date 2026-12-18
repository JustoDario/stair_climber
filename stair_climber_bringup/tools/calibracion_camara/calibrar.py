"""Intrínsecos y distorsión (plumb_bob) a partir de las imágenes de calib_live.py.

    python3 calibrar.py intrinsecos

Escribe intrinsecos.npz (para postura_live.py) y rpi_camera_v13.yaml (camera_info para camera_ros, que se copia a
stair_climber_bringup/config/camera_info/). Las imágenes con un error de reproyección > 3 veces la mediana se quitan.
"""
import glob
import sys

import cv2
import numpy as np

PATTERN = (8, 6)
files = sorted(glob.glob(sys.argv[1] + '/img_*.png'))
objp = np.zeros((48, 3), np.float32)
objp[:, :2] = np.mgrid[0:8, 0:6].T.reshape(-1, 2)   # en cuadros: el tamaño no afecta a los intrínsecos
obj, img, names = [], [], []
for f in files:
    g = cv2.imread(f, 0)
    ok, c = cv2.findChessboardCorners(g, PATTERN, cv2.CALIB_CB_ADAPTIVE_THRESH | cv2.CALIB_CB_NORMALIZE_IMAGE)
    if not ok:
        continue
    c = cv2.cornerSubPix(g, c, (5, 5), (-1, -1), (cv2.TERM_CRITERIA_EPS + cv2.TERM_CRITERIA_MAX_ITER, 50, 0.001))
    obj.append(objp); img.append(c); names.append(f)
size = g.shape[::-1]


def calib(o, i):
    rms, K, D, rv, tv = cv2.calibrateCamera(o, i, size, None, None)
    errs = []
    for k in range(len(o)):
        p, _ = cv2.projectPoints(o[k], rv[k], tv[k], K, D)
        errs.append(np.sqrt(np.mean(np.sum((p - i[k]) ** 2, axis=2))))
    return rms, K, D, np.array(errs)


rms, K, D, errs = calib(obj, img)
print('todas: %d imágenes, RMS %.3f px, peor %.2f px (%s)' % (len(obj), rms, errs.max(), names[errs.argmax()]))
keep = errs < max(3 * np.median(errs), 0.5)
if not keep.all():
    print('fuera:', [n for n, k in zip(names, keep) if not k])
    rms, K, D, errs = calib([o for o, k in zip(obj, keep) if k], [i for i, k in zip(img, keep) if k])
print('final: %d imágenes, RMS %.3f px' % (len(errs), rms))
print('fx %.1f fy %.1f cx %.1f cy %.1f' % (K[0, 0], K[1, 1], K[0, 2], K[1, 2]))
print('D (k1 k2 p1 p2 k3):', np.round(D.ravel(), 4).tolist())
print('FoV horizontal %.2f°, vertical %.2f°' % (2 * np.degrees(np.arctan(size[0] / 2 / K[0, 0])),
                                                2 * np.degrees(np.arctan(size[1] / 2 / K[1, 1]))))
# Cuánto mueve la distorsión un punto en el borde y en la esquina
for name, pt in [('borde derecho', (639, 240)), ('esquina', (639, 479))]:
    u = cv2.undistortPoints(np.array([[pt]], np.float32), K, D, P=K).ravel()
    ang_d = np.degrees(np.arctan((pt[0] - K[0, 2]) / K[0, 0]))
    ang_u = np.degrees(np.arctan((u[0] - K[0, 2]) / K[0, 0]))
    print('%s: %.1f px sin distorsión -> %.1f px; ángulo horizontal %.2f° frente a %.2f° ignorándola'
          % (name, pt[0], u[0], ang_u, ang_d))
np.savez('intrinsecos.npz', K=K, D=D, rms=rms, size=size)

# camera_info para camera_ros. projection_matrix: la de la imagen rectificada (image_proc), alpha = 0.
P, _ = cv2.getOptimalNewCameraMatrix(K, D, size, 0)
fmt = lambda v: ', '.join('%.5f' % x if abs(x) < 1 else '%.2f' % x for x in v)
with open('rpi_camera_v13.yaml', 'w') as f:
    f.write('image_width: %d\nimage_height: %d\ncamera_name: rpi_camera_v13\n' % size)
    f.write('camera_matrix:\n  rows: 3\n  cols: 3\n  data: [%s]\n' % fmt(K.ravel()))
    f.write('distortion_model: plumb_bob\ndistortion_coefficients:\n  rows: 1\n  cols: 5\n  data: [%s]\n' % fmt(D.ravel()))
    f.write('rectification_matrix:\n  rows: 3\n  cols: 3\n  data: [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0]\n')
    f.write('projection_matrix:\n  rows: 3\n  cols: 4\n  data: [%s]\n' % fmt(np.hstack([P, np.zeros((3, 1))]).ravel()))
print('escrito intrinsecos.npz y rpi_camera_v13.yaml (añade arriba un comentario con la fecha y las condiciones)')
