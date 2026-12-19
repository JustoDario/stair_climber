#!/usr/bin/env python3
"""Convert a rosbag of a teleoperation (calleja teleop + calleja emote) into a macro for calleja play.

Usage (with ROS 2 sourced):  bag_a_macro.py <bag folder> <macro name> [out.yaml]

- /cmd_vel: consecutive messages with the same (vx, wz) and less than --max-gap s between them make one segment,
  from the first to the last message (the FTG goes on 0.6 s after the last one, in the recording and in the replay).
  The time between segments becomes a 'pausa'.
- Emotes: from /rosout of the foot_trajectory_generator ("Playing emote 'X'" ... "Emote 'X': Emote finished").
  /cmd_vel received while an emote plays is dropped (the FTG ignores it too).
- Before the first command, nothing is recorded (as in calleja grabar).
"""
import argparse
import math
import os
import re
import sys

import rosbag2_py
from geometry_msgs.msg import Twist
from rcl_interfaces.msg import Log
from rclpy.serialization import deserialize_message
from sensor_msgs.msg import Range

TYPES = {'/cmd_vel': Twist, '/rosout': Log, '/front_distance': Range}
PLAY = re.compile(r"Playing emote '([^']+)'")
END = re.compile(r"Emote '([^']+)': (.*)")


def read(bag):
    r = rosbag2_py.SequentialReader()
    r.open(rosbag2_py.StorageOptions(uri=bag, storage_id=''), rosbag2_py.ConverterOptions('', ''))
    r.set_filter(rosbag2_py.StorageFilter(topics=list(TYPES)))
    cmds, emotes, sonar = [], [], []
    while r.has_next():
        topic, data, t = r.read_next()
        m = deserialize_message(data, TYPES[topic])
        ts = t / 1e9
        if topic == '/cmd_vel':
            cmds.append((ts, round(m.linear.x, 3), round(m.angular.z, 3)))
        elif topic == '/front_distance':
            sonar.append((ts, m.range))
        elif m.name.endswith('foot_trajectory_generator'):
            p, e = PLAY.search(m.msg), END.search(m.msg)
            if p:
                emotes.append({'name': p.group(1), 'start': ts, 'end': None, 'result': 'fallo'})
            elif e and emotes and emotes[-1]['end'] is None and emotes[-1]['name'] == e.group(1):
                emotes[-1]['end'] = ts
                emotes[-1]['result'] = 'ok' if 'finished' in e.group(2) else (
                    'cancelado' if 'cancel' in e.group(2).lower() else 'fallo')
    return cmds, emotes, sonar


def sonar_at(sonar, t):
    near = [r for ts, r in sonar if abs(ts - t) < 0.4]
    return sum(near) / len(near) if near else float('nan')


def kind(vx, wz):
    if vx == 0 and wz == 0:
        return 'pausa'
    if wz == 0:
        return 'avanzar' if vx > 0 else 'retroceder'
    if vx == 0:
        return 'girar_izq' if wz > 0 else 'girar_der'
    sys.exit(f'cmd_vel con avance y giro a la vez ({vx}, {wz}): la macro no tiene ese tipo de tramo')


def num(v, d):
    return '.nan' if math.isnan(v) else f'{v:.{d}f}'


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('bag')
    ap.add_argument('name')
    ap.add_argument('out', nargs='?')
    ap.add_argument('--max-gap', type=float, default=0.6, help='s entre mensajes iguales para seguir en el tramo')
    a = ap.parse_args()
    cmds, emotes, sonar = read(a.bag)
    for e in emotes:
        if e['end'] is None:
            sys.exit(f"el emote {e['name']} empieza a los {e['start']:.1f} s y no acaba en el bag")
    busy = lambda t: any(e['start'] <= t <= e['end'] for e in emotes)
    dropped = [c for c in cmds if busy(c[0])]
    cmds = [c for c in cmds if not busy(c[0])]

    events = []  # (start, end, dict)
    for ts, vx, wz in cmds:
        last = events[-1] if events and events[-1][2].get('v') else None
        if last and last[2]['v'] == (vx, wz) and ts - last[1] <= a.max_gap:
            events[-1] = (last[0], ts, last[2])
        else:
            events.append((ts, ts, {'v': (vx, wz)}))
    events += [(e['start'], e['end'], {'emote': e}) for e in emotes]
    events.sort(key=lambda e: e[0])
    if not events:
        sys.exit('el bag no tiene /cmd_vel ni emotes')

    lines, prev_end = [], None
    for start, end, ev in events:
        if prev_end is not None and start - prev_end > 0.05:
            lines.append(f'  - {{tipo: pausa, duracion_s: {start - prev_end:.2f}, vx: 0.000, wz: 0.000, '
                         f'sonar_ini: {num(sonar_at(sonar, prev_end), 3)}, sonar_fin: {num(sonar_at(sonar, start), 3)}}}')
        if 'emote' in ev:
            e = ev['emote']
            lines.append(f"  - {{tipo: emote, nombre: {e['name']}, duracion_s: {end - start:.2f}, resultado: {e['result']}}}")
        else:
            vx, wz = ev['v']
            lines.append(f'  - {{tipo: {kind(vx, wz)}, duracion_s: {max(end - start, 0.05):.2f}, vx: {vx:.3f}, '
                         f'wz: {wz:.3f}, sonar_ini: {num(sonar_at(sonar, start), 3)}, '
                         f'sonar_fin: {num(sonar_at(sonar, end), 3)}}}')
        prev_end = end

    out = a.out or f'{a.name}.yaml'
    if os.path.exists(out):
        sys.exit(f'{out} ya existe: no se sobrescribe')
    with open(out, 'w') as f:
        f.write(f"# Macro de Calleja sacada del rosbag {os.path.basename(os.path.normpath(a.bag))} con "
                "stair_climber_macro/tools/bag_a_macro.py.\n"
                f"# Se reproduce con 'calleja play {a.name}'. Se puede editar a mano. sonar_ini/sonar_fin (m): "
                "informativos.\n"
                f"nombre: {a.name}\ngrabada: 'rosbag {os.path.basename(os.path.normpath(a.bag))}'\ntramos:\n")
        f.write('\n'.join(lines) + '\n')
    print(f'{out}: {len(lines)} tramos, {len(emotes)} emote(s); {len(dropped)} /cmd_vel durante emotes descartados')


if __name__ == '__main__':
    main()
