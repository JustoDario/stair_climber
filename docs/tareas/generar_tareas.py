#!/usr/bin/env python3
"""Generate the team task sheet (tareas.pdf, at the repository root).

Same approach as docs/contexto/generar_contexto.py: matplotlib draws the diagrams as SVG, the text is
HTML and Google Chrome (headless) prints it to PDF, so the PDF text stays machine-readable.

Tasks are numbered in their minimum order (dependency levels). To change a task, edit TASKS and DEPS
below and re-run. Keep Justo's original text (quotes) verbatim.

Usage (from this folder): python3 generar_tareas.py
Output: ../../tareas.pdf
"""
import datetime as dt
import html
import os
import shutil
import subprocess
import sys
import tempfile

import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.patches import Circle, FancyArrowPatch, FancyBboxPatch, Rectangle  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_PDF = os.path.normpath(os.path.join(HERE, '..', '..', 'tareas.pdf'))
VERSION = '1.1 (2026-12-07)'

C_ALTISIMA, C_ALTA, C_OBLIG, C_NODEF = '#c0392b', '#e67e22', '#4a90d9', '#7f8c8d'
C_ROS, C_EXIST, C_TODO, C_POWER, C_SIG = '#eaf2fb', '#e8f6ec', '#fff4e0', '#fdecea', '#f4ecf7'
C_LINE = '#2c3e50'
PRIO_COLOR = {'Altísima': C_ALTISIMA, 'Alta': C_ALTA, 'Obligatoria': C_OBLIG, 'Por definir': C_NODEF}


def esc(s):
    return html.escape(s)


# ---------------- drawing helpers ----------------
def box(ax, x, y, w, h, text, fc='#ffffff', ec=C_LINE, fs=8, bold=False, ls='-'):
    ax.add_patch(FancyBboxPatch((x, y), w, h, boxstyle='round,pad=0.02,rounding_size=0.08',
                                fc=fc, ec=ec, lw=1.1, ls=ls))
    ax.text(x + w / 2, y + h / 2, text, ha='center', va='center', fontsize=fs,
            fontweight='bold' if bold else 'normal', linespacing=1.25)


def arrow(ax, p, q, text='', color=C_LINE, fs=6.8, off=(0, 0.12), ls='-', both=False, rad=0.0):
    ax.add_patch(FancyArrowPatch(p, q, arrowstyle='<|-|>' if both else '-|>', mutation_scale=10,
                                 color=color, lw=1.1, ls=ls, connectionstyle=f'arc3,rad={rad}',
                                 shrinkA=2, shrinkB=2))
    if text:
        ax.text((p[0] + q[0]) / 2 + off[0], (p[1] + q[1]) / 2 + off[1], text, ha='center',
                va='center', fontsize=fs, color=color,
                bbox=dict(fc='white', ec='none', pad=0.6, alpha=0.9))


def canvas(w, h, size):
    fig = plt.figure(figsize=size)
    ax = fig.add_axes([0, 0, 1, 1])
    ax.set_xlim(0, w)
    ax.set_ylim(0, h)
    ax.axis('off')
    return fig, ax


# ---------------- figures ----------------
def fig_deps(path):
    """Dependency graph by levels: a task cannot start until the tasks pointing at it are done."""
    fig, ax = canvas(12.6, 6.1, (7.6, 3.7))
    for x, lab in [(1.5, 'NIVEL 0 · empezar ya'), (5.45, 'NIVEL 1'), (8.9, 'NIVEL 2 · lo último'),
                   (11.55, 'FINAL')]:
        ax.text(x, 5.9, lab, ha='center', fontsize=7.2, fontweight='bold', color='#555555')
    for x in (3.45, 7.45, 10.4):
        ax.plot([x, x], [0.1, 5.75], color='#dddddd', lw=0.8, ls=':')
    box(ax, 0.2, 4.6, 2.6, 1.0, '2 · CAD cabeza (Rosi)', C_ROS, C_OBLIG, bold=True, fs=7.5)
    box(ax, 0.2, 3.2, 2.6, 1.0, '3 · Conector servo\n(Juan)', C_ROS, C_OBLIG, bold=True, fs=7.5)
    box(ax, 0.2, 1.8, 2.6, 1.0, '4 · Setup RPi\n(Ubuntu, ROS 2, cámara)', C_TODO, C_ALTA, bold=True, fs=7.3)
    box(ax, 0.2, 0.4, 2.6, 1.0, '1 · Eléctrico\n+ compra de piezas', C_SIG, C_ALTISIMA, bold=True, fs=7.5)
    box(ax, 4.1, 4.2, 2.7, 1.0, '7 · Sensores en\nsimulación', '#f2f4f4', C_NODEF, bold=True, fs=7.5)
    box(ax, 4.1, 2.6, 2.7, 1.0, '6 · Nodo de visión', C_TODO, C_ALTA, bold=True, fs=7.5)
    box(ax, 4.1, 0.6, 2.7, 1.0, '5 · Nodo HC-SR04', C_TODO, C_ALTA, bold=True, fs=7.5)
    box(ax, 7.8, 4.4, 2.2, 0.9, 'Locomoción + emote\nde subida (Justo)', C_EXIST, fs=6.8)
    box(ax, 7.8, 2.6, 2.2, 1.0, '8 · Orquestador', C_TODO, C_ALTA, bold=True, fs=7.5)
    box(ax, 10.7, 0.2, 1.7, 5.4, 'Integración\nen el robot\nreal\n↓\nsimulacro\n16-dic\n↓\ndemo\n21-dic',
        '#f2f2f2', fs=7.2)
    # hard dependencies (solid)
    arrow(ax, (2.8, 5.1), (4.1, 4.75), 'hueco definitivo\ncámara y HC-SR04', fs=5.8, off=(0.0, 0.42))
    arrow(ax, (2.8, 2.6), (4.1, 3.0), 'cámara\nen ROS 2', fs=5.8, off=(0.0, 0.35))
    arrow(ax, (2.8, 2.0), (4.1, 1.35), 'Pi con ROS 2', fs=5.8, off=(0.0, 0.05))
    arrow(ax, (2.8, 0.9), (4.1, 0.9), 'cableado\n(divisor)', fs=5.8, off=(0.0, 0.0))
    arrow(ax, (6.8, 4.6), (7.8, 3.45))
    arrow(ax, (6.8, 3.1), (7.8, 3.1))
    arrow(ax, (6.8, 1.1), (7.8, 2.7))
    arrow(ax, (8.9, 4.4), (8.9, 3.6))
    arrow(ax, (10.0, 3.1), (10.7, 3.1))
    # needed to assemble the real robot (dashed)
    g = '#777777'
    ax.plot([2.8, 3.2, 3.2], [4.75, 4.75, 3.95], color=g, lw=1.1, ls='--')
    ax.plot([2.8, 10.65], [3.95, 3.95], color=g, lw=1.1, ls='--')
    arrow(ax, (10.3, 3.95), (10.7, 3.95), color=g)
    ax.text(5.45, 3.99, 'cabeza y conector impresos', fontsize=5.8, color=g, ha='center', va='bottom')
    ax.plot([2.8, 3.2, 3.2, 10.65], [0.55, 0.55, 0.3, 0.3], color=g, lw=1.1, ls='--')
    arrow(ax, (10.3, 0.3), (10.7, 0.3), color=g)
    ax.text(8.9, 0.36, 'piezas, alimentación', fontsize=5.8, color=g, ha='center', va='bottom')
    fig.savefig(path)
    plt.close(fig)


