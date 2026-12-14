#!/usr/bin/env python3
"""Figuras del montaje eléctrico (docs/cableado/README.md): conector GPIO de la Raspberry Pi 3B y placa PCA9685.

Los pines y canales salen del esquema de conexiones (esquema_conexiones.pdf, 9-dic-2026) y coinciden con el código:
stair_climber_sensors (HC-SR04 en GPIO23/24, LEDs en GPIO27/22) y stair_climber_description/config/servos.yaml
(canales 0-5). Si se cambia un pin, hay que cambiarlo aquí, en el PDF y en el código, y regenerar:

  python3 docs/cableado/generar_figuras.py        (necesita matplotlib)
"""
from pathlib import Path
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.patches import Circle, FancyBboxPatch, Rectangle  # noqa: F401

OUT = Path(__file__).resolve().parent
COL = {'5v': '#e08a00', '3v3': '#c0392b', 'gnd': '#34495e', 'i2c': '#2266cc', 'sig': '#1e8a5a', 'off': '#c8ccd0'}

# Raspberry Pi 40-pin header (Pi 2/3/4): name of each physical pin
NAMES = {1: '3V3', 2: '5V', 3: 'GPIO2 SDA', 4: '5V', 5: 'GPIO3 SCL', 6: 'GND', 7: 'GPIO4', 8: 'GPIO14', 9: 'GND',
         10: 'GPIO15', 11: 'GPIO17', 12: 'GPIO18', 13: 'GPIO27', 14: 'GND', 15: 'GPIO22', 16: 'GPIO23', 17: '3V3',
         18: 'GPIO24', 19: 'GPIO10', 20: 'GND', 21: 'GPIO9', 22: 'GPIO25', 23: 'GPIO11', 24: 'GPIO8', 25: 'GND',
         26: 'GPIO7', 27: 'ID_SD', 28: 'ID_SC', 29: 'GPIO5', 30: 'GND', 31: 'GPIO6', 32: 'GPIO12', 33: 'GPIO13',
         34: 'GND', 35: 'GPIO19', 36: 'GPIO16', 37: 'GPIO26', 38: 'GPIO20', 39: 'GND', 40: 'GPIO21'}
# Pins used by Calleja: (kind, what goes there)
USED = {1: ('3v3', 'PCA9685 VCC'), 2: ('5v', 'HC-SR04 VCC'), 3: ('i2c', 'PCA9685 SDA'), 5: ('i2c', 'PCA9685 SCL'),
        6: ('gnd', 'PCA9685 GND'), 9: ('gnd', 'Botón (otra pata)'), 11: ('sig', 'Botón inicio/parada'),
        13: ('sig', '330 Ω → LED verde +'), 14: ('gnd', 'HC-SR04 GND'), 15: ('sig', '330 Ω → LED rojo +'),
        16: ('sig', 'HC-SR04 TRIG'), 18: ('sig', 'HC-SR04 ECHO (por el divisor)'),
        29: ('sig', '330 Ω → LED amarillo +'), 39: ('gnd', 'Patas − de los 3 LEDs')}


def gpio():
    fig = plt.figure(figsize=(11, 9.2), dpi=100)
    # --- Inset: the board seen from above, turned so that the header is vertical on the right
    ax = fig.add_axes([0.0, 0.08, 0.25, 0.8]); ax.set_xlim(0, 60); ax.set_ylim(-8, 100); ax.axis('off'); ax.set_aspect('equal')
    ax.add_patch(FancyBboxPatch((5, 10), 48, 80, boxstyle='round,pad=0,rounding_size=3', fc='#2e8b57', ec='#1b5e3b', lw=2))
    ax.add_patch(Rectangle((45, 22), 6, 64, fc='#222', ec='#111'))                    # header
    ax.add_patch(Rectangle((44, 82), 8, 4, fc='none', ec='#f1c40f', lw=2.5))           # pin 1 end
    ax.annotate('pin 1', (52, 84), (52, 95), color='#b7950b', fontsize=11, weight='bold',
                arrowprops=dict(arrowstyle='->', color='#b7950b'))
    for x0, t in ((7, 'USB'), (21, 'USB'), (36, 'Ethernet')):
        ax.add_patch(Rectangle((x0, 3), 13 if t == 'USB' else 15, 12, fc='#b0b6bb', ec='#666'))
        ax.text(x0 + (6.5 if t == 'USB' else 7.5), 9, t, ha='center', va='center', fontsize=8)
    ax.add_patch(Rectangle((22, 45), 14, 3, fc='#ddd', ec='#666')); ax.text(29, 41, 'CSI (cámara)', ha='center', fontsize=8,
                                                                            color='white')
    ax.text(25, 65, 'Raspberry Pi 3B\nvista desde arriba', ha='center', fontsize=9, color='white', weight='bold')
    ax.text(29, 1, 'USB y Ethernet abajo:\nel pin 1 queda arriba\na la derecha', ha='center', va='top', fontsize=9)

    # --- Header: 20 rows. Odd pins on the inner column (left), even pins on the board edge (right)
    ax = fig.add_axes([0.25, 0.02, 0.75, 0.93]); ax.set_xlim(-60, 60); ax.set_ylim(-21.5, 1.8); ax.axis('off')
    ax.add_patch(FancyBboxPatch((-3.6, -20.6), 7.2, 20.2, boxstyle='round,pad=0,rounding_size=0.6', fc='#222', ec='#000'))
    ax.text(0, 1.1, 'Conector GPIO de 40 pines: qué va en cada pin', ha='center', fontsize=15, weight='bold')
    for row in range(20):
        y = -1 - row
        for side, pin in ((-1, 2 * row + 1), (1, 2 * row + 2)):
            kind, what = USED.get(pin, ('off', ''))
            x = side * 1.7
            ax.plot(x, y, 'o', ms=17, mfc=COL[kind], mec='#f1c40f' if pin == 1 else 'white', mew=2.5 if pin == 1 else 1)
            ax.text(x, y, str(pin), ha='center', va='center', fontsize=7.5, color='white', weight='bold')
            ax.text(side * 4.5, y, NAMES[pin], ha='right' if side < 0 else 'left', va='center', fontsize=9,
                    family='monospace', color='#222' if what else '#9aa0a6')
            if what:
                ax.plot([side * 17.5, side * 19.5], [y, y], color=COL[kind], lw=2)
                ax.text(side * 20, y, what, ha='right' if side < 0 else 'left', va='center', fontsize=10.5,
                        color='white', weight='bold', bbox=dict(boxstyle='round,pad=0.25', fc=COL[kind], ec='none'))
    legend = [('5v', '5 V'), ('3v3', '3.3 V'), ('gnd', 'GND'), ('i2c', 'I2C (servos)'), ('sig', 'Señales'), ('off', 'Libre')]
    for k, (kind, t) in enumerate(legend):
        ax.plot(-48 + k * 17, -21.1, 'o', ms=11, mfc=COL[kind], mec='none')
        ax.text(-47 + k * 17, -21.1, t, va='center', fontsize=10)
    fig.savefig(OUT / 'gpio_rpi3b.png', facecolor='white'); plt.close(fig)


