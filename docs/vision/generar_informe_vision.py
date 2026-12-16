#!/usr/bin/env python3
"""Informe de revisión de stair_climber_vision en Gazebo (informe_stair_climber_vision.pdf).

Las imágenes de img/ son capturas de Gazebo del 2026-12-16 (mundo stairs.sdf, robot colocado con set_pose, 1.5 s de
gateo, parado 1 s y 1.5 s de muestras; mediana de los ángulos). La figura de la dispersión de las aristas se
calcula aquí a partir de las imágenes crudas p*_raw.png, con el mismo Canny/Hough que stair_detector.cpp.
Regenerar:

  python3 docs/vision/generar_informe_vision.py        (necesita matplotlib, numpy y opencv)
"""
import math
import textwrap
from pathlib import Path

import cv2
import matplotlib
import numpy as np
matplotlib.use('Agg')
import matplotlib.image as mpimg  # noqa: E402
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.backends.backend_pdf import PdfPages  # noqa: E402

OUT = Path(__file__).resolve().parent
IMG = OUT / 'img'
A4 = (8.27, 11.69)
TOP, BOTTOM, LEFT = 0.95, 0.05, 0.07
WRAP = 100

# Posiciones de prueba (2026-12-16): yaw real de Gazebo, ángulo de la escalera esperado (= -yaw) y medianas de las
# dos instancias del nodo. Postura real: morro abajo (pitch +12.5 deg, z 0.041) o morro arriba (-11.3 deg, z 0.048).
PROBES = [
    # id, postura, yaw GT, inst. morro abajo, (válidas), inst. morro arriba, (válidas)
    ('P1', 'abajo', -8.7, '+7.8', '46/46', '-13.6', '42/45'),
    ('P2', 'arriba', -8.1, '-38.3', '10/45', '+8.6', '45/45'),
    ('P3', 'abajo', 9.4, '-7.9', '45/45', '+14.0', '45/45'),
    ('P4', 'arriba', 10.0, '-58.3', '1/45', '-10.0', '45/45'),
    ('P5', 'abajo', -0.7, '-0.0', '44/44', '+0.0', '44/44'),
    ('P6', 'arriba', 0.0, '+0.0', '45/45', '-0.0', '45/45'),
    ('P7', 'abajo', 19.9, '-18.1', '45/45', '+12.1', '45/45'),
    ('P8', 'arriba', 20.2, '+28.2', '45/45', '-19.8', '45/45'),
]
PITCH = {'abajo': 0.219, 'arriba': -0.197}   # base.pitch de cada instancia [rad]