def fig_gantt(path):
    d0 = dt.date(2026, 12, 7)
    days = [d0 + dt.timedelta(i) for i in range(15)]
    # (label, start day offset, length in days, colour, owner)
    rows = [
        ('Locomoción en simulación', 0, 1, '#95a5a6', 'Justo (hoy)'),
        ('1 · Esquema eléctrico y compra', 1, 2, C_ALTISIMA, 'por asignar'),
        ('1 · Esquemas para la documentación', 3, 3, C_ALTISIMA, 'por asignar'),
        ('2 · CAD de la cabeza y tapa', 1, 3, C_OBLIG, 'Rosi'),
        ('3 · CAD del conector de servo', 1, 2, C_OBLIG, 'Juan'),
        ('Impresión de piezas', 4, 2, '#95a5a6', 'Rosi / Juan'),
        ('4 · Setup RPi (+ prueba cámara)', 1, 2, C_ALTA, 'por asignar'),
        ('5 · Nodo HC-SR04', 3, 3, C_ALTA, 'por asignar'),
        ('6 · Nodo de visión', 3, 4, C_ALTA, 'por asignar'),
        ('7 · Sensores en simulación', 4, 3, C_NODEF, 'por asignar'),
        ('8 · Orquestador', 6, 3, C_ALTA, 'por asignar'),
        ('Montaje e integración', 5, 4, '#34495e', 'todo el grupo'),
        ('Ajustes tras el simulacro', 10, 4, '#34495e', 'todo el grupo'),
    ]
    fig = plt.figure(figsize=(7.4, 3.7))
    ax = fig.add_axes([0.34, 0.12, 0.64, 0.8])
    n = len(rows)
    for i, (lab, s, ln, col, owner) in enumerate(rows):
        y = n - 1 - i
        ax.barh(y, ln, left=s, height=0.62, color=col, alpha=0.9)
        if s + ln > 12:
            ax.text(s + 0.1, y, owner, va='center', fontsize=6.3, color='white')
        else:
            ax.text(s + ln + 0.1, y, owner, va='center', fontsize=6.3, color='#444444')
    ax.set_yticks(range(n))
    ax.set_yticklabels([r[0] for r in reversed(rows)], fontsize=7)
    wd = 'LMXJVSD'
    ax.set_xticks([i + 0.5 for i in range(len(days))])
    ax.set_xticklabels([f'{wd[d.weekday()]}\n{d.day}' for d in days], fontsize=6.5)
    ax.set_xlim(0, len(days))
    ax.set_ylim(-0.8, n - 0.2)
    for i, d in enumerate(days):
        if d.weekday() >= 5:
            ax.axvspan(i, i + 1, color='#f2f2f2', zorder=0)
    for day, lab, col in [(16, 'SIMULACRO', C_ALTISIMA), (21, 'DEMO', C_ALTISIMA)]:
        i = (dt.date(2026, 12, day) - d0).days
        ax.axvspan(i, i + 1, color=col, alpha=0.18, zorder=0)
        ax.text(i + 0.5, n - 0.45, lab, ha='center', fontsize=6.5, color=col, fontweight='bold')
    ax.axvline(0, color='#7f8c8d', lw=1)
    ax.text(0.05, -0.65, 'hoy', fontsize=6.3, color='#7f8c8d')
    for s in ('top', 'right'):
        ax.spines[s].set_visible(False)
    ax.set_xlabel('Diciembre 2026 (propuesta orientativa; respeta el orden de dependencias)', fontsize=7)
    fig.savefig(path)
    plt.close(fig)


def fig_arch(path):
    """Proposed ROS 2 architecture for the autonomous test."""
    fig, ax = canvas(13, 6.2, (7.6, 3.6))
    box(ax, 0.2, 4.7, 2.3, 1.0, 'Cámara RPi v1.3 (CSI)\no cámara simulada (7)', '#f2f2f2', fs=7)
    box(ax, 0.2, 2.6, 2.3, 1.0, 'HC-SR04 (GPIO)\no simulado (7)', '#f2f2f2', fs=7)
    box(ax, 0.2, 0.5, 2.3, 1.0, 'Botón + LEDs\n(GPIO)', '#f2f2f2', fs=7.5)
    box(ax, 3.4, 4.7, 2.4, 1.0, 'camera_ros\n(existe; la instala 4)', C_EXIST, fs=7)
    box(ax, 6.5, 4.7, 2.5, 1.0, 'Detección escalera\n+ obstáculo (6)', C_TODO, C_ALTA, fs=7.5, bold=True)
    box(ax, 3.4, 2.6, 2.4, 1.0, 'Nodo ultrasonidos\n(5)', C_TODO, C_ALTA, fs=7.5, bold=True)
    box(ax, 3.4, 0.5, 2.4, 1.0, 'Inicio/parada\n(por asignar)', C_TODO, '#888888', fs=7.5, ls='--')
    box(ax, 6.5, 2.0, 2.5, 1.6, 'Orquestador\n(8)\nmáquina de\nestados', C_TODO, C_ALTA, fs=7.5, bold=True)
    box(ax, 10.0, 3.6, 2.8, 1.5, 'stair_climber_locomotion\n(lsrc: FTG → KT)\nJusto', C_EXIST, fs=7)
    box(ax, 10.0, 1.6, 2.8, 1.2, 'legs_controller\n(ros2_control)', C_EXIST, fs=7)
    box(ax, 10.0, 0.1, 2.8, 1.0, 'Gazebo  |  PCA9685\n(6 servos)', '#f2f2f2', fs=7)
    arrow(ax, (2.5, 5.2), (3.4, 5.2))
    arrow(ax, (5.8, 5.2), (6.5, 5.2), 'image_raw', off=(0, 0.3))
    arrow(ax, (2.5, 3.1), (3.4, 3.1))
    arrow(ax, (2.5, 1.0), (3.4, 1.0))
    arrow(ax, (7.75, 4.7), (7.75, 3.6), 'escalera, obstáculo\n(interfaz a acordar)', off=(-1.05, 0.05))
    arrow(ax, (5.8, 3.1), (6.5, 3.0), 'Range', off=(0, 0.3))
    arrow(ax, (5.8, 1.0), (6.5, 2.2), 'start/stop', off=(-0.3, 0.3))
    arrow(ax, (9.0, 3.2), (10.0, 4.1), '/cmd_vel', off=(-0.35, 0.35))
    arrow(ax, (9.0, 2.5), (10.0, 3.8), 'emote\n(subida)', off=(0.25, -0.5), ls='--')
    arrow(ax, (11.4, 3.6), (11.4, 2.8), 'trayectorias', off=(0.85, 0))
    arrow(ax, (11.4, 1.6), (11.4, 1.1))
    for i, (fc, ec, lab) in enumerate([(C_EXIST, C_LINE, 'ya existe'), (C_TODO, C_ALTA, 'por hacer'),
                                       ('#f2f2f2', C_LINE, 'hardware o simulación')]):
        ax.add_patch(Rectangle((3.4 + i * 2.0, 0.02), 0.3, 0.25, fc=fc, ec=ec))
        ax.text(3.8 + i * 2.0, 0.14, lab, fontsize=6.5, va='center')
    fig.savefig(path)
    plt.close(fig)


def fig_scene(path):
    """Top view of test 2 (schematic, not to scale)."""
    fig, ax = canvas(10, 5.2, (6.2, 3.2))
    ax.add_patch(Rectangle((7.4, 0.2), 2.4, 4.8, fc='#dcdcdc', ec=C_LINE))
    ax.text(8.6, 4.65, 'Escalera\n(1.er peldaño)', ha='center', va='top', fontsize=7.5)
    ax.plot([7.4, 7.4], [0.2, 5.0], color=C_ALTISIMA, lw=3)
    ax.text(7.25, 0.45, 'contrahuella\n178 mm', ha='right', fontsize=6.8, color=C_ALTISIMA)
    ax.add_patch(Rectangle((0.6, 1.9), 1.6, 1.4, fc='#d6e6f7', ec=C_OBLIG, lw=1.4))
    ax.text(1.4, 2.6, 'Calleja', ha='center', va='center', fontsize=7.5)
    arrow(ax, (2.2, 2.6), (2.9, 2.6), color=C_OBLIG)
    ax.text(1.4, 1.65, 'frente →', ha='center', fontsize=6.5, color=C_OBLIG)
    ax.add_patch(Circle((4.8, 2.6), 0.45, fc='#f9d9a8', ec=C_ALTA, lw=1.4))
    ax.text(4.8, 1.85, 'tubo fijo\n(tamaño y posición\npor confirmar)', ha='center', va='top', fontsize=6.3,
            color='#8a4b08')
    ax.add_patch(FancyArrowPatch((2.6, 3.0), (7.2, 3.0), connectionstyle='arc3,rad=-0.45',
                                 arrowstyle='-|>', mutation_scale=10, ls='--', color='#27ae60', lw=1.3))
    ax.text(4.8, 4.45, 'evasión (ejemplo)', ha='center', fontsize=6.8, color='#27ae60')
    arrow(ax, (2.2, 0.6), (7.4, 0.6), 'distancia inicial: 20 cm a la contrahuella (enunciado)', both=True,
          off=(0, 0.25), fs=6.5)
    ax.text(0.2, 5.05, 'Vista superior, esquemática (NO a escala). Tiempo máximo: 1 min.', fontsize=6.5,
            color='#555555', va='top')
    fig.savefig(path)
    plt.close(fig)


