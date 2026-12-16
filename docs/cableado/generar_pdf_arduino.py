#!/usr/bin/env python3
"""PDF del montaje de los servos con una Arduino Mega 2560 en lugar de la Raspberry (arduino_mega_calibracion.pdf).

Canales y pulsos: stair_climber_description/config/servos.yaml. Sketch: stair_climber_bringup/arduino/
calleja_pca9685_slave. Usa pca9685_servos.png (generar_figuras.py). Regenerar:

  python3 docs/cableado/generar_pdf_arduino.py        (necesita matplotlib)
"""
import textwrap
from pathlib import Path

import matplotlib
matplotlib.use('Agg')
import matplotlib.image as mpimg  # noqa: E402
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.backends.backend_pdf import PdfPages  # noqa: E402
from matplotlib.patches import FancyBboxPatch, Rectangle  # noqa: E402

OUT = Path(__file__).resolve().parent
C = {'5v': '#e08a00', 'vbat': '#c0392b', 'gnd': '#34495e', 'sda': '#2266cc', 'scl': '#17a2b8', 'usb': '#7f8c8d'}
A4 = (11.69, 8.27)


def box(ax, x, y, w, h, title, fc, sub=''):
    ax.add_patch(FancyBboxPatch((x, y), w, h, boxstyle='round,pad=0,rounding_size=1.2', fc=fc, ec='#222', lw=1.5))
    ax.text(x + w / 2, y + h - 2.5, title, ha='center', va='top', fontsize=12, weight='bold', color='white')
    if sub:
        ax.text(x + w / 2, y + h - 6.5, sub, ha='center', va='top', fontsize=8.5, color='white')


def pin(ax, x, y, label, color, side='right'):
    ax.plot(x, y, 'o', ms=9, mfc=color, mec='white', mew=1.2, zorder=5)
    ax.text(x + (-1.6 if side == 'right' else 1.6), y, label, ha='right' if side == 'right' else 'left',
            va='center', fontsize=9.5, weight='bold', color='white', zorder=5)


def wire(ax, pts, color, label=None, lw=3.2):
    xs, ys = zip(*pts)
    ax.plot(xs, ys, color=color, lw=lw, solid_capstyle='round', zorder=3)
    if label:
        ax.text(*label[0], label[1], fontsize=9, color=color, weight='bold', ha='center',
                bbox=dict(fc='white', ec='none', pad=0.5), zorder=4)