class Doc:
    """Maquetador mínimo: va colocando bloques de arriba abajo y abre página cuando no caben."""

    def __init__(self, pdf):
        self.pdf, self.fig, self.y, self.n = pdf, None, TOP, 0

    def new_page(self):
        if self.fig:
            self.flush()
        self.fig = plt.figure(figsize=A4)
        self.y = TOP
        self.n += 1

    def flush(self):
        self.fig.text(0.5, 0.022, f'stair_climber_vision: revisión en Gazebo · {self.n}', ha='center', fontsize=7,
                      color='#888')
        self.pdf.savefig(self.fig)
        plt.close(self.fig)
        self.fig = None

    def need(self, h):
        if self.fig is None or self.y - h < BOTTOM:
            self.new_page()

    def text(self, s, size=9.2, weight='normal', color='#111', indent=0.0, wrap=WRAP, gap=0.006, family=None):
        lines = []
        for par in s.split('\n'):
            lines += textwrap.wrap(par, wrap) or ['']
        lh = size * 1.45 / 72 / A4[1]
        for ln in lines:
            self.need(lh)
            self.fig.text(LEFT + indent, self.y, ln, fontsize=size, weight=weight, color=color, va='top',
                          family=family or 'DejaVu Sans')
            self.y -= lh
        self.y -= gap

    def h1(self, s):
        self.need(0.22)
        self.y -= 0.01
        self.text(s, size=13, weight='bold', color='#1f4e79', gap=0.004)

    def h2(self, s):
        self.need(0.05)
        self.text(s, size=10.5, weight='bold', color='#1f4e79', gap=0.002)

    def bullet(self, s, tag=''):
        lines = textwrap.wrap(s, WRAP - 6)
        lh = 9.2 * 1.45 / 72 / A4[1]
        self.need(lh * min(len(lines), 2))
        self.fig.text(LEFT + 0.01, self.y, '•', fontsize=9.2, va='top')
        if tag:
            self.fig.text(LEFT + 0.025, self.y, tag, fontsize=8.2, va='top', weight='bold',
                          color={'[V]': '#1e7b34', '[H]': '#b36b00', '[R]': '#1f4e79'}.get(tag, '#333'))
        self.text('\n'.join(lines), indent=0.06 if tag else 0.025, wrap=WRAP - 6, gap=0.003)

    def images(self, paths, captions, h=0.19):
        self.need(h + 0.05)
        self.y -= 0.02
        n = len(paths)
        w = (1 - 2 * LEFT - 0.02 * (n - 1)) / n
        for i, (p, c) in enumerate(zip(paths, captions)):
            ax = self.fig.add_axes([LEFT + i * (w + 0.02), self.y - h, w, h])
            ax.imshow(mpimg.imread(IMG / p))
            ax.set_xticks([])
            ax.set_yticks([])
            ax.set_title(c, fontsize=7.6)
        self.y -= h + 0.035

    def table(self, rows, widths, size=8.2, header=True):
        lh = size * 1.75 / 72 / A4[1]
        self.need(lh * len(rows))
        for k, r in enumerate(rows):
            self.need(lh)
            x = LEFT
            if header and k == 0:
                self.fig.patches.append(plt.Rectangle((LEFT - 0.005, self.y - lh * 0.8), sum(widths), lh,
                                                      transform=self.fig.transFigure, color='#dde6f0', zorder=0))
            for cell, w in zip(r, widths):
                self.fig.text(x, self.y, cell, fontsize=size, va='top',
                              weight='bold' if header and k == 0 else 'normal')
                x += w
            self.y -= lh
        self.y -= 0.008

    def axes(self, h):
        self.need(h + 0.02)
        ax = self.fig.add_axes([LEFT + 0.05, self.y - h, 1 - 2 * LEFT - 0.07, h])
        self.y -= h + 0.045
        return ax


def edge_spread(path, pitches):
    """Dispersión (desv. circular, deg) de las direcciones de las aristas horizontales para cada pitch supuesto.

    Mismo preprocesado que stair_detector.cpp con vision.yaml (320 px, blur 5, Canny 20/60, Hough 30/0.15/0.03,
    inclinación <= 0.6 rad, margen de horizonte 0.02, min_plane_tilt 0.05); cámara en base_link con rpy 0 y
    fx = 634.8 a 640 px (Gazebo = calibración nominal). Sin el filtro de cluster del nodo: todas las aristas.
    """
    f, cx, cy = 634.8 / 2, 160, 120
    g = cv2.cvtColor(cv2.resize(cv2.imread(str(path)), (320, 240), interpolation=cv2.INTER_AREA),
                     cv2.COLOR_BGR2GRAY)
    e = cv2.Canny(cv2.GaussianBlur(g, (5, 5), 0), 20, 60)
    L = cv2.HoughLinesP(e, 1, np.pi / 180, 30, minLineLength=48, maxLineGap=9.6)
    L = [s[0] for s in (L if L is not None else [])
         if math.atan2(abs(s[0][3] - s[0][1]), abs(s[0][2] - s[0][0])) <= 0.6]
    out = []
    for p in pitches:
        cp, sp = math.cos(p), math.sin(p)
        R = np.array([[cp, 0, sp], [0, 1, 0], [-sp, 0, cp]])
        d, w = [], []
        for s in L:
            r = [R @ np.array([1.0, -(u - cx) / f, -(v - cy) / f]) for u, v in ((s[0], s[1]), (s[2], s[3]))]
            r = [v / np.linalg.norm(v) for v in r]
            if not ((r[0][2] < -.02 and r[1][2] < -.02) or (r[0][2] > .02 and r[1][2] > .02)):
                continue
            m = np.cross(r[0], r[1])
            tilt = math.hypot(m[0], m[1]) / np.linalg.norm(m)
            if tilt < 0.05:
                continue
            d.append(math.atan2(-m[0], m[1]) % math.pi)
            w.append(math.hypot(s[2] - s[0], s[3] - s[1]) * tilt)
        if len(d) < 2:
            out.append(float('nan'))
            continue
        c = np.sum(np.array(w) * np.exp(2j * np.array(d))) / np.sum(w)
        out.append(math.degrees(math.sqrt(max(0.0, -2 * math.log(min(1.0, max(abs(c), 1e-12))))) / 2))
    return len(L), out


