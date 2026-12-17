"""Postura del robot sobre el suelo, medida con el tablero (8 x 6 esquinas) tumbado en el suelo delante del robot.

Con los intrínsecos calibrados (intrinsecos.npz), solvePnP da la pose de la cámara respecto al tablero. Con la
posición de la cámara en base_link (CAD, sensors.urdf.xacro) se pasa a los parámetros de stair_climber_vision:
base.height (altura de base_link sobre el suelo) y base.pitch (> 0 = morro abajo), base.roll.

    python3 postura_live.py <lado del cuadro en mm> <grosor de la tablet en mm> [nombre]
    python3 postura_live.py <lado del cuadro en mm> v<altura en mm> [nombre]
      tablero VERTICAL (apoyado en una contrahuella, apaisado): <altura> = del suelo al borde de abajo del tablero
      (los cuadros, sin el margen blanco). Para cámaras muy bajas, que ven el suelo demasiado de canto.

Solo cuenta las imágenes con el robot quieto, y escribe en la terminal cada cambio de postura (para ver en cuál deja
el robot cada movimiento: postura.sh avanzar / retroceder / emote). Separa sola las dos posturas por el signo de la inclinación (morro abajo = base.*, morro arriba = alt_posture.*) y
promedia las últimas 20 detecciones de cada una: basta con balancear el robot con la mano de una a otra.
Tecla q o Esc para terminar y guardar el resultado en <nombre>.txt.
"""
import os
import struct
import subprocess
import sys
import time

import cv2
import numpy as np

# Pi por SSH (Tailscale: docs/red_pi) y carpeta de estas herramientas en la Pi; se cambian con variables de entorno.
PI = os.environ.get('CALLEJA_SSH', 'root@calleja')
STREAM = os.environ.get('CALLEJA_TOOLS', '~/calleja_ws/src/stair_climber/stair_climber_bringup/tools/calibracion_camara') \
    + '/run_stream.sh'
GUI = not os.environ.get('NO_GUI')   # NO_GUI=1: sin ventana; terminar con Ctrl-C (SIGINT)
PATTERN = (8, 6)
SQ = float(sys.argv[1]) / 1000.0
VERTICAL = sys.argv[2].startswith('v')
THICK = float(sys.argv[2].lstrip('v')) / 1000.0   # vertical: altura del borde de abajo del tablero
NAME = sys.argv[3] if len(sys.argv) > 3 else 'postura'
CAM_IN_BASE = np.array([0.03933, 0.00012, 0.01846])   # camera_link en base_link: x adelante, z arriba (CAD)

cal = np.load('intrinsecos.npz')
K, D = cal['K'], cal['D']
objp = np.zeros((48, 3), np.float64)
objp[:, :2] = np.mgrid[0:8, 0:6].T.reshape(-1, 2) * SQ
# Óptico (z adelante, x derecha, y abajo) -> camera_link (x adelante, y izquierda, z arriba)
R_LINK_OPT = np.array([[0, 0, 1], [-1, 0, 0], [0, -1, 0]], float)

proc = subprocess.Popen(['ssh', '-o', 'BatchMode=yes', PI, STREAM], stdout=subprocess.PIPE)
hist = {'abajo': [], 'arriba': []}
prev, last_key = None, None
frames = 0
print('Conectando con la cámara de la Pi (tarda unos 30 s)...', flush=True)


def read_exact(n):
    buf = b''
    while len(buf) < n:
        chunk = proc.stdout.read(n - len(buf))
        if not chunk:
            return None
        buf += chunk
    return buf


def posture(rvec, tvec):
    """Altura, pitch y roll de base_link respecto al suelo a partir de la pose del tablero en la cámara."""
    R_opt_board, _ = cv2.Rodrigues(rvec)
    p0 = tvec.ravel()
    if VERTICAL:
        # Tablero vertical y apaisado: "arriba" es el eje de las filas (y del tablero) que apunta hacia arriba en la
        # imagen (-y del óptico). La fila de esquinas más baja está un cuadro por encima del borde del tablero.
        n = R_opt_board[:, 1]
        if n[1] > 0:
            n = -n
        pts = (R_opt_board @ objp.T).T + p0
        cam_h = THICK + SQ - (pts @ n).min()
    else:
        # Normal del tablero en el óptico: z del tablero. Puede apuntar hacia el suelo o hacia arriba; la queremos
        # apuntando hacia la cámara (arriba, porque la cámara está encima del suelo).
        n = R_opt_board[:, 2]
        if n @ (-p0) < 0:
            n = -n
        cam_h = abs(n @ p0) + THICK              # altura de la cámara sobre el suelo
    up_link = R_LINK_OPT @ n                      # "arriba" del mundo visto desde camera_link
    # camera_link tiene la misma orientación que base_link (CAD): el pitch/roll de base_link sale de up_link.
    # Mismo convenio que stair_climber_vision (inPosture): R_level = Ry(pitch) Rx(roll);
    # "arriba" en base = R^T z = (-sin p, sin r cos p, cos r cos p)
    pitch = np.arctan2(-up_link[0], np.hypot(up_link[1], up_link[2]))  # > 0: el morro apunta hacia abajo
    roll = np.arctan2(up_link[1], up_link[2])
    # Altura del origen de base_link: la cámara está en CAM_IN_BASE dentro de base_link.
    Rb = cv2.Rodrigues(np.array([0.0, pitch, 0.0]))[0] @ cv2.Rodrigues(np.array([roll, 0.0, 0.0]))[0]
    base_h = cam_h - (Rb @ CAM_IN_BASE)[2]
    return base_h, pitch, roll, cam_h


