#!/usr/bin/env python3
"""Review report of stair_climber_vision in Gazebo (stair_climber_vision_report.pdf).

The images in img/ are Gazebo captures from 2026-12-16 (stairs.sdf world, robot placed with set_pose, 1.5 s of
crawling, stopped 1 s and 1.5 s of samples; median of the angles). The edge-spread figure is computed here from
the raw images p*_raw.png, with the same Canny/Hough as stair_detector.cpp. The original Spanish edition is
spanish/informe_stair_climber_vision.pdf.
Regenerate:

  python3 docs/vision/generar_informe_vision.py        (needs matplotlib, numpy and opencv)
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
    """Minimal layout engine: places blocks from top to bottom and opens a new page when they do not fit."""

    def __init__(self, pdf):
        self.pdf, self.fig, self.y, self.n = pdf, None, TOP, 0

    def new_page(self):
        if self.fig:
            self.flush()
        self.fig = plt.figure(figsize=A4)
        self.y = TOP
        self.n += 1

    def flush(self):
        self.fig.text(0.5, 0.022, f'stair_climber_vision: review in Gazebo · {self.n}', ha='center', fontsize=7,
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
    """Spread (circular std. dev., deg) of the directions of the horizontal edges for each assumed pitch.

    Same preprocessing as stair_detector.cpp with vision.yaml (320 px, blur 5, Canny 20/60, Hough 30/0.15/0.03,
    tilt <= 0.6 rad, horizon margin 0.02, min_plane_tilt 0.05); camera in base_link with rpy 0 and
    fx = 634.8 at 640 px (Gazebo = nominal calibration). Without the node's cluster filter: all the edges.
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
    d.text('stair_climber_vision: review in Gazebo and proposed improvements', size=17, weight='bold',
           color='#1f4e79', wrap=60)
    d.text('To: Erik Aymat · 2026-12-16 · Calleja (stair_climber), commit 737a977', size=9.5, color='#555')
    d.text('Legend: [V] verified in Gazebo or in the code · [H] hypothesis · [R] recommendation', size=8.5,
           color='#555', gap=0.012)

    d.h1('Context')
    d.text('The node has been used as the input of the new autonomous behaviour stairclimber_vision '
           '(stair_climber_manager), which reads /vision/stairs/angle and /vision/obstacle/angle with the '
           'robot stopped and takes the median over 1.5 s. With it, in Gazebo, the robot goes around the '
           'tube and climbs the first step in 4 of 4 cases (120-138 s), against 261-325 s for the sonar-only '
           'behaviour. The node works: with the posture set correctly, the staircase angle has an error ≤ 2° '
           '(table 1) and the sign (+ = left) is correct.')
    d.text('Getting there needed patches in the consumer (two instances of the node and tube filters). This '
           'report collects what was observed so it can be fixed in the node itself. All the captures are '
           'from Gazebo (stairs.sdf world, simulated camera with the nominal v1.3 calibration).')

    d.h2('Criterion: no tuning the node for Gazebo')
    d.text('Gazebo has a uniform floor, perfect edges, hard shadows from a directional light, no noise or '
           'blur, and exact intrinsics. The real camera (v1.3, fixed focus 1 m-∞, 20-60 cm from the '
           'staircase) will have blur, noise, edges with a 10 mm chamfer and diffuse lab lighting. That is '
           'why the proposals are geometry or logic changes that hold in both cases. Touching thresholds '
           '(Canny, Lab, 0.98, dark_threshold...) is not proposed: that only makes sense with real images '
           '(section 6).')

    d.h2('Summary')
    d.table([
        ['#', 'Problem', 'Priority', 'Kind of fix'],
        ['1', 'The angles depend on the configured pitch; ambiguous posture', 'High', 'runtime pitch / hypotheses'],
        ['2', 'CPU cost (two instances, Pi 3B)', 'High', 'a single pass, fewer fps'],
        ['3', 'False obstacle at the base of the riser', 'Medium', 'geometric test'],
        ['4', 'The shadow shifts the tube bearing (13°)', 'Medium', 'edge logic'],
        ['5', 'No staircase < 10 cm from the riser', 'Low', 'document'],
        ['6', 'Validation with the real camera', 'High', 'rosbag + calibration'],
    ], [0.04, 0.47, 0.1, 0.27])

    # ---------------------------------------------------------------- 1
    d.h1('1. The angles depend on the configured pitch (robot posture)')
    d.bullet('In Gazebo the robot rests in one of two postures with the same joint angles: nose 12.5° down '
             '(z 0.041 m, the default value in vision.yaml) or nose 11.3° up (z 0.048 m). After crawling '
             'forward it ended nose up in 6 of 6 trials: the opposite of what the package README says. After '
             'crawling backward, it varies. A short emote to settle it gave nose down in 4 of 8.',
             '[V]')
    d.bullet('With the wrong posture, the staircase angle comes out with 15-50° of error and can change sign '
             '(P7, P8). And it is not always NaN: in P1 the wrong instance gives −13.6° in 42 of 45 images. '
             'The consumer has no way of knowing the value is bad.', '[V]')
    d.bullet('Reason (code): the direction of each edge is m × z, with m the normal of the camera-edge plane '
             'expressed in the levelled frame (R_level in vision_node.cpp). A pitch error tilts that plane, '
             'and the error grows with the tilt of the edge in the image, that is, with the angle to the '
             'staircase. At 0° both instances agree (P5, P6).', '[V]')
    d.need(0.2)
    d.text('Table 1. Same Gazebo position (x, y) and yaw; only the posture changes. Expected = −yaw. ✓ = '
           'instance that matches the real posture.', size=8.2, color='#555')
    rows = [['', 'Real posture', 'Expected', 'Nose-down inst.', 'valid', 'Nose-up inst.', 'valid']]
    for pid, post, yaw, dn, dnv, up, upv in PROBES:
        rows.append([pid, 'nose up' if post == 'arriba' else 'nose down', f'{-yaw:+.1f}°', dn + '°' + (' ✓' if post == 'abajo' else ' ✗'), dnv,
                     up + '°' + (' ✓' if post == 'arriba' else ' ✗'), upv])
    d.table(rows, [0.05, 0.14, 0.1, 0.17, 0.09, 0.17, 0.09], size=8)
    d.images(['p7_raw.png', 'p7_debug_morro_abajo.png', 'p7_debug_morro_arriba.png'],
             ['P7 raw (nose down, yaw +20°)', 'nose-down instance: −18.1° ✓', 'nose-up instance: +12.1° ✗'],
             h=0.15)
    d.images(['p8_raw.png', 'p8_debug_morro_abajo.png', 'p8_debug_morro_arriba.png'],
             ['P8 raw (nose up, yaw +20°)', 'nose-down instance: +28.2° ✗', 'nose-up instance: −19.8° ✓'],
             h=0.15)
    d.text('Figure 1. Same position and yaw, different posture. Red: edge chosen as the base of the riser.',
           size=8.2, color='#555')

    d.h2('Can the pitch be obtained from the image itself?')
    d.text('All the staircase edges are parallel in 3D. With the correct pitch, their computed directions '
           'agree; with a wrong one, they spread. Figure 2 computes that spread for each assumed pitch, with '
           'the same preprocessing as the node, on the 8 raw images.')
    pitches = np.radians(np.arange(-25, 25.1, 0.5))
    ax = d.axes(0.2)
    res = []
    for pid, post, *_ in PROBES:
        n, sp = edge_spread(IMG / f'{pid.lower()}_raw.png', pitches)
        res.append((pid, post, n, sp))
        ax.plot(np.degrees(pitches), sp, '-' if post == 'arriba' else '--', lw=1.4,
                label=f'{pid} nose {"up" if post == "arriba" else "down"} ({n} edges)')
    for v, c in ((12.5, '#c0392b'), (-11.3, '#1e7b34')):
        ax.axvline(v, color=c, lw=0.8, ls=':')
    ax.set_xlabel('assumed pitch [deg] (> 0 = nose down)', fontsize=8)
    ax.set_ylabel('edge spread [deg]', fontsize=8)
    ax.set_ylim(0, 40)
    ax.tick_params(labelsize=7)
    ax.legend(fontsize=6.5, ncol=2)
    ax.grid(alpha=0.3)
    sp_at = lambda sp, p: sp[int(np.argmin(np.abs(pitches - p)))]   # noqa: E731
    up = [(sp_at(s, PITCH['arriba']), sp_at(s, PITCH['abajo']), n) for _, post, n, s in res if post == 'arriba']
    dn = [(sp_at(s, PITCH['abajo']), sp_at(s, PITCH['arriba']), n) for _, post, n, s in res if post == 'abajo']
    d.text('Figure 2. Vertical lines: real pitch of each posture (green: nose up, red: nose down).',
           size=8.2, color='#555')
    d.bullet(f'Nose up (P2, P4, P6, P8): {min(x[2] for x in up)}-{max(x[2] for x in up)} edges are seen; '
             f'spread {min(x[0] for x in up):.1f}-{max(x[0] for x in up):.1f}° with the correct pitch against '
             f'{min(x[1] for x in up):.1f}-{max(x[1] for x in up):.1f}° with the other one. It discriminates well.', '[V]')
    d.bullet(f'Nose down (P1, P3, P5, P7): only {min(x[2] for x in dn)}-{max(x[2] for x in dn)} edges (the base '
             f'of the riser and little else) and both hypotheses give similar spreads '
             f'({min(x[0] for x in dn):.1f}-{max(x[0] for x in dn):.1f}° against '
             f'{min(x[1] for x in dn):.1f}-{max(x[1] for x in dn):.1f}°). It does not discriminate. Searching for the free pitch '
             '(minimum of the curve) does not work either: it goes to the ends of the range.', '[V]')
    d.bullet('On the real staircase the chamfer gives two edges per step and there may be more lines '
             '(joints, handrail, shadows): whether that helps or hurts is unknown until it is tried with '
             'real images.', '[H]')

    d.h2('Proposals')
    d.bullet('First measure on the real robot whether the ambiguity exists: head pitch at rest after '
             'crawling forward and backward (a phone inclinometer on the lid is enough), about 10 '
             'repetitions. If the real posture is always the same, it is enough to put that value in '
             'vision.yaml.', '[R]')
    d.bullet('Allow base.pitch and base.height to be changed at runtime (add_on_set_parameters_callback) or '
             'read them from a topic (e.g. std_msgs/Float64 or sensor_msgs/Imu). That way the consumer, or '
             'an IMU if the team decides to mount one, sets them without restarting the node. Small, '
             'risk-free change.', '[R]')
    d.bullet('Evaluate several pitch hypotheses in a single pass: Canny, Hough and the Lab segmentation do '
             'not depend on the pitch; only the projection of the rays does. Projecting the same segments '
             'with 2 pitches costs almost the same as with one, and avoids the second instance that '
             'stairclimber_vision.launch.py launches today.', '[R]')
    d.bullet('Publish a quality measure along with the angle (support, number of inliers and the spread of '
             'figure 2), for example on /vision/stairs/quality. Use the spread to reject (NaN) when it is '
             'high, not to choose the posture: according to figure 2 it does not always discriminate.', '[R]')
    d.bullet('The only measurement that does not depend on the scene is an IMU (direct pitch). It is a '
             'hardware change: the team decides, it is not part of the node.', '[R]')

    # ---------------------------------------------------------------- 2
    d.h1('2. CPU cost')
    d.bullet('On the test PC (Ryzen 7 5800H) each instance uses ≈ 55 % of a core processing the 640×480 '
             'image at 30 fps (top, 10 s), and publishes at 29.8 Hz. stairclimber_vision launches two '
             'instances.',
             '[V]')
    d.bullet('A 1.2 GHz Cortex-A53 core of the Pi 3B is quite a bit slower than a Ryzen core, and the Pi '
             'also runs camera_ros, the HC-SR04, ros2_control and the locomotion with 1 GB of RAM. The node '
             'can be expected not to reach 30 fps and to compete with the servo control. Not measured.', '[H]')
    d.bullet('Measure on the Pi with top first. The consumer only reads with the robot stopped (1.5 s '
             'window), so 5-10 fps is plenty: lower the camera fps in camera_ros or raise '
             'processing.every_n. And the single pass of proposal 1 halves the cost. Do not lower '
             'processing.width below 320 without testing with real images (blurred edges are lost sooner).', '[R]')

    # ---------------------------------------------------------------- 3
    d.h1('3. False obstacle at the base of the riser')
    d.images(['falso_obstaculo_contrahuella.png'], [('Facing the riser, yaw −6°, tube outside the image: '
                                                     'obstacle −9.9°')],
             h=0.22)
    d.bullet('In the image the tube is outside the field of view (at ≈ −47° from the axis; the camera covers '
             '±26.75°), but the node publishes an obstacle at −9.9° in 32 of 46 images: the yellow band at '
             'the base of the riser. In other views facing the riser, bearings from −7° to +17° came out.',
             '[V]')
    d.bullet('Why (code): if the staircase is not detected, the stair_margin crop is not applied; the riser '
             'is darker than the floor, so it is a candidate and "tall" (it crosses the horizon). The '
             'full-row filter requires > 98 % of the width and both corners; here the band covers ≈ 92 % of '
             'the width (estimated on the image) and passes.', '[V]')
    d.bullet('Geometric proposal, independent of the lighting: a tube rests on the floor along a short arc; '
             'a riser, along a long straight line. Project the bottom edge of the blob onto the floor and '
             'discard it if it is a straight line (small residual) longer than a plausible tube (parameter, '
             'e.g. 2 × diameter; the diameter of the demo tube is not confirmed). Another option: discard '
             'the blob if its bottom edge matches a Hough segment of the stair detector, even if the '
             'staircase is not detected. We do not propose lowering the 0.98: it is a scene-dependent '
             'threshold.', '[R]')

    # ---------------------------------------------------------------- 4
    d.h1('4. The shadow shifts the tube bearing')
    d.images(['tubo_sombra_morro_abajo.png', 'tubo_sombra_vista_morro_arriba.png', 'tubo_morro_arriba.png'],
             ['Nose down, tube centred at 0.29 m: +13.7°', 'Same image without the mask: the shadow',
              'Nose up, same position: 0.0° ✓'], h=0.15)
    d.bullet('With the tube centred (real bearing ≈ +1°), the node gives +13.7° in 46 of 46 images with the '
             'robot nose down; nose up, 0.0°. The tube mask (purple) extends over the floor shadow to the '
             'left edge of the image.', '[V]')
    d.bullet('Why (code): the shadow is darker than the floor by more than dark_threshold and stays '
             'connected to the blob. More rows touch the left edge than rows have the real edge of the tube, '
             'so clipped_l = true and the bearing comes from a single edge + tube_radius. Also, the contact '
             'point is taken as the lowest point of the blob, which is now the shadow.', '[H]')
    d.bullet('The Gazebo shadow is hard (directional light); in the lab it will be softer, but there will be '
             'shadows. Do not tune dark_threshold to Gazebo. Logic change: decide whether an edge is visible '
             'from the mode cluster (if ≥ k rows share the same azimuth ±1°, use it even if other rows touch '
             'the image edge) and take as contact the lowest row whose width is still that of those two '
             'edges. Acceptance test: this position should give ≈ +1° in both postures.', '[R]')

    # ---------------------------------------------------------------- 5
    d.h1('5. No staircase close to the riser')
    d.images(['huella_contrahuella_015.png'], ['On the tread, riser at 0.15 m: 0.0° ✓ (at < 0.10 m, NaN)'],
             h=0.18)
    d.bullet('On the tread, with the next riser at 0.078-0.096 m (sonar), both instances give NaN in every '
             'measurement (3 full runs). At 0.15 m it detects it fine (0.0°).', '[V]')
    d.bullet('It is geometry: that close, the top edge falls outside the vertical field of view (41.4°) and '
             'the base is not seen or is confused with the tread of the same colour.', '[H]')
    d.bullet('It is not a node bug: it is enough to document the minimum working distance in the README. '
             'stairclimber_vision already switches to the sonar sweep when there is no angle.', '[R]')

    # ---------------------------------------------------------------- 6
    d.h1('6. Validation with the real camera (before touching thresholds)')
    d.bullet('Calibrate the camera (camera_calibration package with a printed board). The tube bearing and '
             'the staircase angle depend on fx and cx; today the nominal datasheet values are used.', '[R]')
    d.bullet('Check the focus at 20-60 cm: the v1.3 comes focused from 1 m to ∞ and its lens can be turned. '
             'Bad focus removes more edges from Canny than any threshold.', '[R]')
    d.bullet('Record a rosbag on the Lab III staircase: ros2 bag record /camera/image_raw '
             '/camera/camera_info /front_distance /tf /tf_static. Known angles (tape on the floor at 0°, '
             '±10° and ±20°), distances from 0.2 to 0.6 m, tube in 3-4 known positions, with lights on and '
             'off, and write down the real head pitch in each take.', '[R]')
    d.bullet('Replay it with ros2 bag play against the node and compare with the notes. Tune thresholds only '
             'with that data, and add some real images to the tests (test_detectors.cpp, which passes 36 of '
             '36 today).',
             '[R]')

    d.h1('What works well')
    d.bullet('With the posture set correctly: error ≤ 2° on the staircase up to ±20° of yaw (table 1); '
             'correct sign convention; NaN when it sees nothing; debug_image only if someone subscribes; 36 '
             'tests green.',
             '[V]')
    d.bullet('With the tube in view and no attached shadow, the bearing is stable (median of 45 images) and '
             'made it possible to decide the detour at once in the 4 trials.', '[V]')
    d.flush()


if __name__ == '__main__':
    with PdfPages(OUT / 'stair_climber_vision_report.pdf') as pdf:
        build(pdf)
    print(OUT / 'stair_climber_vision_report.pdf')
