#!/usr/bin/env python3
"""PDF of the servo setup with an Arduino Mega 2560 instead of the Raspberry Pi (arduino_mega_calibration.pdf).

Channels and pulses: stair_climber_description/config/servos.yaml. Sketch: stair_climber_bringup/arduino/
calleja_pca9685_slave. Uses pca9685_servos.png (generar_figuras.py). The original Spanish edition is
spanish/arduino_mega_calibracion.pdf. Regenerate:

  python3 docs/cableado/generar_pdf_arduino.py        (needs matplotlib)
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
    ax.text(5, 107, 'Calleja: servo setup with an Arduino Mega 2560', fontsize=17, weight='bold')
    ax.text(5, 103.5, 'To assemble and calibrate the servos from the laptop when the Raspberry Pi is not '
                      'there. The Mega replaces the Raspberry Pi: only\nthe 4 wires of the PCA9685 change.', fontsize=10.5, color='#333')

    # Laptop
    box(ax, 4, 52, 26, 22, 'Laptop', '#555', 'Calibration GUI\n(ROS 2 on the laptop)')
    # Arduino Mega (schematic, not to scale)
    box(ax, 42, 36, 44, 52, 'Arduino Mega 2560', '#00818a', 'diagram, not to scale')
    ax.add_patch(Rectangle((40, 59), 6, 8, fc='#b0b6bb', ec='#555', zorder=4))
    ax.text(48, 63, 'USB-B', va='center', fontsize=8, color='white', zorder=5)
    wire(ax, [(30, 63), (40, 63)], C['usb'], ((35, 65.5), 'USB'))
    # Communication header: 20 SDA, 21 SCL
    ax.add_patch(Rectangle((66, 72), 12, 5, fc='#222', ec='#000'))
    pin(ax, 70, 74.5, '', C['sda'])
    pin(ax, 74, 74.5, '', C['scl'])
    ax.text(70, 70.5, '20\nSDA', ha='center', va='top', fontsize=8.5, weight='bold', color='white')
    ax.text(74.5, 70.5, '21\nSCL', ha='center', va='top', fontsize=8.5, weight='bold', color='white')
    ax.text(72, 63, 'COMMUNICATION header', ha='center', fontsize=7.5, color='white')
    ax.text(58, 53, 'On R3 boards, SDA and SCL\nare also next to AREF:\nthey work the same', ha='center',
            fontsize=8, color='white', style='italic')
    # Power header: 5V, GND
    ax.add_patch(Rectangle((48, 37), 14, 5, fc='#222', ec='#000'))
    pin(ax, 53, 39.5, '', C['5v'])
    pin(ax, 58, 39.5, '', C['gnd'])
    ax.text(53, 43.5, '5V', ha='center', fontsize=8.5, weight='bold', color='white')
    ax.text(58, 43.5, 'GND', ha='center', fontsize=8.5, weight='bold', color='white')
    ax.text(70, 39, 'POWER\nheader', ha='center', va='center', fontsize=7.5, color='white')

    # PCA9685 (pin order of the drawing chosen so that no wires cross: follow the labels)
    box(ax, 104, 40, 34, 36, 'PCA9685', '#1f4e9a', 'I2C address 0x40')
    for t, c, y in [('SDA', C['sda'], 64), ('SCL', C['scl'], 59), ('GND', C['gnd'], 54), ('VCC', C['5v'], 49)]:
        pin(ax, 106, y, t, c, side='left')
    ax.add_patch(Rectangle((115, 76), 12, 4.5, fc='#2f80ed', ec='#0d2a5c'))
    ax.text(118, 78.2, 'V+', ha='center', va='center', color='white', weight='bold', fontsize=9)
    ax.text(124, 78.2, 'GND', ha='center', va='center', color='white', weight='bold', fontsize=8)
    ax.text(124, 46, 'channels 0-5:\n6 DS3225 servos\n(page 2)', ha='center', fontsize=9, color='white')

    # Logic wires
    wire(ax, [(70, 74.5), (70, 80), (96, 80), (96, 64), (106, 64)], C['sda'], ((83, 81.3), 'SDA'))
    wire(ax, [(74, 74.5), (74, 77), (93, 77), (93, 59), (106, 59)], C['scl'], ((86, 73.8), 'SCL'))
    wire(ax, [(58, 39.5), (58, 33), (99, 33), (99, 54), (106, 54)], C['gnd'], ((80, 34.4), 'GND'))
    wire(ax, [(53, 39.5), (53, 29), (102, 29), (102, 49), (106, 49)], C['5v'], ((80, 25.6), '5V logic (Mega → VCC)'))

    # Servo power
    box(ax, 132, 86, 25, 12, 'UBEC 5-6 V', '#8e44ad', 'or a 5-6 V supply')
    wire(ax, [(136, 86), (136, 84), (118, 84), (118, 80.5)], C['5v'], ((128, 85.2), '+'))
    wire(ax, [(152, 86), (152, 82.5), (124, 82.5), (124, 80.5)], C['gnd'], ((146, 79.5), '−'))
    box(ax, 132, 14, 25, 14, '2S LiPo battery', '#c0392b', 'with its switch\n(only if the UBEC is used)')
    wire(ax, [(150, 28), (150, 82)], C['vbat'], ((150, 55), '7.4 V'))
    wire(ax, [(150, 82.5), (150, 86)], C['vbat'])

    notes = [
        ('Logic:', ('5V from the Mega → VCC of the PCA9685 (the Mega works at 5 V; the PCA9685 accepts '
                     '2.3-5.5 V).')),
        ('I2C:', ('pin 20 (SDA) → SDA and pin 21 (SCL) → SCL. Same bus and same address (0x40) as with the '
                  'Raspberry Pi.')),
        ('Servo power:', 'ALWAYS through the V+/GND terminal block from the UBEC (jumper at 5.0 '
                                    "or 6.0 V, never 7.4 V) or a 5-6 V supply. NEVER from the Mega's 5V pin: "
                                    'USB cannot supply 6 servos.'),
        ('Common GND:', 'the Mega GND and the UBEC GND are joined through the PCA9685 (its logic GND and the '
                       'terminal block GND are connected on the board).'),
        ('Board:', 'Original Mega → /dev/ttyACM0. Clone with a CH340 chip → /dev/ttyUSB0 (ours, checked on '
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
    fig.text(0.04, 0.94, 'Which servo goes on each PCA9685 channel', fontsize=17, weight='bold')
    ax = fig.add_axes([0.04, 0.38, 0.92, 0.53]); ax.axis('off')
    ax.imshow(mpimg.imread(OUT / 'pca9685_servos.png'))
    fig.text(0.04, 0.60, ('With the Mega, these 4 pins go to\n5V, GND, 20 (SDA) and 21 (SCL)\nof the Mega '
                          '(page 1),\nnot to the Raspberry Pi.'),
             fontsize=9, color='#b00020', weight='bold')
    rows = [('0', 'right_hip_joint', 'Right hip (coxa)'), ('1', 'right_femur_joint', 'Right femur'),
            ('2', 'right_tibia_joint', 'Right tibia'), ('3', 'left_hip_joint', 'Left hip (coxa)'),
            ('4', 'left_femur_joint', 'Left femur'), ('5', 'left_tibia_joint', 'Left tibia')]
    ax2 = fig.add_axes([0.04, 0.05, 0.55, 0.3]); ax2.axis('off')
    t = ax2.table(cellText=[list(r) for r in rows], colLabels=['Channel', 'Joint (servos.yaml)', 'Servo'],
                  loc='upper left', cellLoc='left', colWidths=[0.12, 0.4, 0.48])
    t.auto_set_font_size(False); t.set_fontsize(10.5); t.scale(1, 1.6)
    for (r, c), cell in t.get_celld().items():
        if r == 0:
            cell.set_text_props(weight='bold'); cell.set_facecolor('#e8ecf1')
        elif c == 2:
            cell.set_text_props(color='#c0392b' if int(rows[r - 1][0]) < 3 else '#1f4e9a', weight='bold')
    fig.text(0.62, 0.33, 'Connector of each servo', fontsize=12, weight='bold')
    for k, (col, t_, c) in enumerate([('brown', 'GND (row at the board edge)', '#6e3b1f'),
                                      ('red', 'V+ (middle row)', '#e74c3c'),
                                      ('orange', 'PWM signal (inner row)', '#f39c12')]):
        y = 0.28 - k * 0.045
        fig.patches.append(Rectangle((0.62, y - 0.01), 0.03, 0.025, transform=fig.transFigure, fc=c, ec='black'))
        fig.text(0.66, y, f'{col} → {t_}', fontsize=10.5, va='bottom')
    fig.text(0.62, 0.10, 'The channel order is the one in servos.yaml (proposed,\nnot confirmed against the '
                         'real wiring). If you plug in another\norder, change that joint\'s "channel" in the '
                         'YAML.', fontsize=9.5, color='#555')
    pdf.savefig(fig); plt.close(fig)


def page_steps(pdf):
    fig = plt.figure(figsize=A4)
    fig.text(0.04, 0.94, 'Step by step', fontsize=17, weight='bold')
    steps = [
        ('1. Flash the Mega (once)',
         ['./arduino-ide_2.3.6_Linux_64bit.AppImage --no-sandbox      (opens the Arduino IDE)',
          'File → Open → stair_climber_bringup/arduino/calleja_pca9685_slave/calleja_pca9685_slave.ino',
          'Tools → Board → Arduino AVR Boards → "Arduino Mega or Mega 2560"; Processor: ATmega2560',
          'Tools → Port → /dev/ttyUSB0 (or /dev/ttyACM0)  →  Upload',
          'Optional: Serial Monitor at 115200 → on reset it prints "READY calleja_pca9685_slave 1 1" (the '
          'last 1 = PCA9685 detected). Type P and it answers "OK 1".',
          'CLOSE the Serial Monitor before launching the GUI: only one program can use the port.']),
        ('2. Wire it (page 1) and check before powering',
         ['UBEC jumper at 5.0 or 6.0 V (never 7.4 V). Measure with the multimeter with nothing connected.',
          'Mega → PCA9685: 5V→VCC, GND→GND, 20→SDA, 21→SCL. Servos on channels 0-5 (page 2).',
          'Robot on a stand, with the legs in the air: the servos move on their own.']),
        ('3. Launch the GUI on the laptop',
         ['source ~/calleja_ws/install/setup.bash',
          'ros2 launch stair_climber_bringup servo_calibration_arduino.launch.py port:=/dev/ttyUSB0',
          ('At the top, in green: "Arduino ... y PCA9685 conectadas" (connected). In red, the message says '
           'what to check.'),
          'When the port opens the Mega resets (≈ 2 s); then all the servos go to 90° (1500 µs).']),
        ('4. Calibrate servo by servo (same as with the Raspberry Pi)',
         ['Mount at 90° → direction of rotation → fine offset adjustment → sweep between the URDF limits.',
          ('PARAR (stop) freezes all the servos. At the end, Guardar (save) writes offset_rad and inverted to '
           'servos.yaml'),
          ('(on the laptop, in the source tree). Push it to the repo: the Raspberry Pi will use it after git '
           'pull.')]),
        ('Why the calibration then works on the Raspberry Pi',
         ['The sketch configures the PCA9685 and converts µs to counts the same way as lsrc_hardware (the Pi '
          'driver), and the GUI converts angles to µs with the same min/max_pulse_us and range_rad from the '
          'YAML. With the same PCA9685 board and the same servos, the pulses are identical.',
          ('If the PCA9685 board is changed, its oscillator may differ by a few % (hypothesis): repeat the '
           'fine adjustment.')]),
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
    with PdfPages(OUT / 'arduino_mega_calibration.pdf') as pdf:
        page_wiring(pdf)
        page_servos(pdf)
        page_steps(pdf)
