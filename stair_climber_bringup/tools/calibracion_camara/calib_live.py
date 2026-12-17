"""Calibración de la cámara del robot, en directo desde el portátil.

Lee las imágenes que manda la Pi (run_stream.sh por SSH), busca el tablero (8 x 6 esquinas), guarda las que
están en una posición distinta de las ya guardadas y enseña una ventana con la imagen, las esquinas y lo que falta.

    python3 calib_live.py intrinsecos [objetivo]

Tecla q o Esc: terminar.
"""
import os
import struct
import subprocess
import sys

import cv2
import numpy as np

# Pi por SSH (Tailscale: docs/red_pi) y carpeta de estas herramientas en la Pi; se cambian con variables de entorno.
PI = os.environ.get('CALLEJA_SSH', 'root@calleja')
STREAM = os.environ.get('CALLEJA_TOOLS', '~/calleja_ws/src/stair_climber/stair_climber_bringup/tools/calibracion_camara') \
    + '/run_stream.sh'
PATTERN = (8, 6)
OUT = sys.argv[1] if len(sys.argv) > 1 else 'intrinsecos'
GOAL = int(sys.argv[2]) if len(sys.argv) > 2 else 40
ZONES = ['arriba-izq', 'arriba', 'arriba-der', 'izq', 'centro', 'der', 'abajo-izq', 'abajo', 'abajo-der']

os.makedirs(OUT, exist_ok=True)
proc = subprocess.Popen(['ssh', '-o', 'BatchMode=yes', PI, STREAM], stdout=subprocess.PIPE)
saved, zones, sizes, tilted = [], [0] * 9, [0, 0, 0], 0
print('Conectando con la cámara de la Pi (tarda unos 30 s)...', flush=True)


def read_exact(n):
    buf = b''
    while len(buf) < n:
        chunk = proc.stdout.read(n - len(buf))
        if not chunk:
            return None
        buf += chunk
    return buf


try:
    while True:
        head = read_exact(4)
        if head is None:
            print('La Pi ha cerrado la conexión.')
            break
        img = cv2.imdecode(np.frombuffer(read_exact(struct.unpack('>I', head)[0]), np.uint8), cv2.IMREAD_COLOR)
        H, W = img.shape[:2]
        gray = cv2.cvtColor(img, cv2.COLOR_BGR2GRAY)
        ok, c = cv2.findChessboardCorners(gray, PATTERN, cv2.CALIB_CB_ADAPTIVE_THRESH | cv2.CALIB_CB_NORMALIZE_IMAGE
                                          | cv2.CALIB_CB_FAST_CHECK)
        view = img.copy()
        msg = 'no veo el tablero entero'
        colour = (0, 0, 255)
        if ok:
            c = cv2.cornerSubPix(gray, c, (5, 5), (-1, -1),
                                 (cv2.TERM_CRITERIA_EPS + cv2.TERM_CRITERIA_MAX_ITER, 30, 0.01))
            p = c.reshape(-1, 2)
            cx, cy = p.mean(0)
            w, w2, h = np.linalg.norm(p[7] - p[0]), np.linalg.norm(p[47] - p[40]), np.linalg.norm(p[40] - p[0])
            h2 = np.linalg.norm(p[47] - p[7])
            size = np.sqrt(w * h) / W
            skew = abs(w - w2) / max(w, w2) + abs(h - h2) / max(h, h2)
            new = all(not (abs(cx - a) < 40 and abs(cy - b) < 40 and abs(size - s) < 0.06 and abs(skew - k) < 0.08)
                      for a, b, s, k in saved)
            sharp = cv2.Laplacian(gray, cv2.CV_64F).var() > 40   # descarta imágenes movidas
            if new and sharp:
                cv2.imwrite(os.path.join(OUT, 'img_%03d.png' % len(saved)), img)
                saved.append((cx, cy, size, skew))
                zones[min(2, int(3 * cy / H)) * 3 + min(2, int(3 * cx / W))] += 1
                sizes[0 if size < 0.25 else 1 if size < 0.4 else 2] += 1
                tilted += skew > 0.15
                msg, colour = 'GUARDADA %d' % len(saved), (0, 200, 0)
            else:
                msg, colour = ('ya tengo una parecida: muevela' if sharp else 'movida: quieta un momento'), (0, 200, 255)
            cv2.drawChessboardCorners(view, PATTERN, c, True)
        falta = [z for z, n in zip(ZONES, zones) if n == 0]
        dist = [d for d, n in zip(['mas lejos', 'distancia media', 'mas cerca'], sizes) if n < 3]
        lines = ['%d/%d  %s' % (len(saved), GOAL, msg),
                 'zonas sin cubrir: ' + (', '.join(falta) or 'ninguna'),
                 'falta: ' + (', '.join(dist + (['mas inclinada'] if tilted < 8 else [])) or 'nada')]
        for i, t in enumerate(lines):
            cv2.putText(view, t, (8, 22 + 22 * i), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (0, 0, 0), 4)
            cv2.putText(view, t, (8, 22 + 22 * i), cv2.FONT_HERSHEY_SIMPLEX, 0.6, colour if i == 0 else (255, 255, 255), 1)
        for k in range(1, 3):   # rejilla de zonas
            cv2.line(view, (k * W // 3, 0), (k * W // 3, H), (120, 120, 120), 1)
            cv2.line(view, (0, k * H // 3), (W, k * H // 3), (120, 120, 120), 1)
        cv2.imshow('Calibracion camara Calleja', cv2.resize(view, (960, 720)))
        if msg.startswith('GUARDADA'):
            print(' | '.join(lines), flush=True)
        if len(saved) >= GOAL and not falta and not dist and tilted >= 8:
            print('LISTO: %d imagenes en %s' % (len(saved), OUT), flush=True)
            break
        if cv2.waitKey(1) & 0xFF in (ord('q'), 27):
            break
finally:
    proc.terminate()
    try:
        proc.wait(timeout=10)
    except subprocess.TimeoutExpired:
        proc.kill()
    cv2.destroyAllWindows()
    print('%d imagenes guardadas en %s' % (len(saved), OUT))