def page_wiring(pdf):
    fig = plt.figure(figsize=A4)
    ax = fig.add_axes([0, 0, 1, 1]); ax.set_xlim(0, 160); ax.set_ylim(-2, 113); ax.axis('off')
    ax.text(5, 107, 'Calleja: montaje de los servos con una Arduino Mega 2560', fontsize=17, weight='bold')
    ax.text(5, 103.5, 'Para montar y calibrar los servos desde el portátil cuando no está la Raspberry. '
            'La Mega sustituye a la Raspberry: solo\ncambian los 4 cables de la PCA9685.', fontsize=10.5, color='#333')

    # Laptop
    box(ax, 4, 52, 26, 22, 'Portátil', '#555', 'GUI de calibración\n(ROS 2 en el portátil)')
    # Arduino Mega (schematic, not to scale)
    box(ax, 42, 36, 44, 52, 'Arduino Mega 2560', '#00818a', 'esquema, no a escala')
    ax.add_patch(Rectangle((40, 59), 6, 8, fc='#b0b6bb', ec='#555', zorder=4))
    ax.text(48, 63, 'USB-B', va='center', fontsize=8, color='white', zorder=5)
    wire(ax, [(30, 63), (40, 63)], C['usb'], ((35, 65.5), 'USB'))
    # Communication header: 20 SDA, 21 SCL
    ax.add_patch(Rectangle((66, 72), 12, 5, fc='#222', ec='#000'))
    pin(ax, 70, 74.5, '', C['sda'])
    pin(ax, 74, 74.5, '', C['scl'])
    ax.text(70, 70.5, '20\nSDA', ha='center', va='top', fontsize=8.5, weight='bold', color='white')
    ax.text(74.5, 70.5, '21\nSCL', ha='center', va='top', fontsize=8.5, weight='bold', color='white')
    ax.text(72, 63, 'cabecera COMMUNICATION', ha='center', fontsize=7.5, color='white')
    ax.text(58, 53, 'En las placas R3, SDA y SCL\ntambién están junto a AREF:\nsirven igual', ha='center',
            fontsize=8, color='white', style='italic')
    # Power header: 5V, GND
    ax.add_patch(Rectangle((48, 37), 14, 5, fc='#222', ec='#000'))
    pin(ax, 53, 39.5, '', C['5v'])
    pin(ax, 58, 39.5, '', C['gnd'])
    ax.text(53, 43.5, '5V', ha='center', fontsize=8.5, weight='bold', color='white')
    ax.text(58, 43.5, 'GND', ha='center', fontsize=8.5, weight='bold', color='white')
    ax.text(70, 39, 'cabecera\nPOWER', ha='center', va='center', fontsize=7.5, color='white')

    # PCA9685 (pin order of the drawing chosen so that no wires cross: follow the labels)
    box(ax, 104, 40, 34, 36, 'PCA9685', '#1f4e9a', 'dirección I2C 0x40')
    for t, c, y in [('SDA', C['sda'], 64), ('SCL', C['scl'], 59), ('GND', C['gnd'], 54), ('VCC', C['5v'], 49)]:
        pin(ax, 106, y, t, c, side='left')
    ax.add_patch(Rectangle((115, 76), 12, 4.5, fc='#2f80ed', ec='#0d2a5c'))
    ax.text(118, 78.2, 'V+', ha='center', va='center', color='white', weight='bold', fontsize=9)
    ax.text(124, 78.2, 'GND', ha='center', va='center', color='white', weight='bold', fontsize=8)
    ax.text(124, 46, 'canales 0-5:\n6 servos DS3225\n(página 2)', ha='center', fontsize=9, color='white')

    # Logic wires
    wire(ax, [(70, 74.5), (70, 80), (96, 80), (96, 64), (106, 64)], C['sda'], ((83, 81.3), 'SDA'))
    wire(ax, [(74, 74.5), (74, 77), (93, 77), (93, 59), (106, 59)], C['scl'], ((86, 73.8), 'SCL'))
    wire(ax, [(58, 39.5), (58, 33), (99, 33), (99, 54), (106, 54)], C['gnd'], ((80, 34.4), 'GND'))
    wire(ax, [(53, 39.5), (53, 29), (102, 29), (102, 49), (106, 49)], C['5v'], ((80, 25.6), '5V lógica (Mega → VCC)'))

    # Servo power
    box(ax, 132, 86, 25, 12, 'UBEC 5-6 V', '#8e44ad', 'o fuente de 5-6 V')
    wire(ax, [(136, 86), (136, 84), (118, 84), (118, 80.5)], C['5v'], ((128, 85.2), '+'))
    wire(ax, [(152, 86), (152, 82.5), (124, 82.5), (124, 80.5)], C['gnd'], ((146, 79.5), '−'))
    box(ax, 132, 14, 25, 14, 'Batería LiPo 2S', '#c0392b', 'con su interruptor\n(solo si se usa el UBEC)')
    wire(ax, [(150, 28), (150, 82)], C['vbat'], ((150, 55), '7.4 V'))
    wire(ax, [(150, 82.5), (150, 86)], C['vbat'])

    notes = [
        ('Lógica:', '5V de la Mega → VCC de la PCA9685 (la Mega trabaja a 5 V; la PCA9685 admite 2.3-5.5 V).'),
        ('I2C:', 'pin 20 (SDA) → SDA y pin 21 (SCL) → SCL. Mismo bus y misma dirección (0x40) que con la Raspberry.'),
        ('Potencia de los servos:', 'SIEMPRE por el bornero V+/GND desde el UBEC (jumper en 5.0 o 6.0 V, nunca 7.4 V)'
         ' o una fuente de 5-6 V. NUNCA del pin 5V de la Mega: el USB no da corriente para 6 servos.'),
        ('GND común:', 'el GND de la Mega y el del UBEC quedan unidos a través de la PCA9685 (su GND lógico y el del '
         'bornero están conectados en la placa).'),
        ('Placa:', 'Mega original → /dev/ttyACM0. Clon con chip CH340 → /dev/ttyUSB0 (la vuestra, comprobado el '
         '2026-12-15).'),
    ]
    y = 20
    for k, v in notes:
        lines = textwrap.wrap(v, 115)
        ax.text(5, y, k, fontsize=9.5, weight='bold', va='top')
        ax.text(32, y, '\n'.join(lines), fontsize=9.5, va='top', linespacing=1.3)
        y -= 2.6 * len(lines) + 1.0
    pdf.savefig(fig); plt.close(fig)


