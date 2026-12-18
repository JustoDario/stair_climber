#!/usr/bin/env python3
"""Genera config/emotes.yaml de erik/subida_rapida a partir del emote climb_178 del repo (herramienta, no es un nodo).

climb_178 (stair_climber_locomotion/config/stair_climber_emotes.yaml) tiene estas fases, en segundos del emote:
  aproximacion  0.00 -  32.00  16 ciclos de marcha de 2 s (empiezan y acaban con los pies en x = -10)
  elevacion    32.00 -  53.61  swing de cada pierna a x = +12, empuje hacia abajo con los pies en x = -50
  avance       53.61 -  59.81  pies a x = -90/-115: la cabeza entra en la huella (acaba con 1 s quieto)
  repaso       59.81 - 103.01  3 ciclos de re-paso (un pie cada vez) + empuje hasta x = -100
  piernas      103.01 - 113.01  cada pierna sube a la huella
  marcha       113.01 - 122.21  4 ciclos de marcha sobre la huella

Este script no inventa trayectorias: recorta esas fases y las re-temporiza (factor de tiempo por fase y otro para
las esperas, los tramos en que los pies no se mueven). Uso:

    python3 generar_emotes.py            # escribe ../config/emotes.yaml
"""
import os
import sys

import yaml

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..', '..'))
SOURCE = os.path.join(REPO, 'stair_climber_locomotion', 'config', 'stair_climber_emotes.yaml')
OUT = os.path.join(HERE, '..', 'config', 'emotes.yaml')

PHASES = {  # nombre: (inicio, fin) en climb_178
    'aproximacion': (0.0, 32.0),
    'elevacion': (32.0, 53.61),
    'avance': (53.61, 59.81),
    'repaso': (59.81, 103.01),
    'piernas': (103.01, 113.01),
    'marcha': (113.01, 122.21),
}
CYCLE_S = 2.0      # ciclo de marcha de la aproximación
REPASO_CYCLE = (59.81, 74.21, 88.61, 103.01)   # límites de los 3 ciclos de re-paso (cada uno acaba en x = -100)
MIN_DT = 0.04      # s entre puntos (el KT los separa más si algún servo iría más rápido de lo que puede)

# Variantes: lista de (fase, factor de movimiento, factor de esperas). 'alinea<k>' = los k primeros ciclos de la
# aproximación; 'repaso<k>' = los k primeros ciclos de re-paso (el último empuje siempre acaba en x = -100).
VARIANTS = {
    'erik_climb_x10': [('alinea3', 1.0, 1.0), ('elevacion', 1.0, 1.0), ('avance', 1.0, 1.0), ('repaso3', 1.0, 1.0),
                       ('piernas', 1.0, 1.0)],
    'erik_climb_x07': [('alinea3', 0.7, 0.5), ('elevacion', 0.7, 0.5), ('avance', 0.7, 0.5), ('repaso3', 0.7, 0.5),
                       ('piernas', 0.7, 0.5)],
    'erik_climb_x05': [('alinea3', 0.5, 0.3), ('elevacion', 0.5, 0.3), ('avance', 0.5, 0.3), ('repaso3', 0.5, 0.3),
                       ('piernas', 0.5, 0.3)],
    'erik_climb_a': [('alinea5', 0.6, 0.5), ('elevacion', 0.6, 0.3), ('avance', 0.6, 0.3), ('repaso3', 0.5, 0.2),
                     ('piernas', 0.5, 0.3)],
    'erik_climb_b': [('alinea5', 0.5, 0.5), ('elevacion', 0.5, 0.3), ('avance', 0.5, 0.3), ('repaso3', 0.4, 0.2),
                     ('piernas', 0.4, 0.3)],
}


def window(points, t0, t1):
    """Puntos con t0 < t <= t1, más el punto de partida (el último con t <= t0, o el standby si t0 = 0)."""
    return [p for p in points if t0 - 1e-6 < p['time_s'] <= t1 + 1e-6]


def phase_points(points, name):
    if name.startswith('alinea'):
        k = int(name[len('alinea'):])
        return [p for p in points if p['time_s'] <= k * CYCLE_S + 1e-6]
    if name.startswith('repaso'):
        k = int(name[len('repaso'):])
        return window(points, REPASO_CYCLE[0], REPASO_CYCLE[k])[1:] if k else []
    t0, t1 = PHASES[name]
    return window(points, t0, t1)[1:]


def build(points, recipe, standby):
    out = []
    prev_t_src = 0.0
    prev_pos = standby
    t = 0.0
    for name, k_move, k_hold in recipe:
        seg = phase_points(points, name)
        if not seg:
            continue
        # tiempo de origen del punto anterior al segmento (para el primer dt)
        first_t = seg[0]['time_s']
        src_prev = max([p['time_s'] for p in points if p['time_s'] < first_t - 1e-6], default=0.0)
        prev_t_src = src_prev
        for p in seg:
            dt = p['time_s'] - prev_t_src
            moving = any(abs(a - b) > 1e-6 for a, b in zip(p['positions_mm'], prev_pos))
            t += max(MIN_DT, dt * (k_move if moving else k_hold))
            out.append({'time_s': round(t, 3), 'positions_mm': list(p['positions_mm'])})
            prev_t_src = p['time_s']
            prev_pos = p['positions_mm']
    return out


def main():
    src = yaml.safe_load(open(SOURCE))['emotes']['climb_178']['points']
    standby = [2.5, 117.6, -45.4, 2.5, -118.1, -45.4]
    emotes = {}
    for name, recipe in VARIANTS.items():
        pts = build(src, recipe, standby)
        emotes[name] = {'points': pts}
        print(f'{name}: {len(pts)} puntos, {pts[-1]["time_s"]:.1f} s', file=sys.stderr)
    header = ('# Emotes de erik/subida_rapida. GENERADO por tools/generar_emotes.py a partir de climb_178\n'
              '# (stair_climber_locomotion/config/stair_climber_emotes.yaml): mismas trayectorias, otros tiempos.\n'
              '# No editar a mano: cambiar el script y regenerar.\n')
    with open(OUT, 'w') as f:
        f.write(header)
        yaml.safe_dump({'emotes': emotes}, f, default_flow_style=None, sort_keys=False, width=200)


if __name__ == '__main__':
    main()
