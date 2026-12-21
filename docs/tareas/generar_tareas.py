#!/usr/bin/env python3
"""Generate the team task sheet (tasks.pdf, at the repository root).

Same approach as docs/contexto/generar_contexto.py: matplotlib draws the diagrams as SVG, the text is
HTML and Google Chrome (headless) prints it to PDF, so the PDF text stays machine-readable.

Tasks are numbered in their minimum order (dependency levels). To change a task, edit TASKS and DEPS
below and re-run. Justo's original requests (quotes) are translated from Spanish as literally as possible;
the original Spanish sheet is spanish/tareas.pdf (built by an earlier version of this script, see git history).

Usage (from this folder): python3 generar_tareas.py
Output: ../../tasks.pdf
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
OUT_PDF = os.path.normpath(os.path.join(HERE, '..', '..', 'tasks.pdf'))
VERSION = '1.1 (2026-12-07)'

C_ALTISIMA, C_ALTA, C_OBLIG, C_NODEF = '#c0392b', '#e67e22', '#4a90d9', '#7f8c8d'
C_ROS, C_EXIST, C_TODO, C_POWER, C_SIG = '#eaf2fb', '#e8f6ec', '#fff4e0', '#fdecea', '#f4ecf7'
C_LINE = '#2c3e50'
PRIO_COLOR = {'Highest': C_ALTISIMA, 'High': C_ALTA, 'Mandatory': C_OBLIG, 'To be defined': C_NODEF}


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
    for x, lab in [(1.5, 'LEVEL 0 · start now'), (5.45, 'LEVEL 1'), (8.9, 'LEVEL 2 · last'),
                   (11.55, 'FINAL')]:
        ax.text(x, 5.9, lab, ha='center', fontsize=7.2, fontweight='bold', color='#555555')
    for x in (3.45, 7.45, 10.4):
        ax.plot([x, x], [0.1, 5.75], color='#dddddd', lw=0.8, ls=':')
    box(ax, 0.2, 4.6, 2.6, 1.0, '2 · Head CAD (Rosi)', C_ROS, C_OBLIG, bold=True, fs=7.5)
    box(ax, 0.2, 3.2, 2.6, 1.0, '3 · Servo connector\n(Juan)', C_ROS, C_OBLIG, bold=True, fs=7.5)
    box(ax, 0.2, 1.8, 2.6, 1.0, '4 · RPi setup\n(Ubuntu, ROS 2, camera)', C_TODO, C_ALTA, bold=True, fs=7.3)
    box(ax, 0.2, 0.4, 2.6, 1.0, '1 · Electrical\n+ buying parts', C_SIG, C_ALTISIMA, bold=True, fs=7.5)
    box(ax, 4.1, 4.2, 2.7, 1.0, '7 · Sensors in\nsimulation', '#f2f4f4', C_NODEF, bold=True, fs=7.5)
    box(ax, 4.1, 2.6, 2.7, 1.0, '6 · Vision node', C_TODO, C_ALTA, bold=True, fs=7.5)
    box(ax, 4.1, 0.6, 2.7, 1.0, '5 · HC-SR04 node', C_TODO, C_ALTA, bold=True, fs=7.5)
    box(ax, 7.8, 4.4, 2.2, 0.9, 'Locomotion + climb\nemote (Justo)', C_EXIST, fs=6.8)
    box(ax, 7.8, 2.6, 2.2, 1.0, '8 · Orchestrator', C_TODO, C_ALTA, bold=True, fs=7.5)
    box(ax, 10.7, 0.2, 1.7, 5.4, 'Integration\non the real\nrobot\n↓\nrehearsal\n16-Dec\n↓\ndemo\n21-Dec',
        '#f2f2f2', fs=7.2)
    # hard dependencies (solid)
    arrow(ax, (2.8, 5.1), (4.1, 4.75), 'final slot for\ncamera and HC-SR04', fs=5.8, off=(0.0, 0.42))
    arrow(ax, (2.8, 2.6), (4.1, 3.0), 'camera\nin ROS 2', fs=5.8, off=(0.0, 0.35))
    arrow(ax, (2.8, 2.0), (4.1, 1.35), 'Pi with ROS 2', fs=5.8, off=(0.0, 0.05))
    arrow(ax, (2.8, 0.9), (4.1, 0.9), 'wiring\n(divider)', fs=5.8, off=(0.0, 0.0))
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
    ax.text(5.45, 3.99, 'head and connector printed', fontsize=5.8, color=g, ha='center', va='bottom')
    ax.plot([2.8, 3.2, 3.2, 10.65], [0.55, 0.55, 0.3, 0.3], color=g, lw=1.1, ls='--')
    arrow(ax, (10.3, 0.3), (10.7, 0.3), color=g)
    ax.text(8.9, 0.36, 'parts, power supply', fontsize=5.8, color=g, ha='center', va='bottom')
    fig.savefig(path)
    plt.close(fig)


def fig_gantt(path):
    d0 = dt.date(2026, 12, 7)
    days = [d0 + dt.timedelta(i) for i in range(15)]
    # (label, start day offset, length in days, colour, owner)
    rows = [
        ('Locomotion in simulation', 0, 1, '#95a5a6', 'Justo (today)'),
        ('1 · Wiring diagram and purchase', 1, 2, C_ALTISIMA, 'unassigned'),
        ('1 · Diagrams for the documentation', 3, 3, C_ALTISIMA, 'unassigned'),
        ('2 · Head and lid CAD', 1, 3, C_OBLIG, 'Rosi'),
        ('3 · Servo connector CAD', 1, 2, C_OBLIG, 'Juan'),
        ('Printing parts', 4, 2, '#95a5a6', 'Rosi / Juan'),
        ('4 · RPi setup (+ camera test)', 1, 2, C_ALTA, 'unassigned'),
        ('5 · HC-SR04 node', 3, 3, C_ALTA, 'unassigned'),
        ('6 · Vision node', 3, 4, C_ALTA, 'unassigned'),
        ('7 · Sensors in simulation', 4, 3, C_NODEF, 'unassigned'),
        ('8 · Orchestrator', 6, 3, C_ALTA, 'unassigned'),
        ('Assembly and integration', 5, 4, '#34495e', 'whole group'),
        ('Adjustments after the rehearsal', 10, 4, '#34495e', 'whole group'),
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
    wd = 'MTWTFSS'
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
    ax.text(0.05, -0.65, 'today', fontsize=6.3, color='#7f8c8d')
    for s in ('top', 'right'):
        ax.spines[s].set_visible(False)
    ax.set_xlabel('December 2026 (tentative proposal; keeps the dependency order)', fontsize=7)
    fig.savefig(path)
    plt.close(fig)


def fig_arch(path):
    """Proposed ROS 2 architecture for the autonomous test."""
    fig, ax = canvas(13, 6.2, (7.6, 3.6))
    box(ax, 0.2, 4.7, 2.3, 1.0, 'RPi camera v1.3 (CSI)\nor simulated camera (7)', '#f2f2f2', fs=7)
    box(ax, 0.2, 2.6, 2.3, 1.0, 'HC-SR04 (GPIO)\nor simulated (7)', '#f2f2f2', fs=7)
    box(ax, 0.2, 0.5, 2.3, 1.0, 'Button + LEDs\n(GPIO)', '#f2f2f2', fs=7.5)
    box(ax, 3.4, 4.7, 2.4, 1.0, 'camera_ros\n(exists; installed by 4)', C_EXIST, fs=7)
    box(ax, 6.5, 4.7, 2.5, 1.0, 'Staircase\n+ obstacle detection (6)', C_TODO, C_ALTA, fs=7.5, bold=True)
    box(ax, 3.4, 2.6, 2.4, 1.0, 'Ultrasonic node\n(5)', C_TODO, C_ALTA, fs=7.5, bold=True)
    box(ax, 3.4, 0.5, 2.4, 1.0, 'Start/stop\n(unassigned)', C_TODO, '#888888', fs=7.5, ls='--')
    box(ax, 6.5, 2.0, 2.5, 1.6, 'Orchestrator\n(8)\nstate\nmachine', C_TODO, C_ALTA, fs=7.5, bold=True)
    box(ax, 10.0, 3.6, 2.8, 1.5, 'stair_climber_locomotion\n(lsrc: FTG → KT)\nJusto', C_EXIST, fs=7)
    box(ax, 10.0, 1.6, 2.8, 1.2, 'legs_controller\n(ros2_control)', C_EXIST, fs=7)
    box(ax, 10.0, 0.1, 2.8, 1.0, 'Gazebo  |  PCA9685\n(6 servos)', '#f2f2f2', fs=7)
    arrow(ax, (2.5, 5.2), (3.4, 5.2))
    arrow(ax, (5.8, 5.2), (6.5, 5.2), 'image_raw', off=(0, 0.3))
    arrow(ax, (2.5, 3.1), (3.4, 3.1))
    arrow(ax, (2.5, 1.0), (3.4, 1.0))
    arrow(ax, (7.75, 4.7), (7.75, 3.6), 'staircase, obstacle\n(interface to agree)', off=(-1.05, 0.05))
    arrow(ax, (5.8, 3.1), (6.5, 3.0), 'Range', off=(0, 0.3))
    arrow(ax, (5.8, 1.0), (6.5, 2.2), 'start/stop', off=(-0.3, 0.3))
    arrow(ax, (9.0, 3.2), (10.0, 4.1), '/cmd_vel', off=(-0.35, 0.35))
    arrow(ax, (9.0, 2.5), (10.0, 3.8), 'emote\n(climb)', off=(0.25, -0.5), ls='--')
    arrow(ax, (11.4, 3.6), (11.4, 2.8), 'trayectorias', off=(0.85, 0))
    arrow(ax, (11.4, 1.6), (11.4, 1.1))
    for i, (fc, ec, lab) in enumerate([(C_EXIST, C_LINE, 'exists'), (C_TODO, C_ALTA, 'to do'),
                                       ('#f2f2f2', C_LINE, 'hardware or simulation')]):
        ax.add_patch(Rectangle((3.4 + i * 2.0, 0.02), 0.3, 0.25, fc=fc, ec=ec))
        ax.text(3.8 + i * 2.0, 0.14, lab, fontsize=6.5, va='center')
    fig.savefig(path)
    plt.close(fig)


def fig_scene(path):
    """Top view of test 2 (schematic, not to scale)."""
    fig, ax = canvas(10, 5.2, (6.2, 3.2))
    ax.add_patch(Rectangle((7.4, 0.2), 2.4, 4.8, fc='#dcdcdc', ec=C_LINE))
    ax.text(8.6, 4.65, 'Staircase\n(1st step)', ha='center', va='top', fontsize=7.5)
    ax.plot([7.4, 7.4], [0.2, 5.0], color=C_ALTISIMA, lw=3)
    ax.text(7.25, 0.45, 'riser\n178 mm', ha='right', fontsize=6.8, color=C_ALTISIMA)
    ax.add_patch(Rectangle((0.6, 1.9), 1.6, 1.4, fc='#d6e6f7', ec=C_OBLIG, lw=1.4))
    ax.text(1.4, 2.6, 'Calleja', ha='center', va='center', fontsize=7.5)
    arrow(ax, (2.2, 2.6), (2.9, 2.6), color=C_OBLIG)
    ax.text(1.4, 1.65, 'front →', ha='center', fontsize=6.5, color=C_OBLIG)
    ax.add_patch(Circle((4.8, 2.6), 0.45, fc='#f9d9a8', ec=C_ALTA, lw=1.4))
    ax.text(4.8, 1.85, 'fixed tube\n(size and position\nto be confirmed)', ha='center', va='top', fontsize=6.3,
            color='#8a4b08')
    ax.add_patch(FancyArrowPatch((2.6, 3.0), (7.2, 3.0), connectionstyle='arc3,rad=-0.45',
                                 arrowstyle='-|>', mutation_scale=10, ls='--', color='#27ae60', lw=1.3))
    ax.text(4.8, 4.45, 'avoidance (example)', ha='center', fontsize=6.8, color='#27ae60')
    arrow(ax, (2.2, 0.6), (7.4, 0.6), 'start distance: 20 cm from the riser (assignment)', both=True,
          off=(0, 0.25), fs=6.5)
    ax.text(0.2, 5.05, 'Top view, schematic (NOT to scale). Time limit: 1 min.', fontsize=6.5,
            color='#555555', va='top')
    fig.savefig(path)
    plt.close(fig)


def fig_fsm(path):
    """Proposed state machine for the orchestrator."""
    fig, ax = canvas(13, 4.4, (7.6, 2.6))
    st = [('WAIT\n(solid LED)', 0.2, 2.6), ('ORIENT\ntowards staircase', 2.8, 2.6),
          ('ADVANCE', 5.4, 2.6), ('AVOID\nobstacle', 5.4, 0.3), ('RISER\ndetected', 8.0, 2.6),
          ('CLIMB\n(emote, future)', 10.6, 2.6)]
    for t, x, y in st:
        box(ax, x, y, 2.2, 1.2, t, C_TODO, C_ALTA, fs=7.2)
    arrow(ax, (2.4, 3.2), (2.8, 3.2))
    ax.text(2.6, 3.95, 'start\nbutton', ha='center', fontsize=6.2)
    arrow(ax, (5.0, 3.2), (5.4, 3.2))
    ax.text(5.2, 4.05, 'staircase\ncentred', ha='center', fontsize=6.2)
    arrow(ax, (7.6, 3.2), (8.0, 3.2))
    ax.text(7.8, 4.05, 'distance\n< threshold', ha='center', fontsize=6.2)
    arrow(ax, (10.2, 3.2), (10.6, 3.2))
    arrow(ax, (6.2, 2.6), (6.2, 1.5), 'obstacle\nahead', off=(-0.75, 0), fs=6.2)
    arrow(ax, (6.9, 1.5), (6.9, 2.6), 'clear', off=(0.45, 0), fs=6.2)
    box(ax, 9.0, 0.3, 3.8, 1.1, 'STOP (from any state):\nstop button or time out',
        '#fdecea', C_ALTISIMA, fs=6.8)
    fig.savefig(path)
    plt.close(fig)


def fig_power(path):
    """Preliminary electrical block diagram. Everything here must be verified in task 5."""
    fig, ax = canvas(13, 6.6, (7.6, 3.9))
    box(ax, 0.2, 2.6, 2.4, 1.4, 'LiPo 2S\n7.4 V nominal\n(8.4 V charged)\n2200 mAh', C_POWER, C_ALTISIMA,
        fs=7)
    box(ax, 3.2, 2.6, 2.0, 1.4, 'Main switch\n+ fuse\n(recommended)', '#ffffff', '#888888', fs=6.6,
        ls='--')
    box(ax, 6.0, 4.4, 2.4, 1.2, 'UBEC → servos\noutput ≤ 6 V\n(confirm)', C_POWER, C_ALTISIMA, fs=7)
    box(ax, 6.0, 0.9, 2.4, 1.2, 'Step-down → 5 V\n≥ 2.5 A (Pi 3B)\n(confirm)', C_POWER, C_ALTISIMA, fs=7)
    box(ax, 9.3, 4.4, 2.0, 1.2, 'PCA9685\nV+ (servos)\nVCC 3.3 V', C_SIG, fs=7)
    box(ax, 11.6, 4.4, 1.3, 1.2, '6× Parallax\nservo\n4-6 V', '#f2f2f2', fs=6.6)
    box(ax, 9.3, 0.9, 2.0, 1.6, 'Raspberry Pi\n3B', C_SIG, fs=7.5, bold=True)
    box(ax, 11.6, 2.4, 1.3, 0.8, 'HC-SR04\n5 V', '#f2f2f2', fs=6.6)
    box(ax, 11.6, 1.2, 1.3, 0.8, 'Camera\nv1.3', '#f2f2f2', fs=6.6)
    box(ax, 11.6, 0.05, 1.3, 0.8, 'LEDs +\nbutton', '#f2f2f2', fs=6.6)
    arrow(ax, (2.6, 3.3), (3.2, 3.3), color=C_ALTISIMA)
    arrow(ax, (5.2, 3.5), (6.0, 5.0), '7.4-8.4 V', color=C_ALTISIMA, off=(-0.6, 0.2))
    arrow(ax, (5.2, 3.1), (6.0, 1.5), '7.4-8.4 V', color=C_ALTISIMA, off=(-0.6, -0.2))
    arrow(ax, (8.4, 5.0), (9.3, 5.0), 'V+', color=C_ALTISIMA, off=(0, 0.25))
    arrow(ax, (11.3, 5.0), (11.6, 5.0), color=C_ALTISIMA)
    arrow(ax, (8.4, 1.5), (9.3, 1.5), '5 V', color=C_ALTISIMA, off=(0, 0.25))
    arrow(ax, (10.3, 2.5), (10.3, 4.4), 'I2C (SDA/SCL)\n+ 3.3 V to VCC', both=True, off=(-0.95, 0.0), fs=6.3,
          color='#8e44ad')
    arrow(ax, (11.3, 2.2), (11.6, 2.8), '', color='#8e44ad', both=True)
    ax.text(12.25, 3.3, 'TRIG / ECHO\n(echo through divider\n5 → 3.3 V)', fontsize=5.8, ha='center', va='bottom',
            color='#8e44ad')
    arrow(ax, (11.3, 1.6), (11.6, 1.6), '', color='#8e44ad')
    ax.text(11.45, 1.75, 'CSI', fontsize=5.8, ha='center', color='#8e44ad')
    arrow(ax, (11.3, 1.0), (11.6, 0.45), '', color='#8e44ad', both=True)
    ax.text(0.2, 6.35, 'PRELIMINARY, to be verified in task 1. All grounds (GND) tied together. Red: power; '
                       'purple: signal.', fontsize=6.6, color='#555555', va='top')
    ax.text(0.2, 1.6, 'One of the two converters (UBEC or\nstep-down) outputs 5 V: confirm\nwhich and the '
                      'voltage of the other.', fontsize=6.4, color=C_ALTISIMA)
    fig.savefig(path)
    plt.close(fig)


# ---------------- content ----------------
# ---------------- content ----------------
# quotes: Justo's text, VERBATIM (do not correct it). The rest is the expanded interpretation.
# Tags: [V] verified fact, [H] hypothesis, [R] recommendation.
# Numbering = minimum order. needs: cannot start until these are done; finish: needed to finish it.
Q_RPI = ('Someone has to pick up my rpi 3b from me in class and boot it, it probably has rpi OS, this person '
         'has to do whatever possible to install the newest ubuntu that can run ros2 jazzy if possible and '
         'if needed flash whatever ubuntu is needed, install dependencies, packages, clone the repo and '
         'build it and check that everything works; also they must check whether and how my rpi camera '
         'rev1.3 works, we will no longer use an oak d lite')
Q_VISION = ('once they have finished the previous steps they must develop ros2 nodes for the path '
            'planning/movement decision node; these nodes must detect both the staircase (direction) and '
            'obstacles (the teacher said the obstacle would be a fixed tube in the middle of the path to the '
            'first step that has to be dodged/avoided); these nodes must agree with the person doing the '
            'orchestrator node on which conventions to use and all the details. High priority')
Q_SPLIT = 'the rpi + vision task should be split into rpi setup and another one for the vision node'

TASKS = [
    dict(
        n=1, title='Wiring diagrams, compatibilities and buying parts', prio='Highest', owner='Unassigned',
        needs='Nothing: start now.', finish='—', unlocks=('5 (testing it on the robot) and the assembly of the '
                                                        'real robot.'),
        quotes=['HIGHEST PRIORITY, taking into account all the components we have, one person must work on '
                'the electrical connection diagrams, rigorously check all compatibilities and voltages and '
                'hardware requirements etc. and draw connection diagrams for the documentation; also we are '
                'probably missing some parts to buy, so that must be done quickly to order what is missing '
                'quickly.'],
        goal="Design and check Calleja's whole electrical system, draw its diagrams for the documentation "
             'and, <b>first of all</b>, list what is missing and order it now: if a part does not arrive in '
             'time, there is no rehearsal.',
        figure='power',
        steps=[
            ('Components (according to the repo CLAUDE.md; check against the real parts)', [
                '2S LiPo battery 7.4 V 2200 mAh. <b>[V]</b> A charged 2S gives 8.4 V.',
                '6 Parallax Standard #900-00005 servos: <b>[V]</b> 4-6 V, 0.27 N·m torque specified at 6 V, '
                'PWM of 0.75-2.25 ms every 20 ms. Never straight to the battery!',
                'AliExpress servo controller, <i>supposedly</i> a PCA9685 (I2C, 16 channels): confirm the '
                'chip. <b>[V]</b> On PCA9685 boards the logic (VCC) and the servo power (V+) are separate; '
                'default I2C address 0x40.',
                'Raspberry Pi 3B. <b>[V]</b> Recommended supply: 5 V and 2.5 A.',
                'UBEC (servos) and 5 V step-down (Raspberry Pi): <b>one of the two outputs 5 V; confirm '
                'which and the voltage of the other</b>.',
                'HC-SR04 (5 V, ECHO at 5 V → divider) and RPi camera v1.3 (CSI ribbon cable).',
                'LEDs and start/stop button (<b>mandatory</b> in the assignment).',
            ]),
            ('What has to be checked', [
                '<b>Current budget:</b> 6 servos moving at once under load, plus the Pi. We do not have the '
                "servo's maximum (stall) current: look it up or measure it. The UBEC must handle the peak, "
                'and the Pi must not reboot when the servos pull.',
                'Servo voltage ≤ 6 V; voltage and current for the Pi; common grounds (GND); 3.3 V levels on '
                'every GPIO; I2C address of the PCA9685.',
                '<b>[R]</b> Safety: main switch, fuse and monitoring of the LiPo voltage (do not discharge '
                "it below the manufacturer's limit), and know how it is charged (charger openings, task 2).",
                'Everything must fit in the head and the cables must reach the servos without being pulled '
                'by the leg motion.',
            ]),
            ('Deliverables', [
                '<b>Shopping list today or tomorrow</b>, with link, price and delivery time. <b>[R]</b> Buy '
                'in a physical shop or with fast shipping: from AliExpress it will not arrive before 16-Dec.',
                'Block diagram and pin-by-pin wiring diagram (<b>[R]</b> KiCad or Fritzing) in '
                '<code>docs/</code>, with the Pi pin table. This goes into the technical report and the '
                'manuals.',
                'BOM (bill of materials) with prices: the technical report asks for it.',
            ]),
        ],
        done=['Order placed.', 'Diagrams and BOM in the repo.',
              'Power test: Pi + 6 servos moving with no reboots or voltage drops, recorded in '
              '<code>docs/</code>.'],
    ),
    dict(
        n=2, title='Changes to the head CAD', prio='Mandatory', owner='Rosi',
        needs='Nothing: start now (the parts to measure already exist).', finish='—',
        unlocks='7 (final position of the camera and the HC-SR04), the final tuning of 6 and the assembly.',
        quotes=["Mandatory, rosi has to make the following changes to calleja's head: make openings for the "
                'casters as shown in the video; they must also make changes related to a video I will record '
                'for the whatsapp group (in the pdf refer to this video) in which I will tell rosi to remove/sand some edges that hit the femur servo cable, and also move the charger '
                'openings to the opposite face of the head, make holes for m3 screws in the head and design '
                'the head lid so the holes match. Finally an old rpi camera rev 1.3 I had at home will be '
                'used; an inner mount must be designed in the head so the camera can see and stay fixed as '
                'explained in the video, and another recess to fit the hc-sr04 ultrasonic sensor.'],
        goal="Redesign Calleja's head to house the casters, the camera and the ultrasonic sensor, keep it "
             'from rubbing the femur servo cable, move the charger openings and close it with a screwed lid. '
             '<b>The reference is the video Justo sent to the WhatsApp group</b>: if in doubt, watch it '
             'again or ask Justo.',
        figure=None,
        steps=[
            ("List of changes (see Justo's video in the WhatsApp group)", [
                '☐ <b>Openings for the 2 ball casters</b>, as in the video. <b>[V]</b> Dimensions: Ø 20 mm '
                'ball, 24 mm tall and 30 × 30 mm assembly; only the bottom <b>7 mm</b> of the ball must '
                'stick out below.',
                '☐ <b>Remove or sand the edges</b> that hit the femur servo cable (video).',
                '☐ <b>Charger openings</b>: move them to the opposite face of the head.',
                '☐ <b>M3 screw holes</b> in the head and <b>lid design</b> with matching holes.',
                '☐ <b>Inner mount for the RPi camera v1.3</b>: the camera must be fixed and look out through '
                'a window, as explained in the video.',
                '☐ <b>Recess for the HC-SR04</b> (both transducers sticking out).',
            ]),
            ('Points to keep in mind', [
                '<b>This task blocks 7:</b> without the final slot for the camera and the HC-SR04 in the '
                'CAD, their URDF links and the simulated sensors cannot be created. <b>When the design is '
                'closed, give whoever does task 7 (and Justo) the position and orientation of the camera and '
                'the HC-SR04</b> relative to the head (or the CAD to measure them).',
                '<b>[R]</b> Measure the real camera board (and its holes) and the HC-SR04 module with a '
                'caliper before drawing; do not trust measurements from the internet. Leave room for the '
                'camera ribbon cable (CSI) to the Pi and for the ultrasonic sensor wires.',
                '<b>[R] Important:</b> during the climb the <b>front face</b> of the head slides against the '
                'step wall. If the camera or the ultrasonic sensor go on that face, they must be <b>flush or '
                'recessed</b>, never sticking out, so they do not catch or break. Confirm the face with '
                'Justo.',
                '<b>[R]</b> For printed parts, check the M3 clearance (through hole, nut or insert) on a '
                'test piece before printing the whole head.',
                'Maximum envelope <b>25 × 25 × 25 cm</b> with the legs (if exceeded, the grade is capped at '
                '50 %). Coordinate with Juan (task 3): their connector goes inside the head.',
                'Earlier head tasks still listed in <code>CLAUDE.md</code> (bumps on the front face to '
                'reduce friction, a wall to hold the femur servo screws): <i>ask Justo whether they still '
                'apply.</i>',
            ]),
        ],
        done=['Fusion 360 files + STL of the head and the lid in the repo (or linked if they are > 10 MB).',
              'Position of the camera and the HC-SR04 handed to task 7 and to Justo.',
              'Part printed and tested with the casters, the camera, the HC-SR04 and the lid fitted.'],
    ),
    dict(
        n=3, title='Servo connector: walls, bearing tube and horn slot', prio='Mandatory',
        owner='Juan', needs='Nothing: start now.', finish='Coordinate with task 2 (it goes inside the head).',
        unlocks='The assembly of the real robot.',
        quotes=['Mandatory: Juan has to make the walls of the servo connector thicker so it is not so '
                'fragile, and also edit, as I explain in the video, the length of the tube that goes into '
                'the bearing and the depth of the slot for the servo horn so the whole assembly fits well '
                'inside the head, since right now it barely fits and is off-centre; refer to the video.'],
        goal='Make the servo connector sturdier and adjust its dimensions so the assembly fits well, and '
             "centred, inside the head. <b>The reference is Justo's video in the WhatsApp group.</b>",
        figure=None,
        steps=[
            ('List of changes (see the video)', [
                '☐ <b>Thicker walls</b> on the servo connector: it is too fragile now.',
                '☐ <b>Length of the tube that goes into the bearing</b>: edit it as shown in the video.',
                '☐ <b>Depth of the servo horn slot</b>: edit it as shown in the video.',
                '☐ Check that <b>the whole assembly fits inside the head and is centred</b> (right now it '
                'barely fits and is off-centre).',
            ]),
            ('Points to keep in mind', [
                'Coordinate with Rosi (task 2): you both touch the head.',
                '<b>[R]</b> Print a test piece first to check the fit with the real bearing and horn before '
                'printing the final one.',
                'If any leg dimension changes (axes, lengths), tell Justo: it affects the model and the '
                'inverse kinematics.',
            ]),
        ],
        done=['CAD + STL in the repo.', 'Part printed and fitted in the head, centred, with a photo in the '
                                       'README or in <code>docs/</code>.'],
    ),
    dict(
        n=4, title='Raspberry Pi 3B setup (Ubuntu, ROS 2, repo and camera)', prio='High', owner='Unassigned',
        needs='Nothing: start now (pick up the Pi from Justo in class).', finish='—',
        unlocks='5 and 6 (they need the Pi with ROS 2 and the camera working).',
        quotes=[Q_RPI, Q_SPLIT],
        goal="Get the robot's Raspberry Pi 3B running Ubuntu + ROS 2 Jazzy with the repo built, and check "
             'whether the Raspberry Pi camera v1.3 works (it replaces the OAK-D Lite, no longer used) and '
             'how to use it from ROS 2. It is the base for tasks 5 and 6.',
        figure=None,
        steps=[
            ('A. Boot and operating system', [
                'Pick up the Pi 3B from Justo in class. Boot it as it is and see what is on the card '
                '<i>(probably Raspberry Pi OS)</i>.',
                '<b>[R] Before erasing anything, test the camera with Raspberry Pi OS</b> '
                '(<code>rpicam-hello --list-cameras</code>, <code>rpicam-still -o prueba.jpg</code>). That '
                'way, if it later fails on Ubuntu, we will know it is a software problem and not the camera '
                'or the cable.',
                '<b>[V]</b> ROS 2 Jazzy has Tier 1 support on <b>Ubuntu 24.04 LTS arm64</b>, and Ubuntu '
                'publishes a preinstalled <b>Ubuntu Server 24.04 image for Raspberry Pi</b> that includes '
                'the Pi 3. <b>[R]</b> Use the Server version (no desktop): the Pi 3B only has 1 GB of RAM. '
                'Flash it with Raspberry Pi Imager, enabling SSH and Wi-Fi from the Imager itself.',
                '<b>[V]</b> Install ROS 2 Jazzy with the official guide (<i>Installing on Raspberry Pi</i> '
                'on docs.ros.org): on Ubuntu for Raspberry Pi the apt '
                '<code>updates</code>/<code>backports</code> repositories must be enabled first. <b>[R]</b> '
                'Install <code>ros-jazzy-ros-base</code> (no RViz or Gazebo): Gazebo does not run on the Pi.',
            ]),
            ('B. Repo and build', [
                'Clone the repo into <code>~/calleja_ws/src/</code>, <code>rosdep install</code> and '
                '<code>colcon build</code>, and write down every step in a README (it counts as a user '
                'manual).',
                '<b>[H]</b> With 1 GB of RAM the C++ build may run out of memory. <b>[R]</b> Create a 2 GB '
                'swapfile and build serially: <code>MAKEFLAGS=-j1 colcon build --executor sequential</code>. '
                'Build only what runs on the robot (<code>--packages-up-to stair_climber_locomotion</code>), '
                'not the simulation.',
                '<b>[V]</b> The locomotion framework (<code>legged_servo_robot_control</code>) is imported '
                'with <code>vcs import</code> from <code>thirdparty.repos</code>: if cloning it fails, ask '
                'Justo.',
            ]),
            ('C. Camera in ROS 2', [
                ('<b>[V]</b> The v1.3 camera uses the OmniVision <b>OV5647</b> sensor and connects through '
                 'the CSI connector.'),
                '<b>[V]</b> There is a <code>camera_ros</code> driver (libcamera) for Jazzy: <code>sudo apt '
                'install ros-jazzy-camera-ros</code> and <code>ros2 run camera_ros camera_node</code>. '
                '<b>[V]</b> According to its documentation, full support for the Raspberry Pi cameras may '
                'require building the Raspberry Pi fork of libcamera. <b>[H]</b> On Ubuntu the camera '
                'overlay may need to be set in <code>config.txt</code> on the boot partition.',
                'Document what works and how: resolution and fps achieved, Pi CPU usage, approximate latency '
                'and names of the published topics. <b>[R]</b> Work at low resolution (e.g. 320×240 or '
                '640×480): the Pi 3B is slow.',
            ]),
        ],
        done=['Pi with Ubuntu + ROS 2 Jazzy, reachable over SSH, with the repo built.',
              'Camera publishing images in ROS 2 (or, if that fails, a report of what fails).',
              'README with the step-by-step installation and the camera test report.'],
    ),
    dict(
        n=5, title='HC-SR04 ultrasonic sensor node', prio='High', owner='Unassigned',
        needs='4 (Pi with ROS 2). To test it on the robot, also 1 (wiring with the divider checked).',
        finish='Agree on the topic with 7 and 8.', unlocks='7 (same topic and message in simulation) and 8.',
        quotes=['Knowing we have an HC-SR04 ultrasonic sensor we need a hardware interface or some ros node '
                'that accesses the gpio to read the ultrasonic sensor and publishes a standard data type if '
                'there is one (like laserscan but with a single laser) or creates a message interface that '
                'will contain the front distance readings. HIGH PRIORITY.'],
        goal='A ROS 2 node on the Raspberry Pi that reads the HC-SR04 through GPIO and publishes the front '
             'distance in a standard message, so the orchestrator knows when it is close to the riser or to '
             'an obstacle.',
        figure=None,
        steps=[
            ('Message: a standard one already exists [V]', [
                '<code>sensor_msgs/msg/Range</code> is exactly "a single-ray LaserScan": fields '
                '<code>range</code> (m), <code>min_range</code>, <code>max_range</code>, '
                '<code>field_of_view</code> (rad) and <code>radiation_type = ULTRASOUND</code>. <b>No custom '
                'message is needed.</b>',
                '<b>[R]</b> Proposed topic: <code>/front_distance</code>, with <code>header.frame_id</code> '
                'set to the sensor frame that task 7 adds to the URDF. If there is no echo or the reading is '
                'out of range, publish <code>+inf</code>/<code>-inf</code> as the message definition says.',
            ]),
            ('How to read it', [
                'How the HC-SR04 works (usual datasheet): <b>10 µs</b> pulse on TRIG; the ECHO pulse lasts '
                'as long as the sound takes to go and come back: distance = t · 343 m/s / 2 (at about 20 °C).',
                '<b>[V] Electrical:</b> it is powered at 5 V and ECHO outputs 5 V. The Raspberry Pi GPIO is '
                '<b>3.3 V</b>: a <b>voltage divider</b> is needed on ECHO (task 1 checks it). TRIG at 3.3 V '
                'usually works <b>[H]</b>.',
                '<b>[R]</b> C++ node with <b>libgpiod</b> (the standard GPIO access on Ubuntu). Use the '
                'kernel timestamps of the edge events to measure ECHO: timing it in a program loop gives '
                'jittery readings. Check which libgpiod version Ubuntu 24.04 ships: API v1 and v2 differ.',
                '<b>[R]</b> A simple node is enough: the orchestrator only needs the topic. A '
                '<code>ros2_control</code> hardware interface is more work and adds nothing here.',
                '<b>[R]</b> About 10-15 Hz (leave ≥ 60 ms between measurements so echoes do not mix) and a '
                'median filter of 3-5 samples. Rate, pins and filter as parameters.',
            ]),
        ],
        done=['Node with a README (wiring, pins, parameters, topic).',
              'Test at known distances (e.g. 5, 10, 20, 50 cm against a wall) and an error table in '
              '<code>docs/</code>.'],
    ),
    dict(
        n=6, title='Vision nodes: staircase and obstacle', prio='High', owner='Unassigned',
        needs='4 (camera working in ROS 2 on the Pi).',
        finish='2 printed with the camera mounted in its final place (to tune with the real view). Agree on '
               'the interface with 8.',
        unlocks='8.',
        quotes=[Q_VISION, Q_SPLIT],
        goal='Program the nodes that, from the camera image, detect the staircase (and its direction) and '
             'the obstacle, and publish that information so the orchestrator (task 8) decides how to move.',
        figure='scene',
        steps=[
            ('What to detect', [
                '<b>Staircase:</b> detect the first step and its <b>direction</b> relative to the robot '
                '(angle of the riser edge against the direction of travel) and, if possible, whether it is '
                'centred in the image.',
                '<b>Obstacle:</b> according to the teacher, a <b>fixed tube</b> halfway to the first step, '
                'which has to be avoided. Detect whether it is ahead and which side is better to pass. '
                '<i>Its size, colour and whether it stands upright or lies down: ask Justo.</i>',
            ]),
            ('How', [
                '<b>[R]</b> Classical vision with OpenCV (edges, Hough lines, colour or contours), because a '
                'neural network will probably be too slow on the Pi 3B <b>[H]</b>. Nodes in C++ (repo rule) '
                'and thresholds as ROS parameters, not hard-coded.',
                '<b>[R]</b> While the head is not printed, develop with photos or rosbags recorded with the '
                'camera at roughly the height it will be, on the Lab III staircase. Final tuning with the '
                'camera mounted (task 2). Once the simulated camera exists (task 7), test there too.',
                '<b>Agree with whoever does task 8, before programming:</b> topic names, message type '
                '(standard or custom in an interfaces package), frame (<code>base_link</code>, REP-103: x '
                'forward, angles in rad and positive to the left) and rate. See the interface table.',
            ]),
        ],
        done=['Nodes with their README (topics, parameters, how to launch them).',
              'Tested with real images of the Lab III staircase and with the tube (or something similar).'],
    ),
    dict(
        n=7, title='Simulated camera and ultrasonic sensor in Gazebo', prio='To be defined', owner='Unassigned',
        needs='2 (final slot for the camera and the HC-SR04 in the CAD → real position of the sensors).',
        finish=('Same topics and messages as 5 and 6 (agree on them together). Justo maintains the model: tell '
                'Justo.'),
        unlocks='8 (testing the whole robot in simulation).',
        quotes=['Also I want you to add as a task adding simulated ultrasonic sensors and camera to the '
                'simulation, in the same position as the real ones, so they can be used to test the whole '
                'robot in simulation.',
                'for example the camera cannot be modelled in simulation if the joint/link does not exist, '
                'and the link cannot exist if the final slot where the camera will be mounted does not exist '
                'in the cad.'],
        goal='Add a simulated camera and ultrasonic sensor to the robot model, <b>in the same position and '
             'orientation as the real ones</b>, publishing <b>the same topics and message types</b> as the '
             'real nodes (tasks 5 and 6). That way the orchestrator and the vision are tested with the whole '
             'robot in Gazebo before the robot is assembled.',
        figure=None,
        steps=[
            ('Mandatory order inside the task', [
                '<b>1.</b> Final slot for the camera and the HC-SR04 in the head CAD (task 2 closes it). '
                'Without it there is no real position to copy.',
                '<b>2.</b> Fixed links and joints for the sensors in the '
                '<code>stair_climber_description</code> xacro (e.g. <code>camera_link</code> and a link for '
                'the ultrasonic sensor, attached to the head), with the position and orientation measured in '
                'the CAD. Mark their origin in a comment (<code>&lt;!-- measured: CAD --&gt;</code>, repo '
                'rule 4.2).',
                '<b>3.</b> Gazebo sensors on those links and <code>ros_gz_bridge</code> to ROS 2.',
                '<b>4.</b> Test the whole robot: see the image and the distance in RViz with the robot on '
                'the simulated staircase.',
            ]),
            ('Details', [
                '<b>[V]</b> Repo rule 4.3: topic and frame names must be <b>the same in simulation and on '
                'the real robot</b>. The simulated camera must publish the same as <code>camera_ros</code> '
                '(image and <code>camera_info</code>) and the ultrasonic sensor '
                '<code>sensor_msgs/Range</code> on the task 5 topic.',
                '<b>[R]</b> Configure the simulated camera with the resolution used on the real one and a '
                'field of view similar to the v1.3 (check its datasheet), so the vision behaves the same.',
                '<b>[H]</b> Gazebo Harmonic does not seem to have its own ultrasonic sensor. <b>[R]</b> Use '
                'a <code>gpu_lidar</code> with few rays in a narrow cone and a small node that turns the '
                'LaserScan into a <code>Range</code> (the minimum distance). Check it in the gz-sensors '
                'documentation.',
                '<b>[R]</b> For the full test 2, also add the tube obstacle to '
                '<code>stair_climber_bringup/worlds/stairs.sdf</code> (size and position: ask Justo).',
                'While the final CAD does not exist, the sensor can be set up in a provisional position, '
                'marked as <i>estimated</i>, and corrected later.',
            ]),
        ],
        done=['Sensors in the xacro and in Gazebo, with the description/bringup README updated.',
              'Simulated image and distance visible in RViz with the same topics as on the real robot.',
              'CI (URDF + build) green.'],
    ),
    dict(
        n=8, title='Motion orchestrator node (autonomy)', prio='High', owner='Unassigned',
        needs="5, 6 and 7 finished, and Justo's locomotion. <b>It is the last task.</b>",
        finish='Climb emote (Justo) and start/stop interface.', unlocks='Test 2 of the demo.',
        quotes=['One person has to program the motion orchestrator node; it reads the information about '
                'where the stairs and the obstacles are and commands calleja with cmd_vel to do the task; it '
                'reads the visual detection node and the front distance node to make decisions. HIGH '
                'PRIORITY.',
                'the orchestrator node obviously must be the very last thing'],
        goal='Program the "brain" of test 2: a node that reads the visual detection (task 6) and the front '
             'distance from the ultrasonic sensor (task 5), decides what to do and moves Calleja by '
             'publishing on <code>/cmd_vel</code> until it has avoided the tube and reached the riser of the '
             'first step. It goes <b>last</b> because it needs everything before it; it is tested first in '
             'simulation (task 7) and then on the real robot.',
        figure='fsm',
        steps=[
            ('What already exists [V]', [
                "Calleja's crawl (<code>stair_climber_locomotion</code>, by Justo) moves with "
                '<code>geometry_msgs/Twist</code> on <b><code>/cmd_vel</code></b>: forward, backward, '
                'forward in an arc and turning in place. It does <b>not</b> support sideways motion (it is '
                'ignored).',
                'Action <code>/stair_climber/execute_emote</code> for predefined movements (the step climb '
                'will go there as an emote; it does not exist yet) and service '
                '<code>/stair_climber/shutdown</code> to stop.',
                'Test 2 of the assignment: the robot starts <b>20 cm from the riser</b>, must avoid the '
                'obstacle and detect the riser autonomously in <b>≤ 1 min</b>.',
            ]),
            ('What has to be done', [
                'C++ node (rclcpp) with a <b>state machine</b> like the one in the diagram (proposal). It '
                'will go in the <code>stair_climber_behavior</code> package, planned in the repo '
                'architecture.',
                'The interfaces (topics, types, frames, units) are agreed beforehand by tasks 5, 6 and 7 '
                'with whoever is going to do this one; that way, when we get here, nothing before has to '
                'change.',
                '<b>[R]</b> Thresholds, speeds and times as ROS parameters (YAML), not hard-coded. Stop the '
                'robot if sensor data stops arriving (timeout).',
                'Wait for the start button and react to the stop button (start/stop interface required by '
                'the assignment). Show the state with the LEDs if there is time.',
                '<i>Exact position and size of the tube: ask Justo.</i>',
            ]),
        ],
        done=['Node with a README (states, topics, parameters and how to launch it).',
              'Test in simulation with the simulated sensors, recorded in <code>docs/</code>.',
              'Test on the real robot before the 16-Dec rehearsal.'],
    ),
]

INTERFACES = [
    ('/camera/image_raw, /camera/camera_info', 'sensor_msgs/Image, CameraInfo', 'camera_ros (real) · 7 (sim)',
     '6', 'exists; default names, check'),
    ('staircase (topic to agree)', 'to agree (standard or custom)', '6', '8', 'to agree'),
    ('obstacle (topic to agree)', 'to agree (standard or custom)', '6', '8', 'to agree'),
    ('/front_distance (proposed)', 'sensor_msgs/Range', '5 (real) · 7 (sim)', '8', 'proposal'),
    ('start/stop (to agree)', 'to agree', 'button (unassigned)', '8', 'to agree'),
    ('/cmd_vel', 'geometry_msgs/Twist', '8', 'locomotion', 'exists'),
    ('/stair_climber/execute_emote', 'lsrc_interfaces/ExecuteEmote', 'locomotion', '8 (client)',
     'exists; climb pending'),
    ('/stair_climber/shutdown', 'std_srvs/Trigger', 'locomotion', '8 (client)', 'exists'),
]

EXTRA = [
    ('Start/stop interface',
     'Physical button + LEDs and their node. <b>It is a constraint of the assignment</b>: without it, the '
     'total grade is capped at 50 %. It fits with tasks 1 (wiring) and 8 (uses it).'),
    ('Documentation and self-assessment',
     'User and maintenance manual, technical report (it must allow replicating the robot), trials in '
     "<code>docs/</code> and each person's log in <code>docs/contribuciones.md</code> (≥ 250 characters per "
     'person: if missing, the whole group gets a 1 in the self-assessment).'),
    ('Measurements of the assembled robot',
     'Weigh the robot and measure the real servo speed (it is not in the datasheet).'),
]

SOURCES = [
    'https://cdimage.ubuntu.com/releases/24.04/release/',
    'https://ubuntu.com/download/server/arm',
    'https://docs.ros.org/en/jazzy/Releases/Release-Jazzy-Jalisco.html',
    'https://docs.ros.org/en/jazzy/How-To-Guides/Installing-on-Raspberry-Pi.html',
    'https://docs.ros.org/en/jazzy/p/camera_ros/ and https://github.com/christianrauch/camera_ros',
    'https://discourse.openrobotics.org/t/installation-and-configuration-of-the-raspberry-pi-camera-on-a-ros-2-'
    'jazzy-raspberry-pi-5/45177',
    'sensor_msgs/msg/Range: https://docs.ros.org/en/jazzy/p/sensor_msgs/',
    'Parallax Standard Servo #900-00005 (datasheet) and the repo CLAUDE.md (hardware).',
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
Priority: {badge(t["prio"])} &nbsp; Owner: <b>{esc(t["owner"])}</b> &nbsp; Level {LEVEL[t["n"]]}</div>
<table class="dep"><tr><th>Cannot start until</th><td>{t["needs"]}</td></tr>
<tr><th>To finish it</th><td>{t["finish"]}</td></tr>
<tr><th>Unlocks</th><td>{t["unlocks"]}</td></tr></table>
<div class="quote"><div class="ql">Justo's original request (translated from Spanish)</div>{quotes}</div>
<h3>Interpretation</h3>
<div class="box"><b>Goal:</b> {t["goal"]}</div>
{fig}{secs}
<div class="done"><b>It is done when:</b><ul>{done}</ul></div>
<div class="ask">Questions about this task? <b>Ask Justo.</b></div>'''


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
    return f'''<!DOCTYPE html><html lang="en"><head><meta charset="utf-8">
<title>Calleja - pending tasks</title><style>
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

<h1>Calleja: the group's pending tasks</h1>
<div class="sub">Version {VERSION} · Repo: <code>github.com/JustoDario/stair_climber</code> ·
Spokesperson: Justo Valverde · <b>Rehearsal: Wednesday 16-Dec</b> · <b>Demo: Monday 21-Dec</b></div>

<div class="box"><b>How to read this document.</b> Tasks are <b>numbered in their minimum order</b>: a
task cannot start until the ones listed under "Cannot start until" are done. Each task first shows
<b>Justo's original request</b>, in quotes (translated from Spanish), and then an expanded
<b>interpretation</b>. The <b>mandatory</b> tasks already have an owner; the rest are <b>free</b>: sign up in
the group. Tags: <b>[V]</b> verified fact (datasheet, official documentation or measured), <b>[H]</b> hypothesis
to check, <b>[R]</b> recommendation. If something is unclear or a value is missing, <b>ask Justo</b>: do not
make up measurements.</div>

<div class="legend">Meanwhile, Justo finishes today (7-Dec) the locomotion framework adapted to Calleja
and working in simulation (crawl through <code>/cmd_vel</code>).</div>

<h2>1. Task order and dependencies</h2>
<img class="fig" src="figs/deps.svg">
<div class="legend">Solid arrow: cannot start (or be tested on the robot) without the source task. Dashed: needed to assemble the real robot.</div>
<table><tr><th>#</th><th>Task</th><th>Level</th><th>Priority</th><th>Owner</th>
<th style="width:30%">Cannot start until</th></tr>{rows}</table>
<div class="warn"><b>Level 0 (tasks 1-4): start today, in parallel.</b> Task 1 (purchase) is the most urgent: without
parts there is no real robot. Task 2 blocks the simulated sensors (7): Rosi must close the position of the
camera and the HC-SR04 <b>first</b>. Task 4 blocks 5 and 6. <b>The orchestrator (8) goes last.</b></div>

<div class="pb"></div>
<h2>2. Proposed schedule</h2>
<img class="fig" src="figs/gantt.svg">
<div class="legend">Tentative: each owner adjusts their dates and tells the group, without skipping the
dependency order. Weekends in grey.</div>

<h2>3. ROS 2 architecture for the autonomous test (proposal)</h2>
<img class="fig" src="figs/arch.svg">
<p>Interface contract between tasks (numbers = tasks). Whatever is marked <b>to agree</b> is settled by the
owners of tasks 5, 6, 7 and 8 among themselves <b>before programming</b>, and written in their package
README:</p>
<table><tr><th>Topic / action</th><th>Type</th><th>Published by</th><th>Read by</th><th>Status</th></tr>{ifaces}</table>
<div class="legend">Repo conventions: SI units (m, rad, s); REP-103 (x forward, y left, z up; positive angles
to the left); frames relative to <code>base_link</code>; same topic names in simulation and on the real
robot.</div>

<h3>Rules for everyone (summary of <code>CONTRIBUTING.md</code>)</h3>
<ul>
<li>One branch per task (<code>feat/…</code>, <code>hw/…</code>, <code>docs/…</code>) and a Pull Request to
<code>main</code> reviewed by another member. Nobody pushes straight to <code>main</code>.</li>
<li>Commits with <b>your own</b> GitHub account; no AI attribution (CI rejects it).</li>
<li>ROS 2 nodes in <b>C++</b>; every package with its README (what it does, how to launch it, topics and parameters).</li>
<li>Log what you do in <code>docs/contribuciones.md</code> and the trials in <code>docs/</code>.</li>
<li>Do not make up physical data: if something is not measured, mark it as <i>estimated</i> and ask Justo.</li>
</ul>
{tasks}
<div class="pb"></div>
<h2>Other unassigned tasks (suggested, not part of Justo's list)</h2>
<p>They come from the assignment and from <code>CLAUDE.md</code>. <b>Confirm with Justo</b> before starting them.</p>
<table><tr><th style="width:28%">Task</th><th>Description</th></tr>{extra}</table>

<h2>Sources consulted (7-Dec-2026)</h2>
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
    page = os.path.join(tmp, 'tasks.html')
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