def fig_fsm(path):
    """Proposed state machine for the orchestrator."""
    fig, ax = canvas(13, 4.4, (7.6, 2.6))
    st = [('ESPERA\n(LED fijo)', 0.2, 2.6), ('ORIENTARSE\nhacia escalera', 2.8, 2.6),
          ('AVANZAR', 5.4, 2.6), ('EVADIR\nobstáculo', 5.4, 0.3), ('CONTRAHUELLA\ndetectada', 8.0, 2.6),
          ('SUBIR\n(emote, futuro)', 10.6, 2.6)]
    for t, x, y in st:
        box(ax, x, y, 2.2, 1.2, t, C_TODO, C_ALTA, fs=7.2)
    arrow(ax, (2.4, 3.2), (2.8, 3.2))
    ax.text(2.6, 3.95, 'botón\ninicio', ha='center', fontsize=6.2)
    arrow(ax, (5.0, 3.2), (5.4, 3.2))
    ax.text(5.2, 4.05, 'escalera\ncentrada', ha='center', fontsize=6.2)
    arrow(ax, (7.6, 3.2), (8.0, 3.2))
    ax.text(7.8, 4.05, 'distancia\n< umbral', ha='center', fontsize=6.2)
    arrow(ax, (10.2, 3.2), (10.6, 3.2))
    arrow(ax, (6.2, 2.6), (6.2, 1.5), 'obstáculo\ndelante', off=(-0.75, 0), fs=6.2)
    arrow(ax, (6.9, 1.5), (6.9, 2.6), 'libre', off=(0.45, 0), fs=6.2)
    box(ax, 9.0, 0.3, 3.8, 1.1, 'PARADA (desde cualquier estado):\nbotón de parada o tiempo agotado',
        '#fdecea', C_ALTISIMA, fs=6.8)
    fig.savefig(path)
    plt.close(fig)


def fig_power(path):
    """Preliminary electrical block diagram. Everything here must be verified in task 5."""
    fig, ax = canvas(13, 6.6, (7.6, 3.9))
    box(ax, 0.2, 2.6, 2.4, 1.4, 'LiPo 2S\n7.4 V nominal\n(8.4 V cargada)\n2200 mAh', C_POWER, C_ALTISIMA,
        fs=7)
    box(ax, 3.2, 2.6, 2.0, 1.4, 'Interruptor\ngeneral + fusible\n(recomendado)', '#ffffff', '#888888', fs=6.6,
        ls='--')
    box(ax, 6.0, 4.4, 2.4, 1.2, 'UBEC → servos\nsalida ≤ 6 V\n(confirmar)', C_POWER, C_ALTISIMA, fs=7)
    box(ax, 6.0, 0.9, 2.4, 1.2, 'Reductor → 5 V\n≥ 2.5 A (Pi 3B)\n(confirmar)', C_POWER, C_ALTISIMA, fs=7)
    box(ax, 9.3, 4.4, 2.0, 1.2, 'PCA9685\nV+ (servos)\nVCC 3.3 V', C_SIG, fs=7)
    box(ax, 11.6, 4.4, 1.3, 1.2, '6× servo\nParallax\n4-6 V', '#f2f2f2', fs=6.6)
    box(ax, 9.3, 0.9, 2.0, 1.6, 'Raspberry Pi\n3B', C_SIG, fs=7.5, bold=True)
    box(ax, 11.6, 2.4, 1.3, 0.8, 'HC-SR04\n5 V', '#f2f2f2', fs=6.6)
    box(ax, 11.6, 1.2, 1.3, 0.8, 'Cámara\nv1.3', '#f2f2f2', fs=6.6)
    box(ax, 11.6, 0.05, 1.3, 0.8, 'LEDs +\nbotón', '#f2f2f2', fs=6.6)
    arrow(ax, (2.6, 3.3), (3.2, 3.3), color=C_ALTISIMA)
    arrow(ax, (5.2, 3.5), (6.0, 5.0), '7.4-8.4 V', color=C_ALTISIMA, off=(-0.6, 0.2))
    arrow(ax, (5.2, 3.1), (6.0, 1.5), '7.4-8.4 V', color=C_ALTISIMA, off=(-0.6, -0.2))
    arrow(ax, (8.4, 5.0), (9.3, 5.0), 'V+', color=C_ALTISIMA, off=(0, 0.25))
    arrow(ax, (11.3, 5.0), (11.6, 5.0), color=C_ALTISIMA)
    arrow(ax, (8.4, 1.5), (9.3, 1.5), '5 V', color=C_ALTISIMA, off=(0, 0.25))
    arrow(ax, (10.3, 2.5), (10.3, 4.4), 'I2C (SDA/SCL)\n+ 3.3 V a VCC', both=True, off=(-0.95, 0.0), fs=6.3,
          color='#8e44ad')
    arrow(ax, (11.3, 2.2), (11.6, 2.8), '', color='#8e44ad', both=True)
    ax.text(12.25, 3.3, 'TRIG / ECHO\n(eco con divisor\n5 → 3.3 V)', fontsize=5.8, ha='center', va='bottom',
            color='#8e44ad')
    arrow(ax, (11.3, 1.6), (11.6, 1.6), '', color='#8e44ad')
    ax.text(11.45, 1.75, 'CSI', fontsize=5.8, ha='center', color='#8e44ad')
    arrow(ax, (11.3, 1.0), (11.6, 0.45), '', color='#8e44ad', both=True)
    ax.text(0.2, 6.35, 'PRELIMINAR, por verificar en la tarea 1. Todas las masas (GND) unidas. Rojo: potencia; '
            'morado: señal.', fontsize=6.6, color='#555555', va='top')
    ax.text(0.2, 1.6, 'Uno de los dos convertidores (UBEC o\nreductor) sale a 5 V: confirmar\ncuál y '
            'la tensión del otro.', fontsize=6.4, color=C_ALTISIMA)
    fig.savefig(path)
    plt.close(fig)


# ---------------- content ----------------
# ---------------- content ----------------
# quotes: Justo's text, VERBATIM (do not correct it). The rest is the expanded interpretation.
# Tags: [V] verified fact, [H] hypothesis, [R] recommendation.
# Numbering = minimum order. needs: cannot start until these are done; finish: needed to finish it.
Q_RPI = ('Alguien tiene que pillar en clase de mi la rpi 3b y bootearla,seguramente tenga rpi OS, esta persona '
         'tiene que hacer lo posible para instalarle el ubuntu mas nuevo que permita correr ros2 jazzy a ser '
         'posible y si fuera necesario flashearle ubuntu el que sea necesario,instalar dependencias,paquetes '
         'clonar el repo y construir y verificar que todo funcione aparte debera verificar si funciona y como '
         'funciona mi camara rpi camera rev1.3, ya no usaremos una oak d lite')
Q_VISION = ('una vez haya terminado con los pasos anteriores debera desarrollar nodos de ros2 que sirvan para el '
            'nodo de path planning/movement decisison estos nodos deben detectar tanto la escalera(direccion) y '
            'obstaculos(el profesor dijo que el obstaculo seria un tubo fijo en medio del camino al primer escalon '
            'que va a ahaber que esquivar/evadir) estos nodos deben de onerse de acuerdo con la persona que haga el '
            'nodo orquestador en que tipo de convenciones usar y todos los detalles.Prioridad alta')
Q_SPLIT = 'la tarea de la rpi + vision deberia separarse en setup rpi y otra de nodo vision'