def pca9685():
    fig = plt.figure(figsize=(11, 6.2), dpi=100)
    ax = fig.add_axes([0, 0, 1, 1]); ax.set_xlim(-6, 110); ax.set_ylim(0, 62); ax.axis('off')
    ax.text(55, 59, 'Placa PCA9685: dónde se enchufa cada servo', ha='center', fontsize=15, weight='bold')
    ax.add_patch(FancyBboxPatch((12, 20), 86, 30, boxstyle='round,pad=0,rounding_size=1.5', fc='#1f4e9a', ec='#0d2a5c', lw=2))
    ax.text(55, 46, 'PCA9685 · dirección I2C 0x40 (sin puentes A0-A5)', ha='center', color='white', fontsize=11)
    # screw terminal (servo power)
    ax.add_patch(Rectangle((48, 50), 14, 5, fc='#2f80ed', ec='#0d2a5c'))
    ax.text(51.5, 52.5, 'V+', ha='center', va='center', color='white', weight='bold')
    ax.text(58.5, 52.5, 'GND', ha='center', va='center', color='white', weight='bold')
    ax.annotate('5 V del UBEC\n(bornero de tornillo)', (55, 55), (75, 56), fontsize=10, color=COL['5v'], weight='bold',
                arrowprops=dict(arrowstyle='->', color=COL['5v'], lw=2))
    # logic header to the Pi
    for k, (t, c) in enumerate([('VCC', '3v3'), ('SDA', 'i2c'), ('SCL', 'i2c'), ('GND', 'gnd')]):
        y = 43 - k * 5
        ax.add_patch(Circle((14.5, y), 0.9, fc=COL[c], ec='white'))
        ax.text(10.5, y, t, ha='right', va='center', fontsize=10, weight='bold', color=COL[c])
    ax.text(3, 49, 'a la Raspberry\n(pines 1, 3, 5, 6)', ha='center', fontsize=9.5)
    # 16 channels: rows PWM (orange), V+ (red), GND (brown) from top to bottom
    servos = ['Cadera\nizquierda', 'Fémur\nizquierdo', 'Tibia\nizquierda', 'Cadera\nderecha', 'Fémur\nderecho', 'Tibia\nderecha']
    wires = [('PWM', '#f39c12'), ('V+', '#e74c3c'), ('GND', '#6e3b1f')]
    for ch in range(16):
        x = 24.5 + ch * 4.4 + (ch // 4) * 1.0
        ax.text(x, 36.5, str(ch), ha='center', color='white', fontsize=9, weight='bold')
        for r, (t, c) in enumerate(wires):
            y = 33 - r * 4
            ax.add_patch(Rectangle((x - 1.3, y - 1.3), 2.6, 2.6, fc='#111', ec='#444'))
            if ch < 6:
                ax.add_patch(Rectangle((x - 1.6, y - 1.6), 3.2, 3.2, fc=c, ec='black', lw=0.8))
        if ch < 6:
            xl = 14 + ch * 16                       # fan the cables out so that the labels do not overlap
            for d, c in ((-0.6, '#6e3b1f'), (0.0, '#e74c3c'), (0.6, '#f39c12')):
                ax.plot([x + d, x + d, xl + d, xl + d], [23.4, 18, 13, 11.5], color=c, lw=2.5)
            ax.text(xl, 10.5, f'canal {ch}\n' + servos[ch], ha='center', va='top', fontsize=10, weight='bold',
                    color='#c0392b' if ch < 3 else '#1f4e9a')
    for r, (t, c) in enumerate(wires):
        ax.text(20.5 - 1.5, 33 - r * 4, t, ha='right', va='center', fontsize=9, color='white', weight='bold')
    ax.text(55, 0.8, 'Cada servo: marrón → GND (borde de la placa), rojo → V+, naranja → señal (PWM). '
            'Canales 0-5 en el orden de servos.yaml.', ha='center', fontsize=10)
    fig.savefig(OUT / 'pca9685_servos.png', facecolor='white'); plt.close(fig)


if __name__ == '__main__':
    gpio()
    pca9685()
