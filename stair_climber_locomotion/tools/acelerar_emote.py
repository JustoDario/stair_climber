#!/usr/bin/env python3
"""Write a faster copy of an emote: same foot positions, times divided by a factor.

Usage: acelerar_emote.py <stair_climber_emotes.yaml> <source emote> <new emote> <factor>
  e.g. acelerar_emote.py stair_climber_locomotion/config/stair_climber_emotes.yaml climb_178_real \
         climb_178_real_rapido 1.5

The source emote is not touched (climb_178_real is a protected calibration). The new emote goes in its own block,
marked "# [acelerar_emote] <new emote>", appended at the end of the file or replacing an older block with the same
marker. The climb tuner only rewrites its own "# [climb_tuner]" block, so it never deletes this one.
The KT still slows down any step faster than 90 % of the servo speed: the real duration can be longer than
duration / factor.
"""
import sys

import yaml


def main():
    if len(sys.argv) != 5:
        sys.exit(__doc__)
    path, src, dst, factor = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4])
    if not 1.0 <= factor <= 3.0:
        sys.exit('factor entre 1 y 3')
    text = open(path).read()
    emotes = yaml.load(text, Loader=getattr(yaml, 'CSafeLoader', yaml.SafeLoader))['emotes']
    if src not in emotes:
        sys.exit(f'no existe el emote {src}')
    if dst in emotes and f'  # [acelerar_emote] {dst}' not in text:
        sys.exit(f'{dst} ya existe y no lo ha escrito este script: no se toca')
    pts = emotes[src]['points']
    if any('positions_mm' not in p for p in pts):
        sys.exit('solo emotes con positions_mm')
    times = [round(p['time_s'] / factor, 3) for p in pts]
    if any(b <= a for a, b in zip(times, times[1:])) or times[0] <= 0:
        sys.exit('los tiempos no quedan crecientes')

    block = [f'  # [acelerar_emote] {dst}',
             f'  # {src} con los tiempos divididos entre {factor:g} (tools/acelerar_emote.py): mismas posiciones,',
             f'  # {pts[-1]["time_s"]:.2f} s -> {times[-1]:.2f} s. Sin calibrar aparte: probarlo con el robot antes de usarlo.',
             f'  {dst}:', '    points:']
    for t, p in zip(times, pts):
        block += [f'    - time_s: {t:.3f}',
                  '      positions_mm: [' + ', '.join(f'{v:.1f}' for v in p['positions_mm']) + ']']

    lines = text.rstrip('\n').split('\n')
    marker = block[0]
    if marker in lines:  # replace the old block: marker, comments, name and the lines indented 4+ spaces
        b = lines.index(marker)
        e = b + 1
        while e < len(lines) and lines[e].startswith('  # '):
            e += 1
        if e < len(lines) and lines[e] == f'  {dst}:':
            e += 1
        while e < len(lines) and (lines[e].startswith('    ') or not lines[e].strip()):
            e += 1
        lines[b:e] = block + ([''] if e < len(lines) else [])
    else:
        lines += [''] + block
    new_text = '\n'.join(lines) + '\n'
    check = yaml.load(new_text, Loader=getattr(yaml, 'CSafeLoader', yaml.SafeLoader))['emotes']
    assert check[src] == emotes[src], 'el emote de origen ha cambiado'
    assert len(check[dst]['points']) == len(pts)
    open(path, 'w').write(new_text)
    print(f'{dst}: {len(pts)} puntos, {pts[-1]["time_s"]:.2f} s -> {times[-1]:.2f} s en {path}')


if __name__ == '__main__':
    main()