TASKS = [
    dict(
        n=1, title='Planos eléctricos, compatibilidades y compra de piezas', prio='Altísima', owner='Por asignar',
        needs='Nada: empezar ya.', finish='—', unlocks='5 (probarlo en el robot) y el montaje del robot real.',
        quotes=['PRIORIDAD ALTISIMA,teniendo en cuenta todos los componentes que tenemos una persona debera '
                'trabajar en los planos electricos de conexion,verificar rigurosamente todas las compatibilidades '
                'evoltajes y requisitos de hardware etc y dibujar esquemas de conexion para la documentacion,aparte '
                'seguramente nos falten comprar piezas asi que eso debe hacerse rapido para pedir lo que falte '
                'rapido.'],
        goal='Diseñar y comprobar el sistema eléctrico completo de Calleja, dibujar sus esquemas para la '
             'documentación y, <b>lo primero de todo</b>, sacar la lista de lo que falta y pedirlo ya: si una '
             'pieza no llega a tiempo, no hay simulacro.',
        figure='power',
        steps=[
            ('Componentes (según CLAUDE.md del repo; comprobar con las piezas reales)', [
                'Batería LiPo 2S 7.4 V 2200 mAh. <b>[V]</b> Una 2S cargada da 8.4 V.',
                '6 servos Parallax Standard #900-00005: <b>[V]</b> 4-6 V, par de 0.27 N·m especificado a '
                '6 V, PWM de 0.75-2.25 ms cada 20 ms. ¡Nunca directamente a la batería!',
                'Controlador de servos de AliExpress, <i>supuestamente</i> PCA9685 (I2C, 16 canales): '
                'confirmar el chip. <b>[V]</b> En las placas PCA9685, la lógica (VCC) y la potencia de los '
                'servos (V+) van separadas; dirección I2C por defecto 0x40.',
                'Raspberry Pi 3B. <b>[V]</b> Fuente recomendada: 5 V y 2.5 A.',
                'UBEC (servos) y reductor de 5 V (Raspberry): <b>uno de los dos sale a 5 V; confirmar cuál y la '
                'tensión del otro</b>.',
                'HC-SR04 (5 V, ECHO a 5 V → divisor) y cámara RPi v1.3 (cable plano CSI).',
                'LEDs y botón de inicio/parada (<b>obligatorio</b> por el enunciado).',
            ]),
            ('Qué hay que verificar', [
                '<b>Balance de corriente:</b> 6 servos moviéndose a la vez con carga, más la Pi. La corriente '
                'máxima (de bloqueo) del servo no la tenemos: buscarla o medirla. El UBEC tiene que aguantar el '
                'pico, y la Pi no debe reiniciarse cuando los servos tiran.',
                'Tensión de los servos ≤ 6 V; tensión y corriente para la Pi; masas (GND) comunes; niveles de '
                '3.3 V en todos los GPIO; dirección I2C del PCA9685.',
                '<b>[R]</b> Seguridad: interruptor general, fusible y control de la tensión de la LiPo (no '
                'descargarla por debajo de lo que indique el fabricante), y saber cómo se carga (huecos del '
                'cargador, tarea 2).',
                'Que todo quepa en la cabeza y que los cables lleguen a los servos sin tensar con el movimiento '
                'de las piernas.',
            ]),
            ('Entregables', [
                '<b>Lista de la compra hoy o mañana</b>, con enlace, precio y plazo. <b>[R]</b> Comprar en tienda '
                'física o con envío rápido: desde AliExpress no llega antes del 16-dic.',
                'Esquema de bloques y esquema de conexión pin a pin (<b>[R]</b> KiCad o Fritzing) en '
                '<code>docs/</code>, con la tabla de pines de la Pi. Esto va al informe técnico y a los manuales.',
                'BOM (lista de materiales) con precios: la pide el informe técnico.',
            ]),
        ],
        done=['Pedido hecho.', 'Esquemas y BOM en el repo.',
              'Prueba de alimentación: Pi + 6 servos moviéndose sin reinicios ni caídas de tensión, registrada en '
              '<code>docs/</code>.'],
    ),
    dict(
        n=2, title='Cambios en el CAD de la cabeza', prio='Obligatoria', owner='Rosi',
        needs='Nada: empezar ya (las piezas para medir ya existen).', finish='—',
        unlocks='7 (posición definitiva de la cámara y del HC-SR04), el ajuste final de 6 y el montaje.',
        quotes=['Obligatoria , rosi tiene que ahcer los siguientes cambios a la cabeza de calleja: hacer huecos '
                'para los casters como se indica en el video,aparte tambien debe hacer cambios referentes a un '
                'video que grabare para el grupo de whatsapp (en el pdf refierete a este video) en el que le dire '
                'a rosi que tiene que eliminar/lijar unos bordes que chocan con el cable del servo del femur y '
                'aparte debe cambiar los huecos para cargador para que esten en la cara opuesta de la cabeza, debe '
                'hacer huecos para tornillos m3 en la cabeza y diseñar la tapa de la cabeza para que los huecos '
                'coincidan.Finalmente se usara una rpi camera rev 1.3 antigua que tenia por casa,se debe diseñar '
                'una montura interior de la cabeza para que la camara pueda ver y estar fija tal como se explica '
                'en el video y otra hendidura para poder encajar el sensor ultrasonidos hc-sr04.'],
        goal='Rediseñar la cabeza de Calleja para alojar los casters, la cámara y el ultrasonidos, evitar que '
             'roce el cable del servo del fémur, mover los huecos del cargador y cerrarla con una tapa atornillada. '
             '<b>La referencia es el vídeo que Justo ha mandado al grupo de WhatsApp</b>: ante cualquier duda, '
             'volver a verlo o preguntar a Justo.',
        figure=None,
        steps=[
            ('Lista de cambios (ver el vídeo de Justo en el grupo de WhatsApp)', [
                '☐ <b>Huecos para los 2 ball casters</b>, como en el vídeo. <b>[V]</b> Medidas: bola de Ø 20 mm, '
                'conjunto de 24 mm de alto y 30 × 30 mm; de la bola solo deben sobresalir por debajo los '
                '<b>7 mm</b> inferiores.',
                '☐ <b>Eliminar o lijar los bordes</b> que chocan con el cable del servo del fémur (vídeo).',
                '☐ <b>Huecos del cargador</b>: pasarlos a la cara opuesta de la cabeza.',
                '☐ <b>Huecos para tornillos M3</b> en la cabeza y <b>diseño de la tapa</b> con los huecos '
                'coincidentes.',
                '☐ <b>Montura interior para la cámara RPi v1.3</b>: la cámara debe quedar fija y ver hacia fuera '
                'por una ventana, como se explica en el vídeo.',
                '☐ <b>Hendidura para el HC-SR04</b> (los dos transductores asomando al exterior).',
            ]),
            ('Puntos a tener en cuenta', [
                '<b>Esta tarea bloquea la 7:</b> sin el hueco definitivo de la cámara y del HC-SR04 en el CAD no '
                'se pueden crear sus links en el URDF ni los sensores simulados. <b>Al cerrar el diseño, pasar a '
                'quien haga la tarea 7 (y a Justo) la posición y orientación de la cámara y del HC-SR04</b> '
                'respecto a la cabeza (o el CAD para medirlas).',
                '<b>[R]</b> Medir con calibre la placa real de la cámara (y sus agujeros) y el módulo HC-SR04 '
                'antes de dibujar; no fiarse de medidas de internet. Dejar holgura para el cable plano (CSI) '
                'de la cámara hasta la Pi y para los cables del ultrasonidos.',
                '<b>[R] Importante:</b> en la subida, la <b>cara frontal</b> de la cabeza se desliza apoyada contra '
                'la pared del escalón. Si la cámara o el ultrasonidos van en esa cara, deben quedar <b>enrasados o '
                'hundidos</b>, nunca sobresaliendo, para no engancharse ni romperse. Confirmar la cara con '
                'Justo.',
                '<b>[R]</b> Para piezas impresas, comprobar en una pieza de prueba la holgura del M3 (pasante o '
                'para tuerca o inserto) antes de imprimir la cabeza entera.',
                'Envolvente máxima <b>25 × 25 × 25 cm</b> con las piernas (si se incumple, la nota se limita al '
                '50 %). Coordinarse con Juan (tarea 3): su conector va dentro de la cabeza.',
                'Tareas anteriores de la cabeza que siguen apuntadas en <code>CLAUDE.md</code> (salientes en la '
                'cara frontal para reducir la fricción, muro de sujeción de los tornillos del servo del fémur): '
                '<i>preguntar a Justo si siguen vigentes.</i>',
            ]),
        ],
        done=['Ficheros de Fusion 360 + STL de la cabeza y la tapa en el repo (o enlazados si pesan > 10 MB).',
              'Posición de la cámara y del HC-SR04 entregada a la tarea 7 y a Justo.',
              'Pieza impresa y probada con los casters, la cámara, el HC-SR04 y la tapa montados.'],
    ),
    dict(
        n=3, title='Conector de servo: paredes, tubo del rodamiento y hueco del horn', prio='Obligatoria',
        owner='Juan', needs='Nada: empezar ya.', finish='Coordinarse con la tarea 2 (va dentro de la cabeza).',
        unlocks='El montaje del robot real.',
        quotes=['Obligatoria Juan tiene que hacer mas grueso las paredes del conector de servo para que no sea tan '
                'fragil y aparte editar como le digo en el video la longitud del tubo que entra en el rodamiento y '
                'la profundidad del hueco para el servo horn para que todo el ensamblaje quepa bien dentro de la '
                'cabeza ya que ahora apenas cabe y descentrado,referirse al video.'],
        goal='Hacer el conector de servo más robusto y ajustar sus cotas para que el conjunto quepa bien, y '
             'centrado, dentro de la cabeza. <b>La referencia es el vídeo de Justo en el grupo de '
             'WhatsApp.</b>',
        figure=None,
        steps=[
            ('Lista de cambios (ver el vídeo)', [
                '☐ <b>Paredes más gruesas</b> en el conector de servo: ahora es demasiado frágil.',
                '☐ <b>Longitud del tubo que entra en el rodamiento</b>: editarla como se indica en el vídeo.',
                '☐ <b>Profundidad del hueco del servo horn</b>: editarla como se indica en el vídeo.',
                '☐ Comprobar que <b>todo el ensamblaje cabe dentro de la cabeza y queda centrado</b> (ahora apenas '
                'cabe y queda descentrado).',
            ]),
            ('Puntos a tener en cuenta', [
                'Coordinarse con Rosi (tarea 2): los dos tocáis la cabeza.',
                '<b>[R]</b> Imprimir primero una pieza de prueba para comprobar el ajuste con el rodamiento y '
                'el horn reales antes de imprimir la definitiva.',
                'Si cambia alguna cota de la pierna (ejes, longitudes), avisar a Justo: afecta al modelo y a '
                'la cinemática inversa.',
            ]),
        ],
        done=['CAD + STL en el repo.', 'Pieza impresa y montada en la cabeza, centrada, con foto en el README o '
                                       'en <code>docs/</code>.'],
    ),
    dict(
        n=4, title='Setup de la Raspberry Pi 3B (Ubuntu, ROS 2, repo y cámara)', prio='Alta', owner='Por asignar',
        needs='Nada: empezar ya (recoger la Pi de Justo en clase).', finish='—',
        unlocks='5 y 6 (necesitan la Pi con ROS 2 y la cámara funcionando).',
        quotes=[Q_RPI, Q_SPLIT],
        goal='Dejar la Raspberry Pi 3B del robot con Ubuntu + ROS 2 Jazzy y el repo compilado, y comprobar si '
             'funciona la cámara Raspberry Pi v1.3 (sustituye a la OAK-D Lite, que ya no se usa) y cómo se usa '
             'desde ROS 2. Es la base de las tareas 5 y 6.',
        figure=None,
        steps=[
            ('A. Arranque y sistema operativo', [
                'Recoger la Pi 3B de Justo en clase. Arrancarla tal cual y ver qué tiene la tarjeta '
                '<i>(probablemente Raspberry Pi OS)</i>.',
                '<b>[R] Antes de borrar nada, probar la cámara con Raspberry Pi OS</b> '
                '(<code>rpicam-hello --list-cameras</code>, <code>rpicam-still -o prueba.jpg</code>). Así, si '
                'luego falla en Ubuntu, sabremos que es un problema de software y no de la cámara o del cable.',
                '<b>[V]</b> ROS 2 Jazzy tiene soporte Tier 1 en <b>Ubuntu 24.04 LTS arm64</b>, y Ubuntu publica '
                'una imagen preinstalada de <b>Ubuntu Server 24.04 para Raspberry Pi</b> que incluye la Pi 3. '
                '<b>[R]</b> Usar la versión Server (sin escritorio): la Pi 3B solo tiene 1 GB de RAM. Flashear con '
                'Raspberry Pi Imager, activando SSH y la wifi desde el propio Imager.',
                '<b>[V]</b> Instalar ROS 2 Jazzy con la guía oficial (<i>Installing on Raspberry Pi</i> de '
                'docs.ros.org): en Ubuntu para Raspberry Pi hay que activar antes los repositorios '
                '<code>updates</code>/<code>backports</code> de apt. <b>[R]</b> Instalar '
                '<code>ros-jazzy-ros-base</code> (sin RViz ni Gazebo): Gazebo no se ejecuta en la Pi.',
            ]),
            ('B. Repo y compilación', [
                'Clonar el repo en <code>~/calleja_ws/src/</code>, <code>rosdep install</code> y '
                '<code>colcon build</code>, y apuntar cada paso en un README (cuenta como manual de usuario).',
                '<b>[H]</b> Con 1 GB de RAM la compilación de C++ puede quedarse sin memoria. <b>[R]</b> Crear '
                'un swapfile de 2 GB y compilar en serie: <code>MAKEFLAGS=-j1 colcon build '
                '--executor sequential</code>. Compilar solo lo que corre en el robot '
                '(<code>--packages-up-to stair_climber_locomotion</code>), no la simulación.',
                '<b>[V]</b> El framework de locomoción (<code>legged_servo_robot_control</code>) se importa con '
                '<code>vcs import</code> desde <code>thirdparty.repos</code>: si da error al clonarlo, preguntar '
                'a Justo.',
            ]),
            ('C. Cámara en ROS 2', [
                '<b>[V]</b> La cámara v1.3 usa el sensor OmniVision <b>OV5647</b> y va por el conector CSI.',
                '<b>[V]</b> Existe el driver <code>camera_ros</code> (libcamera) para Jazzy: '
                '<code>sudo apt install ros-jazzy-camera-ros</code> y '
                '<code>ros2 run camera_ros camera_node</code>. <b>[V]</b> Según su documentación, para el '
                'soporte completo de las cámaras de Raspberry Pi puede hacer falta compilar el fork de libcamera '
                'de Raspberry Pi. <b>[H]</b> En Ubuntu puede hacer falta configurar el overlay de la cámara '
                'en el <code>config.txt</code> de la partición de arranque.',
                'Documentar qué funciona y cómo: resolución y fps conseguidos, uso de CPU de la Pi, retardo '
                'aproximado y nombres de los topics publicados. <b>[R]</b> Trabajar a baja resolución '
                '(p. ej. 320×240 o 640×480): la Pi 3B es lenta.',
            ]),
        ],
        done=['Pi con Ubuntu + ROS 2 Jazzy, accesible por SSH, con el repo compilado.',
              'Cámara publicando imágenes en ROS 2 (o, si no se consigue, informe de qué falla).',
              'README con la instalación paso a paso y el informe de la prueba de la cámara.'],
    ),
    dict(
        n=5, title='Nodo del sensor de ultrasonidos HC-SR04', prio='Alta', owner='Por asignar',
        needs='4 (Pi con ROS 2). Para probarlo en el robot, también 1 (cableado con el divisor verificado).',
        finish='Acordar el topic con 7 y 8.', unlocks='7 (mismo topic y mensaje en simulación) y 8.',
        quotes=['Sabiendo que tenemos un ultrasonidos  HC-SR04 necesitamos un hardware interface o algun nodo de '
                'ros que acceda al gpio  para leer el ultrasonidos y publique un tipo de datos estandar si es que '
                'lo hay (como laserscan pero con un solo laser) o cree una interfaz de mensaje que contendra las '
                'lecturas de distancia frontalPRIORIDAD ALTA.'],
        goal='Un nodo de ROS 2 en la Raspberry que lee el HC-SR04 por GPIO y publica la distancia frontal '
             'en un mensaje estándar, para que el orquestador sepa cuándo está cerca de la contrahuella o de un '
             'obstáculo.',
        figure=None,
        steps=[
            ('Mensaje: ya existe uno estándar [V]', [
                '<code>sensor_msgs/msg/Range</code> es justo "un LaserScan de un solo rayo": campos '
                '<code>range</code> (m), <code>min_range</code>, <code>max_range</code>, '
                '<code>field_of_view</code> (rad) y <code>radiation_type = ULTRASOUND</code>. <b>No hace falta '
                'crear un mensaje propio.</b>',
                '<b>[R]</b> Topic propuesto: <code>/front_distance</code>, con <code>header.frame_id</code> en el '
                'frame del sensor que añade la tarea 7 al URDF. Si no hay eco o la lectura está fuera de rango, '
                'publicar <code>+inf</code>/<code>-inf</code> como indica la definición del mensaje.',
            ]),
            ('Cómo leerlo', [
                'Funcionamiento del HC-SR04 (datasheet habitual): pulso de <b>10 µs</b> en TRIG; el pulso de '
                'ECHO dura lo que tarda el sonido en ir y volver: distancia = t · 343 m/s / 2 (a unos 20 °C).',
                '<b>[V] Eléctrico:</b> se alimenta a 5 V y el ECHO sale a 5 V. El GPIO de la Raspberry es de '
                '<b>3.3 V</b>: hace falta un <b>divisor de tensión</b> en ECHO (lo verifica la tarea 1). '
                'TRIG a 3.3 V suele funcionar <b>[H]</b>.',
                '<b>[R]</b> Nodo en C++ con <b>libgpiod</b> (el acceso a GPIO estándar en Ubuntu). Usar las marcas '
                'de tiempo de los eventos de flanco del kernel para medir el ECHO: medir el tiempo en un bucle '
                'del programa da lecturas con jitter. Comprobar qué versión de libgpiod trae Ubuntu 24.04: la '
                'API v1 y la v2 son distintas.',
                '<b>[R]</b> Un nodo sencillo es suficiente: el orquestador solo necesita el topic. Un hardware '
                'interface de <code>ros2_control</code> es más trabajo y no aporta nada aquí.',
                '<b>[R]</b> Unos 10-15 Hz (dejar ≥ 60 ms entre medidas para que no se mezclen ecos) y un filtro '
                'de mediana de 3-5 muestras. Frecuencia, pines y filtro como parámetros.',
            ]),
        ],
        done=['Nodo con README (cableado, pines, parámetros, topic).',
              'Prueba con distancias conocidas (p. ej. 5, 10, 20, 50 cm contra una pared) y tabla de error '
              'en <code>docs/</code>.'],
    ),
    dict(
        n=6, title='Nodos de visión: escalera y obstáculo', prio='Alta', owner='Por asignar',
        needs='4 (cámara funcionando en ROS 2 en la Pi).',
        finish='2 impresa con la cámara montada en su sitio definitivo (para ajustar con la vista real). '
               'Acordar la interfaz con 8.',
        unlocks='8.',
        quotes=[Q_VISION, Q_SPLIT],
        goal='Programar los nodos que, a partir de la imagen de la cámara, detectan la escalera (y su dirección) y '
             'el obstáculo, y publican esa información para que el orquestador (tarea 8) decida cómo moverse.',
        figure='scene',
        steps=[
            ('Qué detectar', [
                '<b>Escalera:</b> detectar el primer peldaño y su <b>dirección</b> respecto al robot (ángulo '
                'de la arista de la contrahuella frente a la dirección de avance) y, si se puede, si está '
                'centrada en la imagen.',
                '<b>Obstáculo:</b> según el profesor, un <b>tubo fijo</b> en mitad del camino hacia el primer '
                'escalón, que hay que esquivar. Detectar si está delante y hacia qué lado conviene pasar. '
                '<i>Su tamaño, color y si va de pie o tumbado: preguntar a Justo.</i>',
            ]),
            ('Cómo', [
                '<b>[R]</b> Visión clásica con OpenCV (bordes, líneas de Hough, color o contornos), porque una '
                'red neuronal probablemente vaya demasiado lenta en la Pi 3B <b>[H]</b>. Nodos en C++ '
                '(regla del repo) y umbrales como parámetros ROS, no fijos en el código.',
                '<b>[R]</b> Mientras la cabeza no esté impresa, desarrollar con fotos o rosbags grabados con la '
                'cámara a la altura aproximada a la que irá, en la escalera del Lab III. El ajuste final, con la '
                'cámara ya montada (tarea 2). Cuando exista la cámara simulada (tarea 7), probar también ahí.',
                '<b>Acordar con quien haga la tarea 8, antes de programar:</b> nombres de topics, tipo de mensaje '
                '(estándar o propio en un paquete de interfaces), frame (<code>base_link</code>, REP-103: x '
                'hacia delante, ángulos en rad y positivos a la izquierda) y frecuencia. Ver la tabla de '
                'interfaces.',
            ]),
        ],
        done=['Nodos con su README (topics, parámetros, cómo lanzarlos).',
              'Probados con imágenes reales de la escalera del Lab III y con el tubo (o algo parecido).'],
    ),
    dict(
        n=7, title='Cámara y ultrasonidos simulados en Gazebo', prio='Por definir', owner='Por asignar',
        needs='2 (hueco definitivo de la cámara y del HC-SR04 en el CAD → posición real de los sensores).',
        finish='Mismos topics y mensajes que 5 y 6 (acordarlos con ellos). Justo mantiene el modelo: avisarle.',
        unlocks='8 (probar el robot completo en simulación).',
        quotes=['Aparte quiero que añadas como tarea añadir a la simulacion sensores de ultrasonidos y la camara '
                'simulados,que esten en la misma posicion que donde esten los reales y que sirvan para testear el '
                'robot completo en simulacion.',
                'por ejemplo no se puede modelar la camara en simulacion si no existe el joint/link y el link no '
                'puede existir si en el cad no existe el hueco definitivo donde ira motnada la camara.'],
        goal='Añadir al modelo del robot una cámara y un ultrasonidos simulados, <b>en la misma posición y '
             'orientación que los reales</b>, que publiquen <b>los mismos topics y tipos de mensaje</b> que los '
             'nodos reales (tareas 5 y 6). Así el orquestador y la visión se prueban con el robot completo en '
             'Gazebo antes de tener el robot montado.',
        figure=None,
        steps=[
            ('Orden obligatorio dentro de la tarea', [
                '<b>1.</b> Hueco definitivo de la cámara y del HC-SR04 en el CAD de la cabeza (lo cierra la '
                'tarea 2). Sin eso no hay posición real que copiar.',
                '<b>2.</b> Links y joints fijos de los sensores en el xacro de '
                '<code>stair_climber_description</code> (p. ej. <code>camera_link</code> y un link para el '
                'ultrasonidos, colgando de la cabeza), con la posición y orientación medidas en el CAD. Marcar su '
                'origen en un comentario (<code>&lt;!-- medido: CAD --&gt;</code>, regla 4.2 del repo).',
                '<b>3.</b> Sensores de Gazebo sobre esos links y <code>ros_gz_bridge</code> hacia ROS 2.',
                '<b>4.</b> Probar el robot completo: ver la imagen y la distancia en RViz con el robot en la '
                'escalera simulada.',
            ]),
            ('Detalles', [
                '<b>[V]</b> Regla 4.3 del repo: los nombres de topics y frames deben ser <b>los mismos en '
                'simulación y en el robot real</b>. La cámara simulada debe publicar lo mismo que '
                '<code>camera_ros</code> (imagen y <code>camera_info</code>) y el ultrasonidos, '
                '<code>sensor_msgs/Range</code> en el topic de la tarea 5.',
                '<b>[R]</b> Configurar la cámara simulada con la resolución que se use en la real y un campo de '
                'visión parecido al de la v1.3 (consultar su ficha), para que la visión se comporte igual.',
                '<b>[H]</b> Gazebo Harmonic no parece tener un sensor de ultrasonidos propio. <b>[R]</b> Usar un '
                '<code>gpu_lidar</code> con pocos rayos en un cono estrecho y un nodo pequeño que convierta el '
                'LaserScan en <code>Range</code> (la distancia mínima). Comprobarlo en la documentación de '
                'gz-sensors.',
                '<b>[R]</b> Para la prueba 2 completa, añadir también el tubo-obstáculo a '
                '<code>stair_climber_bringup/worlds/stairs.sdf</code> (tamaño y posición: preguntar a Justo).',
                'Mientras no exista el CAD definitivo se puede preparar el sensor en una posición provisional, '
                'marcada como <i>estimada</i>, y corregirla después.',
            ]),
        ],
        done=['Sensores en el xacro y en Gazebo, con README de description/bringup actualizado.',
              'Imagen y distancia simuladas visibles en RViz con los mismos topics que en el robot real.',
              'La CI (URDF + build) en verde.'],
    ),
    dict(
        n=8, title='Nodo orquestador de movimiento (autonomía)', prio='Alta', owner='Por asignar',
        needs='5, 6 y 7 terminadas, y la locomoción de Justo. <b>Es la última tarea.</b>',
        finish='Emote de subida (Justo) e interfaz de inicio/parada.', unlocks='La prueba 2 de la demo.',
        quotes=['Una persona tiene que programar el nodo orquestador de movimiento, lee la informacion de donde '
                'estan las escaleras y los obstaculos y comanda a calleja con cmd_vel para realizar la tarea, leee '
                'el  nodo de deteccion visual y el nodo de distancia frontal para tomar decisiones PRIORIDAD ALTA .',
                'el nodo orquestador obviamente debe ser lo ultimo de todo'],
        goal='Programar el "cerebro" de la prueba 2: un nodo que lee la detección visual (tarea 6) y la distancia '
             'frontal del ultrasonidos (tarea 5), decide qué hacer y mueve a Calleja publicando en '
             '<code>/cmd_vel</code> hasta esquivar el tubo y llegar a la contrahuella del primer escalón. Va '
             '<b>al final</b> porque necesita todo lo anterior; se prueba primero en simulación (tarea 7) y luego '
             'en el robot real.',
        figure='fsm',
        steps=[
            ('Qué existe ya [V]', [
                'El gateo de Calleja (<code>stair_climber_locomotion</code>, de Justo) se mueve con '
                '<code>geometry_msgs/Twist</code> en <b><code>/cmd_vel</code></b>: avanzar, retroceder, avanzar '
                'en arco y girar sobre sí mismo. <b>No</b> admite movimiento lateral (se ignora).',
                'Acción <code>/stair_climber/execute_emote</code> para movimientos predefinidos (la subida del '
                'escalón irá ahí como emote; aún no existe) y servicio <code>/stair_climber/shutdown</code> '
                'para parar.',
                'Prueba 2 del enunciado: el robot parte a <b>20 cm de la contrahuella</b>, debe esquivar el '
                'obstáculo y detectar la contrahuella de forma autónoma en <b>≤ 1 min</b>.',
            ]),
            ('Qué hay que hacer', [
                'Nodo en C++ (rclcpp) con una <b>máquina de estados</b> como la del diagrama (propuesta). Irá en '
                'el paquete <code>stair_climber_behavior</code>, previsto en la arquitectura del repo.',
                'Las interfaces (topics, tipos, frames, unidades) las acuerdan antes las tareas 5, 6 y 7 con '
                'quien vaya a hacer esta; así, al llegar aquí, no hay que cambiar nada de lo anterior.',
                '<b>[R]</b> Umbrales, velocidades y tiempos como parámetros ROS (YAML), no fijos en el código. '
                'Parar el robot si deja de llegar información de los sensores (timeout).',
                'Esperar al botón de inicio y atender al de parada (interfaz de inicio/parada obligatoria por el '
                'enunciado). Mostrar el estado con los LEDs si da tiempo.',
                '<i>Posición y tamaño exactos del tubo: preguntar a Justo.</i>',
            ]),
        ],
        done=['Nodo con README (estados, topics, parámetros y cómo lanzarlo).',
              'Prueba en simulación con los sensores simulados, registrada en <code>docs/</code>.',
              'Prueba en el robot real antes del simulacro del 16-dic.'],
    ),
]

