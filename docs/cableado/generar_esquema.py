#!/usr/bin/env python3
"""Generate wiring_diagram.pdf, the English edition of the team's wiring diagram.

The original (spanish/esquema_conexiones.pdf, 9-Dec-2026) was made by hand in HTML and has no source in the
repo. This script redraws the same 4 pages (power, signals, pin tables, checklist) as HTML + inline SVG and
Google Chrome (headless) prints them to PDF, so the text stays machine-readable. Pins and channels must match
generar_figuras.py, stair_climber_sensors and stair_climber_description/config/servos.yaml.

Usage: python3 docs/cableado/generar_esquema.py
Output: docs/cableado/wiring_diagram.pdf
"""
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_PDF = os.path.join(HERE, 'wiring_diagram.pdf')

BAT, V5, GND, I2C, SIG = '#d62728', '#e69500', '#333333', '#2f6fd6', '#1a9a5a'


def box(x, y, w, h, title, *lines, bold=True):
    t = [f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="4" class="bx"/>',
         f'<text x="{x + w / 2}" y="{y + 17}" class="{"bt" if bold else "st"}">{title}</text>']
    for k, ln in enumerate(lines):
        t.append(f'<text x="{x + w / 2}" y="{y + 31 + 11 * k}" class="st">{ln}</text>')
    return ''.join(t)


def wire(points, color, width=2.2, dash=False):
    pts = ' '.join(f'{x},{y}' for x, y in points)
    d = ' stroke-dasharray="5,4"' if dash else ''
    return f'<polyline points="{pts}" fill="none" stroke="{color}" stroke-width="{width}"{d}/>'


def label(x, y, text, color='#555', anchor='start', size=8, weight='normal'):
    return (f'<text x="{x}" y="{y}" fill="{color}" font-size="{size}" text-anchor="{anchor}" '
            f'font-weight="{weight}">{text}</text>')


def dot(x, y, color):
    return f'<circle cx="{x}" cy="{y}" r="3.2" fill="{color}"/>'


def power_svg():
    s = []
    s.append(box(20, 120, 115, 58, 'LiPo 2S battery', '7.4 V · 2200 mAh', '8.4 V charged', 'XT60 connector'))
    s.append(box(165, 128, 85, 40, 'Switch', 'ON-OFF, on the +'))
    s.append(box(300, 20, 120, 52, 'UBEC 8 A', 'jumper at 5.0 V', 'never at 7.4 V'))
    s.append(box(300, 175, 120, 52, '5 V converter', 'USB-A output', 'input 6-24 V · 3 A'))
    s.append(box(470, 20, 125, 52, 'PCA9685 board', 'V+ / GND terminal block', '(blue, screw)'))
    s.append(box(470, 175, 125, 52, 'Raspberry Pi 3B', 'micro-USB input', 'needs 5 V · 2.5 A'))
    s.append(box(645, 20, 75, 58, '6 servos', 'DS3225', 'plugged into', 'the board'))
    # battery + through the switch, then the soldered + splice
    s.append(wire([(135, 148), (165, 148)], BAT, 3))
    s.append(label(140, 140, '7.4 V', BAT, weight='bold'))
    s.append(wire([(250, 148), (270, 148)], BAT, 3))
    s.append(dot(270, 148, BAT))
    s.append(wire([(270, 148), (270, 46), (300, 46)], BAT, 3))
    s.append(wire([(270, 148), (270, 201), (300, 201)], BAT, 3))
    s.append(label(276, 166, '+ splice, soldered', BAT, size=7.5))
    # 5 V outputs
    s.append(wire([(420, 46), (470, 46)], V5, 3))
    s.append(label(425, 40, '5 V', V5, weight='bold'))
    s.append(wire([(420, 201), (470, 201)], V5, 3))
    s.append(label(423, 195, '5 V USB', V5, size=7.5, weight='bold'))
    s.append(label(445, 245, 'USB-A → micro-USB cable', '#555', 'middle', 7))
    s.append(wire([(595, 46), (645, 46)], V5, 3))
    s.append(label(612, 40, '×6', '#555'))
    # I2C between the Pi and the PCA9685
    s.append(wire([(532, 175), (532, 72)], I2C, 2, dash=True))
    s.append(label(537, 125, 'I2C (diagram 2)', I2C, size=7.5))
    # common GND
    s.append(wire([(77, 178), (77, 260), (360, 260)], GND, 2.4))
    s.append(label(85, 252, 'GND', GND, weight='bold'))
    s.append(dot(360, 260, GND))
    s.append(wire([(360, 227), (360, 260)], GND, 2.4))
    s.append(wire([(360, 260), (610, 260), (610, 64), (595, 64)], GND, 2.4))
    s.append(dot(532, 260, GND))
    s.append(wire([(532, 227), (532, 260)], GND, 2.4))
    s.append(wire([(420, 64), (470, 64)], GND, 2.4))
    s.append(wire([(300, 64), (285, 64), (285, 260)], GND, 2.4))
    s.append(wire([(300, 217), (285, 217)], GND, 2.4))
    s.append(dot(285, 217, GND))
    s.append(dot(285, 260, GND))
    s.append(label(330, 278, '− splice, soldered', GND, size=7.5))
    return f'<svg viewBox="0 0 740 290" class="dia">{"".join(s)}</svg>'