try:
    while True:
        head = read_exact(4)
        if head is None:
            break
        img = cv2.imdecode(np.frombuffer(read_exact(struct.unpack('>I', head)[0]), np.uint8), cv2.IMREAD_COLOR)
        gray = cv2.cvtColor(img, cv2.COLOR_BGR2GRAY)
        ok, c = cv2.findChessboardCorners(gray, PATTERN, cv2.CALIB_CB_ADAPTIVE_THRESH | cv2.CALIB_CB_NORMALIZE_IMAGE)
        view = img.copy()
        if ok:
            c = cv2.cornerSubPix(gray, c, (5, 5), (-1, -1),
                                 (cv2.TERM_CRITERIA_EPS + cv2.TERM_CRITERIA_MAX_ITER, 50, 0.001))
            okp, rvec, tvec = cv2.solvePnP(objp, c, K, D, flags=cv2.SOLVEPNP_ITERATIVE)
            proj, _ = cv2.projectPoints(objp, rvec, tvec, K, D)
            err = np.sqrt(np.mean(np.sum((proj - c) ** 2, axis=2)))
            m = posture(rvec, tvec) + (err, np.linalg.norm(tvec))
            key = 'abajo' if m[1] > 0 else 'arriba'
            # Solo con el robot quieto: igual que la detección anterior (1.5 mm y 0.3 grados)
            still = prev is not None and abs(m[0] - prev[0]) < 0.0015 and abs(m[1] - prev[1]) < np.radians(0.3)
            prev = m
            if still:
                if key != last_key:
                    print('[%s] postura: morro %s (height %.1f mm, pitch %.1f deg)'
                          % (time.strftime('%H:%M:%S'), key, m[0] * 1000, np.degrees(m[1])), flush=True)
                    last_key = key
                hist[key] = (hist[key] + [m])[-20:]
            cv2.drawChessboardCorners(view, PATTERN, c, True)
        lines = [] if ok else ['no veo el tablero entero']
        for key, par in (('abajo', 'base'), ('arriba', 'alt_posture')):
            if hist[key]:
                a = np.array(hist[key])
                m, sd = a.mean(0), a.std(0)
                lines.append('morro %s (%s) n=%d: height %.1f mm (+-%.1f), pitch %.2f deg (+-%.2f), roll %.1f deg, '
                             'tablero a %.3f m' % (key, par, len(a), m[0] * 1000, sd[0] * 1000, np.degrees(m[1]),
                                                   np.degrees(sd[1]), np.degrees(m[2]), m[5]))
            else:
                lines.append('morro %s (%s): sin medir' % (key, par))
        for i, t in enumerate(lines):
            cv2.putText(view, t, (8, 22 + 22 * i), cv2.FONT_HERSHEY_SIMPLEX, 0.55, (0, 0, 0), 4)
            cv2.putText(view, t, (8, 22 + 22 * i), cv2.FONT_HERSHEY_SIMPLEX, 0.55, (255, 255, 255), 1)
        if GUI:
            cv2.imshow('Postura Calleja', cv2.resize(view, (960, 720)))
            if cv2.waitKey(1) & 0xFF in (ord('q'), 27):
                break
        else:
            frames += 1
            if frames % 10 == 0:
                print('[%s] %s' % (time.strftime('%H:%M:%S'), ' | '.join(lines)), flush=True)
            if frames % 10 == 0:
                cv2.imwrite('%s_ultima.png' % NAME, view)
except KeyboardInterrupt:
    pass
finally:
    proc.terminate()
    try:
        proc.wait(timeout=10)
    except subprocess.TimeoutExpired:
        proc.kill()
    if GUI:
        cv2.destroyAllWindows()
    out = []
    for key, par in (('abajo', 'base'), ('arriba', 'alt_posture')):
        if not hist[key]:
            continue
        a = np.array(hist[key])
        m, sd = a.mean(0), a.std(0)
        out.append('%s.height: %.4f   # m, morro %s, n=%d, std %.4f; camara a %.4f m del suelo\n'
                   '%s.pitch: %.4f    # rad (%.2f deg), std %.4f\n'
                   '%s.roll: %.4f     # rad; tablero a %.3f m, error de reproyeccion %.2f px'
                   % (par, m[0], key, len(a), sd[0], m[3], par, m[1], np.degrees(m[1]), sd[1], par, m[2], m[5], m[4]))
    res = '# %s: cuadro %.1f mm, %s %.1f mm\n' % (NAME, SQ * 1000, 'tablero vertical, borde a' if VERTICAL else 'grosor', THICK * 1000) + '\n'.join(out)
    print(res)
    open(NAME + '.txt', 'w').write(res + '\n')