INTERFACES = [
    ('/camera/image_raw, /camera/camera_info', 'sensor_msgs/Image, CameraInfo', 'camera_ros (real) · 7 (sim)',
     '6', 'existe; nombres por defecto, verificar'),
    ('escalera (topic a acordar)', 'a acordar (estándar o propio)', '6', '8', 'por acordar'),
    ('obstáculo (topic a acordar)', 'a acordar (estándar o propio)', '6', '8', 'por acordar'),
    ('/front_distance (propuesto)', 'sensor_msgs/Range', '5 (real) · 7 (sim)', '8', 'propuesta'),
    ('inicio/parada (a acordar)', 'a acordar', 'botón (por asignar)', '8', 'por acordar'),
    ('/cmd_vel', 'geometry_msgs/Twist', '8', 'locomoción', 'existe'),
    ('/stair_climber/execute_emote', 'lsrc_interfaces/ExecuteEmote', 'locomoción', '8 (cliente)',
     'existe; subida pendiente'),
    ('/stair_climber/shutdown', 'std_srvs/Trigger', 'locomoción', '8 (cliente)', 'existe'),
]

EXTRA = [
    ('Interfaz de inicio/parada',
     'Botón físico + LEDs y su nodo. <b>Es una restricción del enunciado</b>: sin ella, la nota total se '
     'limita al 50 %. Encaja con las tareas 1 (cableado) y 8 (la usa).'),
    ('Documentación y autoevaluación',
     'Manual de usuario y mantenimiento, informe técnico (debe permitir replicar el robot), ensayos en '
     '<code>docs/</code> y cada uno su registro en <code>docs/contribuciones.md</code> (≥ 250 caracteres por '
     'persona: si falta, todo el grupo tiene un 1 en la autoevaluación).'),
    ('Medidas del robot montado',
     'Pesar el robot y medir la velocidad real de los servos (no está en el datasheet).'),
]