def signals_svg():
    s = []
    # PCA9685 on the left
    s.append(f'<rect x="80" y="20" width="110" height="110" rx="4" class="bx"/>')
    s.append(label(86, 37, 'PCA9685', '#222', 'start', 9, 'bold'))
    s.append(label(100, 60, 'I2C address', '#555', size=7.5))
    s.append(label(100, 71, '0x40', '#555', size=7.5))
    for k, p in enumerate(['VCC', 'SDA', 'SCL', 'GND']):
        s.append(label(186, 37 + 24 * k, p, '#222', 'end', 8, 'bold'))
    s.append(label(8, 36, 'V+ from', V5, size=8, weight='bold'))
    s.append(label(8, 60, 'the UBEC', V5, size=8, weight='bold'))
    s.append(wire([(8, 46), (80, 46)], V5, 2.4))
    s.append(box(80, 160, 110, 40, '6 servos', 'brown · red · orange'))
    s.append(wire([(135, 130), (135, 160)], SIG, 2))
    s.append(label(140, 150, 'channels 0-5', '#555', size=7))
    s.append(box(80, 235, 110, 40, 'Camera v1.3', 'CSI connector'))
    # Raspberry Pi header in the middle
    s.append(f'<rect x="290" y="20" width="250" height="270" rx="4" class="bx"/>')
    s.append(label(415, 285, 'Raspberry Pi 3B', '#222', 'middle', 9, 'bold'))
    left = [('pin 1 · 3.3V', 37, I2C), ('pin 3 · SDA', 61, I2C), ('pin 5 · SCL', 85, I2C), ('pin 6 · GND', 109, GND)]
    for t, y, c in left:
        s.append(label(298, y, t, '#222', size=8))
        s.append(wire([(190, y - 3), (290, y - 3)], c, 2))
    for t, y in [('3.3 V', 31), ('SDA', 55), ('SCL', 79), ('GND', 103)]:
        s.append(label(205, y, t, '#777', size=7))
    s.append(label(298, 255, 'CSI', '#222', size=8))
    s.append(wire([(190, 252), (290, 252)], SIG, 2))
    s.append(label(200, 245, 'CSI ribbon cable', '#777', size=7))
    right = [('5V · pin 2', 37, 'VCC', V5), ('GND · pin 14', 61, 'GND', GND), ('GPIO23 · pin 16', 85, 'TRIG', SIG),
             ('GPIO24 · pin 18', 109, 'ECHO', SIG)]
    for t, y, p, c in right:
        s.append(label(532, y, t, '#222', 'end', 8))
        s.append(wire([(540, y - 3), (620, y - 3)], c, 2))
        s.append(label(628, y, p, '#222', size=8))
    s.append(f'<rect x="620" y="20" width="110" height="100" rx="4" class="bx"/>')
    s.append(label(700, 37, 'HC-SR04', '#222', 'middle', 9, 'bold'))
    s.append(label(676, 82, 'ECHO outputs 5 V:', '#555', 'middle', 7))
    s.append(label(676, 92, 'the divider brings', '#555', 'middle', 7))
    s.append(label(676, 102, 'it down to 3.3 V', '#555', 'middle', 7))
    # divider on ECHO
    s.append(f'<rect x="572" y="101" width="18" height="7" fill="white" stroke="{SIG}"/>')
    s.append(label(581, 97, '1 kΩ', '#555', 'middle', 7))
    s.append(wire([(560, 106), (560, 124)], GND, 1.4))
    s.append(f'<rect x="556" y="124" width="8" height="12" fill="white" stroke="{GND}"/>')
    s.append(label(568, 145, '2 kΩ to GND', '#555', size=7))
    # button
    for t, y in [('GPIO17 · pin 11', 160), ('GND · pin 9', 184)]:
        s.append(label(532, y, t, '#222', 'end', 8))
        s.append(wire([(540, y - 3), (620, y - 3)], SIG if 'GPIO' in t else GND, 2))
    s.append(box(620, 150, 110, 40, 'Start/stop button', 'push button, no resistor'))
    # LEDs
    leds = [('GPIO27 · pin 13', 214, 'green LED +'), ('GPIO22 · pin 15', 238, 'red LED +'),
            ('GPIO5 · pin 29', 262, 'yellow LED +')]
    s.append(label(590, 203, '330 Ω', '#555', 'middle', 7))
    for t, y, led in leds:
        s.append(label(532, y, t, '#222', 'end', 8))
        s.append(wire([(540, y - 3), (620, y - 3)], SIG, 2))
        s.append(f'<rect x="580" y="{y - 7}" width="20" height="8" fill="white" stroke="{SIG}"/>')
        s.append(label(628, y, led, '#222', size=8))
    s.append(label(532, 284, 'GND · pin 39', '#222', 'end', 8))
    s.append(wire([(540, 281), (620, 281)], GND, 2))
    s.append(label(628, 284, '− legs together', '#222', size=8))
    s.append(f'<rect x="620" y="200" width="110" height="92" rx="4" fill="none" stroke="#999"/>')
    return f'<svg viewBox="0 0 740 300" class="dia">{"".join(s)}</svg>'