def page_servos(pdf):
    fig = plt.figure(figsize=A4)
    fig.text(0.04, 0.94, 'Qué servo va en cada canal de la PCA9685', fontsize=17, weight='bold')
    ax = fig.add_axes([0.04, 0.38, 0.92, 0.53]); ax.axis('off')
    ax.imshow(mpimg.imread(OUT / 'pca9685_servos.png'))
    fig.text(0.04, 0.60, 'Con la Mega, estos 4 pines van a\n5V, GND, 20 (SDA) y 21 (SCL)\nde la Mega (página 1),\nno a la Raspberry.',
             fontsize=9, color='#b00020', weight='bold')
    rows = [('0', 'right_hip_joint', 'Cadera (coxa) derecha'), ('1', 'right_femur_joint', 'Fémur derecho'),
            ('2', 'right_tibia_joint', 'Tibia derecha'), ('3', 'left_hip_joint', 'Cadera (coxa) izquierda'),
            ('4', 'left_femur_joint', 'Fémur izquierdo'), ('5', 'left_tibia_joint', 'Tibia izquierda')]
    ax2 = fig.add_axes([0.04, 0.05, 0.55, 0.3]); ax2.axis('off')
    t = ax2.table(cellText=[list(r) for r in rows], colLabels=['Canal', 'Joint (servos.yaml)', 'Servo'],
                  loc='upper left', cellLoc='left', colWidths=[0.12, 0.4, 0.48])
    t.auto_set_font_size(False); t.set_fontsize(10.5); t.scale(1, 1.6)
    for (r, c), cell in t.get_celld().items():
        if r == 0:
            cell.set_text_props(weight='bold'); cell.set_facecolor('#e8ecf1')
        elif c == 2:
            cell.set_text_props(color='#c0392b' if int(rows[r - 1][0]) < 3 else '#1f4e9a', weight='bold')
    fig.text(0.62, 0.33, 'Conector de cada servo', fontsize=12, weight='bold')
    for k, (col, t_, c) in enumerate([('marrón', 'GND (fila del borde de la placa)', '#6e3b1f'),
                                      ('rojo', 'V+ (fila del medio)', '#e74c3c'),
                                      ('naranja', 'señal PWM (fila de dentro)', '#f39c12')]):
        y = 0.28 - k * 0.045
        fig.patches.append(Rectangle((0.62, y - 0.01), 0.03, 0.025, transform=fig.transFigure, fc=c, ec='black'))
        fig.text(0.66, y, f'{col} → {t_}', fontsize=10.5, va='bottom')
    fig.text(0.62, 0.10, 'El orden de los canales es el de servos.yaml (propuesto,\n'
             'sin confirmar con el cableado real). Si enchufáis otro\n'
             'orden, cambiad el "channel" de ese joint en el YAML.', fontsize=9.5, color='#555')
    pdf.savefig(fig); plt.close(fig)


def page_steps(pdf):
    fig = plt.figure(figsize=A4)
    fig.text(0.04, 0.94, 'Paso a paso', fontsize=17, weight='bold')
    steps = [
        ('1. Flashear la Mega (una vez)',
         ['./arduino-ide_2.3.6_Linux_64bit.AppImage --no-sandbox      (abre el Arduino IDE)',
          'File → Open → stair_climber_bringup/arduino/calleja_pca9685_slave/calleja_pca9685_slave.ino',
          'Tools → Board → Arduino AVR Boards → "Arduino Mega or Mega 2560"; Processor: ATmega2560',
          'Tools → Port → /dev/ttyUSB0 (o /dev/ttyACM0)  →  Upload',
          'Opcional: Serial Monitor a 115200 → al reiniciar escribe "READY calleja_pca9685_slave 1 1" '
          '(el último 1 = PCA9685 detectada). Escribe P y responde "OK 1".',
          'CIERRA el Serial Monitor antes de lanzar la GUI: solo un programa puede usar el puerto.']),
        ('2. Cablear (página 1) y comprobar antes de dar potencia',
         ['Jumper del UBEC en 5.0 o 6.0 V (nunca 7.4 V). Medir con el polímetro sin nada conectado.',
          'Mega → PCA9685: 5V→VCC, GND→GND, 20→SDA, 21→SCL. Servos en los canales 0-5 (página 2).',
          'Robot sobre un soporte, con las piernas en el aire: los servos se mueven solos.']),
        ('3. Lanzar la GUI en el portátil',
         ['source ~/calleja_ws/install/setup.bash',
          'ros2 launch stair_climber_bringup servo_calibration_arduino.launch.py port:=/dev/ttyUSB0',
          'Arriba, en verde: "Arduino ... y PCA9685 conectadas". En rojo, el mensaje dice qué revisar.',
          'Al abrir el puerto la Mega se reinicia (≈ 2 s); después todos los servos van a 90° (1500 µs).']),
        ('4. Calibrar servo a servo (igual que con la Raspberry)',
         ['Montaje a 90° → sentido de giro → ajuste fino del offset → recorrido entre los límites del URDF.',
          'PARAR congela todos los servos. Al final, Guardar escribe offset_rad e inverted en servos.yaml',
          '(del portátil, en el código fuente). Súbelo al repo: la Raspberry lo usará con git pull.']),
        ('Por qué la calibración sirve luego en la Raspberry',
         ['El sketch configura la PCA9685 y convierte µs en cuentas igual que lsrc_hardware (driver de la Pi), y la '
          'GUI convierte ángulos en µs con los mismos min/max_pulse_us y range_rad del YAML. Con la misma placa '
          'PCA9685 y los mismos servos, los pulsos son idénticos.',
          'Si se cambia de placa PCA9685, su oscilador puede variar unos % (hipótesis): conviene repetir el ajuste fino.']),
    ]
    y = 0.88
    for title, lines in steps:
        fig.text(0.04, y, title, fontsize=12.5, weight='bold', color='#1f4e9a')
        y -= 0.04
        for line in lines:
            mono = line.startswith(('source', 'ros2', './arduino'))
            fig.text(0.06, y, ('$ ' if mono else '• ') + line, fontsize=9.6,
                     family='monospace' if mono else None, wrap=True)
            y -= 0.032
        y -= 0.015
    pdf.savefig(fig); plt.close(fig)


if __name__ == '__main__':
    with PdfPages(OUT / 'arduino_mega_calibracion.pdf') as pdf:
        page_wiring(pdf)
        page_servos(pdf)
        page_steps(pdf)