SOURCES = [
    'https://cdimage.ubuntu.com/releases/24.04/release/',
    'https://ubuntu.com/download/server/arm',
    'https://docs.ros.org/en/jazzy/Releases/Release-Jazzy-Jalisco.html',
    'https://docs.ros.org/en/jazzy/How-To-Guides/Installing-on-Raspberry-Pi.html',
    'https://docs.ros.org/en/jazzy/p/camera_ros/ y https://github.com/christianrauch/camera_ros',
    'https://discourse.openrobotics.org/t/installation-and-configuration-of-the-raspberry-pi-camera-on-a-ros-2-'
    'jazzy-raspberry-pi-5/45177',
    'sensor_msgs/msg/Range: https://docs.ros.org/en/jazzy/p/sensor_msgs/',
    'Parallax Standard Servo #900-00005 (datasheet) y CLAUDE.md del repo (hardware).',
]

LEVEL = {1: 0, 2: 0, 3: 0, 4: 0, 5: 1, 6: 1, 7: 1, 8: 2}


def badge(prio):
    return f'<span class="badge" style="background:{PRIO_COLOR[prio]}">{esc(prio)}</span>'


def task_html(t):
    secs = ''.join(f'<h4>{esc(h)}</h4><ul>{"".join(f"<li>{b}</li>" for b in items)}</ul>'
                   for h, items in t['steps'])
    fig = f'<img class="fig" src="figs/{t["figure"]}.svg">' if t['figure'] else ''
    done = ''.join(f'<li>{d}</li>' for d in t['done'])
    quotes = ''.join(f'<p>"{esc(q)}"</p>' for q in t['quotes'])
    return f'''<div class="pb"></div>
<div class="taskhead" style="border-color:{PRIO_COLOR[t["prio"]]}">
<span class="num" style="background:{PRIO_COLOR[t["prio"]]}">{t["n"]}</span>
<span class="ttl">{esc(t["title"])}</span><br>
Prioridad: {badge(t["prio"])} &nbsp; Responsable: <b>{esc(t["owner"])}</b> &nbsp; Nivel {LEVEL[t["n"]]}</div>
<table class="dep"><tr><th>No puede empezar hasta</th><td>{t["needs"]}</td></tr>
<tr><th>Para terminarla</th><td>{t["finish"]}</td></tr>
<tr><th>Desbloquea</th><td>{t["unlocks"]}</td></tr></table>
<div class="quote"><div class="ql">Texto original de Justo</div>{quotes}</div>
<h3>Interpretación</h3>
<div class="box"><b>Objetivo:</b> {t["goal"]}</div>
{fig}{secs}
<div class="done"><b>Se considera terminada cuando:</b><ul>{done}</ul></div>
<div class="ask">¿Dudas sobre esta tarea? <b>Preguntar a Justo.</b></div>'''