PIN_ROWS = [
    ('1', '3.3V', I2C, 'PCA9685 VCC'), ('2', '5V', V5, 'HC-SR04 VCC'), ('3', 'GPIO2 SDA', I2C, 'PCA9685 SDA'),
    ('5', 'GPIO3 SCL', I2C, 'PCA9685 SCL'), ('6', 'GND', GND, 'PCA9685 GND'), ('9', 'GND', GND, 'Button'),
    ('11', 'GPIO17', SIG, 'Button'), ('13', 'GPIO27', SIG, '330 Ω → green LED'), ('14', 'GND', GND, 'HC-SR04 GND'),
    ('15', 'GPIO22', SIG, '330 Ω → red LED'), ('16', 'GPIO23', SIG, 'HC-SR04 TRIG'),
    ('18', 'GPIO24', SIG, 'HC-SR04 ECHO (through 1 kΩ, with 2 kΩ to GND)'), ('29', 'GPIO5', SIG, '330 Ω → yellow LED'),
    ('39', 'GND', GND, '− legs of the LEDs'), ('CSI', 'connector', SIG, 'Camera v1.3'),
]
SERVO_ROWS = [('0', 'Left hip'), ('1', 'Left femur'), ('2', 'Left tibia'), ('3', 'Right hip'), ('4', 'Right femur'),
              ('5', 'Right tibia')]
CHECKS = [
    'UBEC jumper at <b>5.0 V</b>. <span class="red">Never at 7.4 V</span>: it would burn the servos.',
    'Check with the multimeter, with nothing connected, that the UBEC gives 5 V and the converter gives 5 V.',
    'All <b>GNDs tied together</b>: battery, UBEC, converter, PCA9685 board and Raspberry Pi.',
    'Splices soldered, always with <b>heat-shrink</b>. A bare + and − touching each other with the LiPo make a '
    'short circuit.',
    'No 5 V on the GPIOs: the HC-SR04 ECHO always through the divider (1 kΩ + 2 kΩ).',
    'The battery is charged outside the robot, with its charger and the balance lead. Below about 7 V the UBEC '
    'shuts down: charge it before every test.',
]