def build(pdf):
    d = Doc(pdf)
    d.new_page()
    d.text('stair_climber_vision: revisión en Gazebo y propuestas de mejora', size=17, weight='bold',
           color='#1f4e79', wrap=60)
    d.text('Para: Erik Aymat · 2026-12-16 · Calleja (stair_climber), commit 737a977', size=9.5, color='#555')
    d.text('Leyenda: [V] verificado en Gazebo o en el código · [H] hipótesis · [R] recomendación', size=8.5,
           color='#555', gap=0.012)

    d.h1('Contexto')
    d.text('El nodo se ha usado como entrada del nuevo comportamiento autónomo stairclimber_vision '
           '(stair_climber_manager), que lee /vision/stairs/angle y /vision/obstacle/angle con el robot parado y toma '
           'la mediana de 1.5 s. Con él, en Gazebo, el robot rodea el tubo y sube el primer peldaño en 4 de 4 casos '
           '(120-138 s), frente a 261-325 s del comportamiento solo con sonar. El nodo funciona: con la postura bien '
           'configurada, el ángulo de la escalera tiene un error ≤ 2° (tabla 1) y el signo (+ = izquierda) es correcto.')
    d.text('Para llegar ahí hicieron falta parches en el consumidor (dos instancias del nodo y filtros del tubo). '
           'Este informe recoge lo observado para arreglarlo en el propio nodo. Todas las capturas son de Gazebo '
           '(mundo stairs.sdf, cámara simulada con la calibración nominal de la v1.3).')

    d.h2('Criterio: nada de ajustar el nodo para Gazebo')
    d.text('Gazebo tiene suelo uniforme, aristas perfectas, sombras duras de una luz direccional, sin ruido ni '
           'desenfoque, e intrínsecos exactos. La cámara real (v1.3, foco fijo 1 m-∞, a 20-60 cm de la escalera) '
           'tendrá desenfoque, ruido, aristas con chaflán de 10 mm y luz difusa del laboratorio. Por eso las '
           'propuestas son cambios de geometría o de lógica que valen igual en los dos casos. No se propone tocar '
           'umbrales (Canny, Lab, 0.98, dark_threshold...): eso solo tiene sentido con imágenes reales (sección 6).')

    d.h2('Resumen')
    d.table([
        ['#', 'Problema', 'Prioridad', 'Tipo de arreglo'],
        ['1', 'Los ángulos dependen del pitch configurado; postura ambigua', 'Alta', 'pitch en runtime / hipótesis'],
        ['2', 'Coste de CPU (dos instancias, Pi 3B)', 'Alta', 'una sola pasada, menos fps'],
        ['3', 'Falso obstáculo en la base de la contrahuella', 'Media', 'test geométrico'],
        ['4', 'La sombra desplaza el rumbo del tubo (13°)', 'Media', 'lógica de bordes'],
        ['5', 'Sin escalera a < 10 cm de la contrahuella', 'Baja', 'documentar'],
        ['6', 'Validación con la cámara real', 'Alta', 'rosbag + calibración'],
    ], [0.04, 0.47, 0.1, 0.27])

    # ---------------------------------------------------------------- 1
    d.h1('1. Los ángulos dependen del pitch configurado (postura del robot)')
    d.bullet('En Gazebo el robot reposa en una de dos posturas con los mismos ángulos de las articulaciones: morro '
             '12.5° abajo (z 0.041 m, el valor por defecto de vision.yaml) o morro 11.3° arriba (z 0.048 m). '
             'Tras gatear hacia delante quedó morro arriba en 6 de 6 pruebas: lo contrario de lo que dice el README '
             'del paquete. Tras gatear hacia atrás, varía. Un emote corto para asentarlo dio morro abajo en 4 de 8.',
             '[V]')
    d.bullet('Con la postura equivocada, el ángulo de la escalera sale con 15-50° de error y puede cambiar de '
             'signo (P7, P8). Y no siempre sale NaN: en P1 la instancia equivocada da −13.6° en 42 de 45 imágenes. '
             'El consumidor no tiene forma de saber que el valor es malo.', '[V]')
    d.bullet('Motivo (código): la dirección de cada arista es m × z, con m la normal del plano cámara-arista '
             'expresada en el marco nivelado (R_level de vision_node.cpp). Un error de pitch inclina ese plano, y '
             'el error crece con la inclinación de la arista en la imagen, es decir, con el ángulo a la escalera. '
             'A 0° las dos instancias coinciden (P5, P6).', '[V]')
    d.need(0.2)
    d.text('Tabla 1. Misma posición (x, y) y yaw de Gazebo; solo cambia la postura. Esperado = −yaw. ✓ = instancia '
           'que coincide con la postura real.', size=8.2, color='#555')
    rows = [['', 'Postura real', 'Esperado', 'Inst. morro abajo', 'válidas', 'Inst. morro arriba', 'válidas']]
    for pid, post, yaw, dn, dnv, up, upv in PROBES:
        rows.append([pid, f'morro {post}', f'{-yaw:+.1f}°', dn + '°' + (' ✓' if post == 'abajo' else ' ✗'), dnv,
                     up + '°' + (' ✓' if post == 'arriba' else ' ✗'), upv])
    d.table(rows, [0.05, 0.14, 0.1, 0.17, 0.09, 0.17, 0.09], size=8)
    d.images(['p7_raw.png', 'p7_debug_morro_abajo.png', 'p7_debug_morro_arriba.png'],
             ['P7 cruda (morro abajo, yaw +20°)', 'instancia morro abajo: −18.1° ✓', 'instancia morro arriba: +12.1° ✗'],
             h=0.15)
    d.images(['p8_raw.png', 'p8_debug_morro_abajo.png', 'p8_debug_morro_arriba.png'],
             ['P8 cruda (morro arriba, yaw +20°)', 'instancia morro abajo: +28.2° ✗', 'instancia morro arriba: −19.8° ✓'],
             h=0.15)
    d.text('Figura 1. Misma posición y yaw, distinta postura. Rojo: arista elegida como base de la contrahuella.',
           size=8.2, color='#555')

    d.h2('¿Se puede sacar el pitch de la propia imagen?')
    d.text('Todas las aristas de la escalera son paralelas en 3D. Con el pitch correcto, sus direcciones calculadas '
           'coinciden; con uno incorrecto, se separan. La figura 2 calcula esa dispersión para cada pitch supuesto, '
           'con el mismo preprocesado que el nodo, sobre las 8 imágenes crudas.')
    pitches = np.radians(np.arange(-25, 25.1, 0.5))
    ax = d.axes(0.2)
    res = []
    for pid, post, *_ in PROBES:
        n, sp = edge_spread(IMG / f'{pid.lower()}_raw.png', pitches)
        res.append((pid, post, n, sp))
        ax.plot(np.degrees(pitches), sp, '-' if post == 'arriba' else '--', lw=1.4,
                label=f'{pid} morro {post} ({n} aristas)')
    for v, c in ((12.5, '#c0392b'), (-11.3, '#1e7b34')):
        ax.axvline(v, color=c, lw=0.8, ls=':')
    ax.set_xlabel('pitch supuesto [deg] (> 0 = morro abajo)', fontsize=8)
    ax.set_ylabel('dispersión de las aristas [deg]', fontsize=8)
    ax.set_ylim(0, 40)
    ax.tick_params(labelsize=7)
    ax.legend(fontsize=6.5, ncol=2)
    ax.grid(alpha=0.3)
    sp_at = lambda sp, p: sp[int(np.argmin(np.abs(pitches - p)))]   # noqa: E731
    up = [(sp_at(s, PITCH['arriba']), sp_at(s, PITCH['abajo']), n) for _, post, n, s in res if post == 'arriba']
    dn = [(sp_at(s, PITCH['abajo']), sp_at(s, PITCH['arriba']), n) for _, post, n, s in res if post == 'abajo']
    d.text('Figura 2. Líneas verticales: pitch real de cada postura (verde: morro arriba, rojo: morro abajo).',
           size=8.2, color='#555')
    d.bullet(f'Morro arriba (P2, P4, P6, P8): se ven {min(x[2] for x in up)}-{max(x[2] for x in up)} aristas; '
             f'dispersión {min(x[0] for x in up):.1f}-{max(x[0] for x in up):.1f}° con el pitch correcto frente a '
             f'{min(x[1] for x in up):.1f}-{max(x[1] for x in up):.1f}° con el otro. Distingue bien.', '[V]')
    d.bullet(f'Morro abajo (P1, P3, P5, P7): solo {min(x[2] for x in dn)}-{max(x[2] for x in dn)} aristas (la base '
             f'de la contrahuella y poco más) y las dos hipótesis dan dispersiones parecidas '
             f'({min(x[0] for x in dn):.1f}-{max(x[0] for x in dn):.1f}° frente a '
             f'{min(x[1] for x in dn):.1f}-{max(x[1] for x in dn):.1f}°). No distingue. Buscar el pitch libre '
             '(mínimo de la curva) tampoco funciona: se va a los extremos del rango.', '[V]')
    d.bullet('En la escalera real el chaflán da dos aristas por peldaño y puede haber más líneas (juntas, '
             'barandilla, sombras): no se sabe si ayuda o empeora hasta probarlo con imágenes reales.', '[H]')

    d.h2('Propuestas')
    d.bullet('Primero medir en el robot real si existe la ambigüedad: pitch de la cabeza en reposo tras gatear '
             'adelante y atrás (un inclinómetro del móvil sobre la tapa basta), unas 10 repeticiones. Si la postura '
             'real es siempre la misma, basta con poner ese valor en vision.yaml.', '[R]')
    d.bullet('Que base.pitch y base.height se puedan cambiar en marcha (add_on_set_parameters_callback) o leerlos '
             'de un topic (p. ej. std_msgs/Float64 o sensor_msgs/Imu). Así el consumidor, o una IMU si el equipo '
             'decide montarla, los fija sin reiniciar el nodo. Cambio pequeño y sin riesgo.', '[R]')
    d.bullet('Evaluar varias hipótesis de pitch en una sola pasada: Canny, Hough y la segmentación Lab no dependen '
             'del pitch; solo la proyección de los rayos. Proyectar los mismos segmentos con 2 pitch cuesta casi '
             'lo mismo que con uno, y evita la segunda instancia que hoy lanza stairclimber_vision.launch.py.', '[R]')
    d.bullet('Publicar una medida de calidad junto al ángulo (support, número de inliers y la dispersión de la '
             'figura 2), por ejemplo en /vision/stairs/quality. Usar la dispersión para rechazar (NaN) cuando sea '
             'alta, no para elegir la postura: según la figura 2 no siempre discrimina.', '[R]')
    d.bullet('La única medida que no depende de la escena es una IMU (pitch directo). Es un cambio de hardware: lo '
             'decide el equipo, no es parte del nodo.', '[R]')

    # ---------------------------------------------------------------- 2
    d.h1('2. Coste de CPU')
    d.bullet('En el PC de pruebas (Ryzen 7 5800H) cada instancia consume ≈ 55 % de un núcleo procesando la imagen '
             'de 640×480 a 30 fps (top, 10 s), y publica a 29.8 Hz. stairclimber_vision lanza dos instancias.',
             '[V]')
    d.bullet('Un núcleo Cortex-A53 a 1.2 GHz de la Pi 3B es bastante más lento que uno del Ryzen, y la Pi también '
             'corre camera_ros, el HC-SR04, ros2_control y la locomoción con 1 GB de RAM. Lo esperable es que el '
             'nodo no llegue a 30 fps y que compita con el control de los servos. Sin medir.', '[H]')
    d.bullet('Medir en la Pi con top antes de nada. El consumidor solo lee con el robot parado (ventana de 1.5 s), '
             'así que 5-10 fps sobran: bajar los fps de la cámara en camera_ros o subir processing.every_n. Y la '
             'pasada única de la propuesta 1 divide el coste entre dos. No bajar processing.width de 320 sin probar '
             'con imágenes reales (las aristas desenfocadas se pierden antes).', '[R]')

    # ---------------------------------------------------------------- 3
    d.h1('3. Falso obstáculo en la base de la contrahuella')
    d.images(['falso_obstaculo_contrahuella.png'], ['Frente a la contrahuella, yaw −6°, tubo fuera de la imagen: obstáculo −9.9°'],
             h=0.22)
    d.bullet('En la imagen el tubo está fuera del campo de visión (a ≈ −47° del eje; la cámara cubre '
             '±26.75°), pero el nodo publica un obstáculo a −9.9° en 32 de 46 imágenes: la franja amarilla en la '
             'base de la contrahuella. En otras vistas de frente a la contrahuella salieron rumbos de −7° a +17°.',
             '[V]')
    d.bullet('Por qué (código): si la escalera no se detecta, no se aplica el recorte stair_margin; la contrahuella '
             'es más oscura que el suelo, así que es candidata y "alta" (cruza el horizonte). El filtro de filas '
             'completas pide > 98 % del ancho y las dos esquinas; aquí la franja cubre ≈ 92 % del ancho (estimado '
             'sobre la imagen) y pasa.', '[V]')
    d.bullet('Propuesta geométrica, independiente de la luz: un tubo apoya en el suelo en un arco corto; una '
             'contrahuella, en una recta larga. Proyectar al suelo el borde inferior del blob y descartarlo si es '
             'una recta (residuo pequeño) más larga que un tubo plausible (parámetro, p. ej. 2 × diámetro; el '
             'diámetro del tubo de la demo no está confirmado). Otra opción: descartar el blob si su borde inferior '
             'coincide con un segmento de Hough del detector de escaleras, aunque la escalera no llegue a '
             'detectarse. No proponemos bajar el 0.98: es un umbral que depende de la escena.', '[R]')

    # ---------------------------------------------------------------- 4
    d.h1('4. La sombra desplaza el rumbo del tubo')
    d.images(['tubo_sombra_morro_abajo.png', 'tubo_sombra_vista_morro_arriba.png', 'tubo_morro_arriba.png'],
             ['Morro abajo, tubo centrado a 0.29 m: +13.7°', 'Misma imagen sin máscara: la sombra',
              'Morro arriba, misma posición: 0.0° ✓'], h=0.15)
    d.bullet('Con el tubo centrado (rumbo real ≈ +1°), el nodo da +13.7° en 46 de 46 imágenes con el robot morro '
             'abajo; morro arriba, 0.0°. La máscara del tubo (morado) se extiende por la sombra del suelo hasta el '
             'borde izquierdo de la imagen.', '[V]')
    d.bullet('Por qué (código): la sombra es más oscura que el suelo en más de dark_threshold y queda conectada '
             'al blob. En más filas toca el borde izquierdo que filas tienen el borde real del tubo, así que '
             'clipped_l = true y el rumbo sale de un solo borde + tube_radius. Además, el punto de contacto se '
             'toma como el punto más bajo del blob, que ahora es la sombra.', '[H]')
    d.bullet('La sombra de Gazebo es dura (luz direccional); en el laboratorio será más suave, pero habrá sombras. '
             'No ajustar dark_threshold a Gazebo. Cambio de lógica: decidir si un borde es visible por el cluster '
             'de la moda (si ≥ k filas comparten el mismo acimut ±1°, usarlo aunque otras filas toquen el borde de '
             'la imagen) y tomar como contacto la fila más baja cuya anchura sigue siendo la de esos dos bordes. '
             'Prueba de aceptación: esta posición debería dar ≈ +1° en las dos posturas.', '[R]')

    # ---------------------------------------------------------------- 5
    d.h1('5. Sin escalera cerca de la contrahuella')
    d.images(['huella_contrahuella_015.png'], ['Sobre la huella, contrahuella a 0.15 m: 0.0° ✓ (a < 0.10 m, NaN)'],
             h=0.18)
    d.bullet('Sobre la huella, con la contrahuella siguiente a 0.078-0.096 m (sonar), las dos instancias dan NaN en '
             'todas las mediciones (3 ejecuciones completas). A 0.15 m la detecta bien (0.0°).', '[V]')
    d.bullet('Es geometría: tan cerca, la arista superior queda fuera del campo vertical (41.4°) y la base no se '
             've o se confunde con la huella del mismo color.', '[H]')
    d.bullet('No es un fallo del nodo: basta con documentar en el README la distancia mínima de trabajo. '
             'stairclimber_vision ya pasa al barrido con el sonar cuando no hay ángulo.', '[R]')

    # ---------------------------------------------------------------- 6
    d.h1('6. Validación con la cámara real (antes de tocar umbrales)')
    d.bullet('Calibrar la cámara (paquete camera_calibration con un tablero impreso). El rumbo del tubo y el ángulo '
             'de la escalera dependen de fx y cx; hoy se usan los nominales del datasheet.', '[R]')
    d.bullet('Comprobar el enfoque a 20-60 cm: la v1.3 viene enfocada de 1 m a ∞ y su lente se puede girar. Un '
             'enfoque malo quita aristas a Canny más que cualquier umbral.', '[R]')
    d.bullet('Grabar un rosbag en la escalera del Lab III: ros2 bag record /camera/image_raw /camera/camera_info '
             '/front_distance /tf /tf_static. Ángulos conocidos (cinta en el suelo a 0°, ±10° y ±20°), distancias '
             'de 0.2 a 0.6 m, tubo en 3-4 posiciones conocidas, con luces encendidas y apagadas, y anotar el pitch '
             'real de la cabeza en cada toma.', '[R]')
    d.bullet('Reproducirlo con ros2 bag play contra el nodo y comparar con lo anotado. Ajustar umbrales solo con '
             'esos datos, y añadir algunas imágenes reales a los tests (test_detectors.cpp, que hoy pasa 36 de 36).',
             '[R]')

    d.h1('Lo que funciona bien')
    d.bullet('Con la postura bien configurada: error ≤ 2° en la escalera hasta ±20° de yaw (tabla 1); convención de '
             'signos correcta; NaN cuando no ve nada; debug_image solo si alguien se suscribe; 36 tests en verde.',
             '[V]')
    d.bullet('Con el tubo a la vista y sin sombra pegada, el rumbo es estable (mediana de 45 imágenes) y permitió '
             'decidir el rodeo de una vez en las 4 pruebas.', '[V]')
    d.flush()


if __name__ == '__main__':
    with PdfPages(OUT / 'informe_stair_climber_vision.pdf') as pdf:
        build(pdf)
    print(OUT / 'informe_stair_climber_vision.pdf')