def build_html():
    rows = ''.join(
        f'<tr><td class="c">{t["n"]}</td><td>{esc(t["title"])}</td><td class="c">{LEVEL[t["n"]]}</td>'
        f'<td>{badge(t["prio"])}</td><td>{esc(t["owner"])}</td><td>{t["needs"]}</td></tr>'
        for t in TASKS)
    ifaces = ''.join(f'<tr><td><code>{esc(a)}</code></td><td>{esc(b)}</td><td>{esc(c)}</td><td>{esc(d)}</td>'
                     f'<td>{esc(e)}</td></tr>' for a, b, c, d, e in INTERFACES)
    extra = ''.join(f'<tr><td><b>{esc(a)}</b></td><td>{b}</td></tr>' for a, b in EXTRA)
    src = ''.join(f'<li>{esc(s)}</li>' for s in SOURCES)
    tasks = ''.join(task_html(t) for t in TASKS)
    return f'''<!DOCTYPE html><html lang="es"><head><meta charset="utf-8">
<title>Calleja - tareas pendientes</title><style>
@page {{ size: A4; margin: 14mm 15mm 14mm 15mm; }}
body {{ font-family: "DejaVu Sans", Arial, sans-serif; font-size: 9.4pt; line-height: 1.38; color: #222; }}
h1 {{ font-size: 20pt; margin: 0 0 1mm 0; }}
h2 {{ font-size: 13pt; border-bottom: 2px solid #4a90d9; padding-bottom: 1mm; margin-top: 6mm; }}
h3 {{ font-size: 11pt; margin: 3mm 0 1mm 0; }}
h4 {{ font-size: 9.8pt; margin: 2.5mm 0 0.5mm 0; color: #2c3e50; }}
ul {{ margin: 0.5mm 0 1mm 0; padding-left: 5mm; }}
li {{ margin-bottom: 0.6mm; }}
.sub {{ color: #555; margin-bottom: 3mm; }}
.box {{ background: #f3f7fc; border-left: 4px solid #4a90d9; padding: 2.2mm 4mm; margin: 2mm 0; }}
.warn {{ background: #fdf3f2; border-left: 4px solid #c0392b; padding: 2.2mm 4mm; margin: 2mm 0; }}
.quote {{ background: #fafafa; border: 1px dashed #aaa; padding: 2.5mm 4mm; margin: 2mm 0; font-style: italic;
          color: #444; }}
.quote p {{ margin: 0 0 1.5mm 0; }}
.ql {{ font-style: normal; font-size: 7.5pt; text-transform: uppercase; color: #888; letter-spacing: 0.5px;
       margin-bottom: 1mm; }}
.done {{ page-break-inside: avoid; background: #eef8f0; border-left: 4px solid #27ae60; padding: 1.8mm 4mm; margin: 2.5mm 0; }}
.ask {{ font-size: 8.6pt; color: #555; text-align: right; }}
.taskhead {{ border-left: 6px solid; padding: 1mm 0 1mm 3mm; margin-bottom: 2mm; }}
.num {{ display: inline-block; color: #fff; border-radius: 50%; width: 8mm; height: 8mm; line-height: 8mm;
        text-align: center; font-weight: bold; font-size: 12pt; margin-right: 2mm; }}
.ttl {{ font-size: 14pt; font-weight: bold; }}
.badge {{ color: #fff; border-radius: 3px; padding: 0.2mm 1.8mm; font-size: 8pt; font-weight: bold; }}
table {{ border-collapse: collapse; width: 100%; font-size: 8.4pt; margin: 2mm 0; }}
th, td {{ border: 1px solid #ccc; padding: 1.2mm 1.8mm; text-align: left; vertical-align: top; }}
th {{ background: #eef2f7; }}
td.c {{ text-align: center; font-weight: bold; }}
table.dep th {{ width: 27%; background: #fff4e0; }}
img.fig {{ width: 100%; display: block; margin: 2mm auto; page-break-inside: avoid; }}
code {{ font-size: 8.4pt; background: #f2f2f2; padding: 0 1mm; }}
.pb {{ page-break-before: always; }}
.legend {{ font-size: 8pt; color: #555; }}
</style></head><body>

<h1>Calleja: tareas pendientes del grupo</h1>
<div class="sub">Versión {VERSION} · Repo: <code>github.com/JustoDario/stair_climber</code> ·
Vocero: Justo Valverde · <b>Simulacro: miércoles 16-dic</b> · <b>Demo: lunes 21-dic</b></div>

<div class="box"><b>Cómo leer este documento.</b> Las tareas están <b>numeradas en su orden mínimo</b>: una
tarea no puede empezar hasta que estén hechas las que indica "No puede empezar hasta". Cada tarea tiene
primero el <b>texto original de Justo</b>, literal y entre comillas, y después una <b>interpretación</b>
ampliada. Las tareas <b>obligatorias</b> ya tienen responsable; el resto están <b>libres</b>: apuntaos en el
grupo. Etiquetas: <b>[V]</b> dato verificado (datasheet, documentación oficial o medido), <b>[H]</b> hipótesis
por comprobar, <b>[R]</b> recomendación. Si algo no está claro o falta un dato, <b>preguntad a Justo</b>: no
inventéis medidas.</div>

<div class="legend">Mientras tanto, Justo termina hoy (7-dic) el framework de locomoción adaptado a Calleja
y funcionando en simulación (gateo por <code>/cmd_vel</code>).</div>

<h2>1. Orden de las tareas y dependencias</h2>
<img class="fig" src="figs/deps.svg">
<div class="legend">Flecha continua: no se puede empezar (o probar en el robot) sin la tarea de origen. Discontinua: hace falta para montar el robot real.</div>
<table><tr><th>#</th><th>Tarea</th><th>Nivel</th><th>Prioridad</th><th>Responsable</th>
<th style="width:30%">No puede empezar hasta</th></tr>{rows}</table>
<div class="warn"><b>Nivel 0 (tareas 1-4): empezar hoy, en paralelo.</b> La 1 (compra) es la más urgente: sin
piezas no hay robot real. La 2 bloquea los sensores simulados (7): Rosi debe cerrar <b>primero</b> la
posición de la cámara y del HC-SR04. La 4 bloquea 5 y 6. <b>El orquestador (8) va al final.</b></div>

<div class="pb"></div>
<h2>2. Calendario propuesto</h2>
<img class="fig" src="figs/gantt.svg">
<div class="legend">Orientativo: cada responsable ajusta sus fechas y avisa en el grupo, pero sin saltarse el
orden de dependencias. Fines de semana en gris.</div>

<h2>3. Arquitectura ROS 2 para la prueba autónoma (propuesta)</h2>
<img class="fig" src="figs/arch.svg">
<p>Contrato de interfaces entre tareas (números = tareas). Lo marcado <b>por acordar</b> lo cierran entre
ellos los responsables de las tareas 5, 6, 7 y 8 <b>antes de programar</b>, y lo escriben en el README de su
paquete:</p>
<table><tr><th>Topic / acción</th><th>Tipo</th><th>Publica</th><th>Lee</th><th>Estado</th></tr>{ifaces}</table>
<div class="legend">Convenciones del repo: unidades SI (m, rad, s); REP-103 (x hacia delante, y a la izquierda,
z arriba; ángulos positivos a la izquierda); frames respecto a <code>base_link</code>; mismos nombres de
topics en simulación y en el robot real.</div>

<h3>Reglas para todos (resumen de <code>CONTRIBUTING.md</code>)</h3>
<ul>
<li>Una rama por tarea (<code>feat/…</code>, <code>hw/…</code>, <code>docs/…</code>) y Pull Request a
<code>main</code> revisado por otro integrante. Nadie hace push directo a <code>main</code>.</li>
<li>Commits con <b>vuestra</b> cuenta de GitHub; sin atribuciones a IA (la CI las rechaza).</li>
<li>Nodos ROS 2 en <b>C++</b>; cada paquete con su README (qué hace, cómo se lanza, topics y parámetros).</li>
<li>Apuntad lo que hacéis en <code>docs/contribuciones.md</code> y los ensayos en <code>docs/</code>.</li>
<li>No inventéis datos físicos: si algo no está medido, marcadlo como <i>estimado</i> y preguntad a Justo.</li>
</ul>
{tasks}
<div class="pb"></div>
<h2>Otras tareas sin asignar (sugeridas, no forman parte de la lista de Justo)</h2>
<p>Salen del enunciado y de <code>CLAUDE.md</code>. <b>Confirmar con Justo</b> antes de empezarlas.</p>
<table><tr><th style="width:28%">Tarea</th><th>Descripción</th></tr>{extra}</table>

<h2>Fuentes consultadas (7-dic-2026)</h2>
<ul class="legend">{src}</ul>
</body></html>'''


def main():
    chrome = shutil.which('google-chrome') or shutil.which('chromium') or shutil.which('chromium-browser')
    if not chrome:
        sys.exit('Google Chrome/Chromium not found')
    tmp = tempfile.mkdtemp(prefix='calleja_tareas_')
    figs = os.path.join(tmp, 'figs')
    os.makedirs(figs)
    for name, fn in [('deps', fig_deps), ('gantt', fig_gantt), ('arch', fig_arch), ('scene', fig_scene),
                     ('fsm', fig_fsm), ('power', fig_power)]:
        fn(os.path.join(figs, f'{name}.svg'))
    page = os.path.join(tmp, 'tareas.html')
    with open(page, 'w', encoding='utf-8') as fh:
        fh.write(build_html())
    subprocess.run([chrome, '--headless=new', '--disable-gpu', f'--user-data-dir={tmp}/profile',
                    '--no-pdf-header-footer', '--print-to-pdf-no-header',
                    f'--print-to-pdf={OUT_PDF}', 'file://' + page],
                   check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    shutil.rmtree(tmp, ignore_errors=True)
    print('written', OUT_PDF)


if __name__ == '__main__':
    main()