def html():
    legend = ''.join(f'<span><i style="background:{c}"></i>{t}</span>' for c, t in [
        (BAT, 'Battery, 7.4-8.4 V'), (V5, '5V'), (GND, 'GND (negative)'), (I2C, 'I2C (commands to the servos)'),
        (SIG, 'Signals (sensor, button, LEDs, camera)')])
    pins = ''.join(f'<tr><td>{a}</td><td class="mono">{b}</td><td><i class="d" style="background:{c}"></i>{d}</td>'
                   f'</tr>' for a, b, c, d in PIN_ROWS)
    servos = ''.join(f'<tr><td>{a}</td><td>{b}</td></tr>' for a, b in SERVO_ROWS)
    checks = ''.join(f'<li>{c}</li>' for c in CHECKS)
    return f'''<!DOCTYPE html><html lang="en"><head><meta charset="utf-8"><title>Calleja wiring diagram</title>
<style>
@page {{ size: A4 landscape; margin: 0; }}
html, body {{ margin: 0; }}
body {{ font-family: "DejaVu Sans", Arial, sans-serif; color: #222; font-size: 9pt; background: #f4f5f7;
        -webkit-print-color-adjust: exact; print-color-adjust: exact; }}
.page {{ padding: 11mm 16mm; height: 210mm; box-sizing: border-box; overflow: hidden; }}
h1 {{ font-size: 17pt; margin: 0 0 2mm 0; }}
h2 {{ font-size: 10.5pt; margin: 4mm 0 2mm 0; }}
.sub {{ color: #555; line-height: 1.45; margin-bottom: 3mm; }}
.legend span {{ margin-right: 6mm; font-size: 8pt; color: #444; }}
.legend i {{ display: inline-block; width: 7mm; height: 2px; vertical-align: middle; margin-right: 1.5mm; }}
.card {{ background: white; border: 1px solid #ddd; border-radius: 3mm; padding: 4mm 5mm; }}
.dia {{ width: 100%; }}
.dia text {{ font-family: "DejaVu Sans", Arial, sans-serif; }}
.bx {{ fill: white; stroke: #333; stroke-width: 1.2; }}
.bt {{ font-size: 8.5px; font-weight: bold; text-anchor: middle; fill: #222; }}
.st {{ font-size: 7px; text-anchor: middle; fill: #666; }}
.note {{ color: #444; line-height: 1.45; margin-top: 2mm; }}
.pb {{ page-break-before: always; }}
.two {{ display: flex; gap: 4mm; align-items: flex-start; }}
.two .card {{ flex: 1; }}
table {{ border-collapse: collapse; width: 100%; font-size: 8pt; }}
th {{ text-align: left; color: #777; font-weight: normal; font-size: 7pt; border-bottom: 1px solid #ccc; padding: 1.2mm; }}
td {{ border-bottom: 1px solid #eee; padding: 1.2mm; }}
.mono {{ font-family: "DejaVu Sans Mono", monospace; font-size: 7.5pt; }}
i.d {{ display: inline-block; width: 2.2mm; height: 2.2mm; border-radius: 50%; margin-right: 1.5mm; }}
.small {{ font-family: "DejaVu Sans Mono", monospace; font-size: 7pt; color: #666; margin-top: 2mm; }}
ol li {{ margin-bottom: 1.6mm; line-height: 1.4; }}
.red {{ color: #d62728; font-weight: bold; }}
</style></head><body>
<div class="page">
<h1>Calleja wiring diagram</h1>
<div class="sub">How everything inside the robot's head is connected. First the power part (where the current
comes from) and then the signals (how the Raspberry Pi controls each thing).<br>
Version of 9-Dec-2026, with the DS3225 servos. English edition of <code>spanish/esquema_conexiones.pdf</code>.</div>
<div class="legend">{legend}</div>
<h2>1 · Power</h2>
<div class="card">{power_svg()}
<div class="note">The battery splits into two branches after the switch. The servos go through the UBEC and the
Raspberry Pi through the converter, so the Pi does not reboot when the servos pull. All the negatives (GND) are
joined in a single splice.</div></div>

</div>
<div class="page pb">
<h2>2 · Signals: the Raspberry Pi in charge</h2>
<div class="card">{signals_svg()}
<div class="note">The Raspberry Pi gives the commands and the PCA9685 board generates each servo's signal; the
servo power comes from the UBEC, never from the Pi. The button connects GPIO17 to GND when pressed (the Pi's
internal resistor is used). On each LED, the long leg (+) goes to the resistor and the short one (−) to
GND.</div></div>

</div>
<div class="page pb">
<div class="two">
<div class="card"><h2>Pin table of the Pi</h2>
<table><tr><th>PIN</th><th>NAME</th><th>GOES TO</th></tr>{pins}</table>
<div class="small">Proposed pins: they can change if something clashes, but then this table and the code have
to be updated.</div></div>
<div class="card"><h2>Servos on the PCA9685 board</h2>
<table><tr><th>CHANNEL</th><th>SERVO</th></tr>{servos}</table>
<div class="small">Proposed order: confirm it with Justo, who configures the controller.</div>
<div class="note">Each servo has 3 wires and plugs into its column of the board with the brown one on GND, the
red one on V+ and the orange one on the signal (PWM). If a cable does not reach, use a servo extension.</div>
<div class="note"><b>Note added in the English edition:</b> the final order, measured on the assembled robot on
16-Dec-2026, is the one in <code>stair_climber_description/config/servos.yaml</code>: channels 0-2 right hip,
femur and tibia; 3-5 left hip, femur and tibia.</div></div>
</div>

</div>
<div class="page pb">
<div class="card"><h2>Before plugging in the battery</h2><ol>{checks}</ol></div>
</div>
</body></html>'''


def main():
    chrome = shutil.which('google-chrome') or shutil.which('chromium') or shutil.which('chromium-browser')
    if not chrome:
        sys.exit('Google Chrome/Chromium not found')
    tmp = tempfile.mkdtemp(prefix='calleja_wiring_')
    page = os.path.join(tmp, 'wiring.html')
    with open(page, 'w', encoding='utf-8') as fh:
        fh.write(html())
    subprocess.run([chrome, '--headless=new', '--disable-gpu', f'--user-data-dir={tmp}/profile',
                    '--no-pdf-header-footer', '--print-to-pdf-no-header', f'--print-to-pdf={OUT_PDF}',
                    'file://' + page], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    shutil.rmtree(tmp, ignore_errors=True)
    print('written', OUT_PDF)


if __name__ == '__main__':
    main()
