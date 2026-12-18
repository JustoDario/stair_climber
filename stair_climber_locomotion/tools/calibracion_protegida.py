#!/usr/bin/env python3
"""Calibraciones del robot real protegidas: comprueba que no han cambiado sin querer.

    python3 stair_climber_locomotion/tools/calibracion_protegida.py              # comprobar (lo hace la CI)
    python3 stair_climber_locomotion/tools/calibracion_protegida.py --actualizar "<motivo>"   # tras recalibrar

Compara una huella (SHA-256 del contenido YAML ya leído: los comentarios, como la fecha de guardado, no cuentan) de
cada calibración con la guardada en stair_climber_locomotion/config/calibracion_protegida.yaml. Si alguna no
coincide, sale con 1. Recalibrar es legítimo: se guarda con el tuner, se prueba en el robot y se actualiza la huella
con --actualizar en el mismo commit, a propósito. Lo que evita es pisarlas sin darse cuenta (regenerar el YAML de
emotes, copiar la config de simulación, un agente que «arregla» un fichero...).
Para recuperar la versión buena: git checkout <tag calibracion-real-...> -- <fichero> (README de locomotion).
"""
import datetime
import hashlib
import json
import os
import sys

import yaml

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
SUMS = 'stair_climber_locomotion/config/calibracion_protegida.yaml'
EMOTES = 'stair_climber_locomotion/config/stair_climber_emotes.yaml'

# nombre -> (fichero, emote o None = el fichero entero)
ITEMS = {
    'receta_subida_real': ('stair_climber_locomotion/config/climb_178_real.yaml', None),
    'emote_climb_178_real': (EMOTES, 'climb_178_real'),
    'gait_real': ('stair_climber_locomotion/config/stair_climber_gait_real.yaml', None),
    'servos': ('stair_climber_description/config/servos.yaml', None),
    'rangos_servos': ('stair_climber_description/config/servo_ranges.yaml', None),
}


# El lector en C (libyaml) es ≈ 10 veces más rápido: el YAML de emotes tarda 30 s en la Pi con el de Python.
LOADER = getattr(yaml, 'CSafeLoader', yaml.SafeLoader)


def load(path):
    with open(os.path.join(ROOT, path)) as f:
        return yaml.load(f, Loader=LOADER)


def fingerprint(path, emote):
    data = load(path)
    if emote is not None:
        data = (data.get('emotes') or {}).get(emote)
        if data is None:
            raise KeyError(f'no existe el emote {emote} en {path}')
    text = json.dumps(data, sort_keys=True, separators=(',', ':'))
    return hashlib.sha256(text.encode()).hexdigest()


def main():
    update = len(sys.argv) > 1 and sys.argv[1] == '--actualizar'
    saved = load(SUMS) if os.path.exists(os.path.join(ROOT, SUMS)) else {}
    huellas = (saved or {}).get('huellas', {})
    if update:
        motivo = ' '.join(sys.argv[2:]).strip() or 'sin motivo'
        out = {'huellas': {}}
        for name, (path, emote) in ITEMS.items():
            out['huellas'][name] = {'fichero': path, 'emote': emote, 'sha256': fingerprint(path, emote)}
        out['actualizado'] = f'{datetime.date.today().isoformat()}: {motivo}'
        with open(os.path.join(ROOT, SUMS), 'w') as f:
            f.write('# Huellas de las calibraciones del robot real. NO editar a mano: lo escribe\n'
                    '# stair_climber_locomotion/tools/calibracion_protegida.py --actualizar "<motivo>" (README de locomotion).\n')
            yaml.safe_dump(out, f, sort_keys=False, allow_unicode=True)
        print(f'huellas actualizadas en {SUMS}')
        return 0
    bad = []
    for name, (path, emote) in ITEMS.items():
        want = huellas.get(name, {}).get('sha256')
        try:
            got = fingerprint(path, emote)
        except (OSError, KeyError) as e:
            bad.append(f'{name}: {e}')
            continue
        if got != want:
            bad.append(f'{name}: {path}{" (emote " + emote + ")" if emote else ""} ha cambiado')
    if bad:
        print('Calibraciones del robot real cambiadas:')
        for b in bad:
            print('  - ' + b)
        print('Si es una recalibración probada en el robot: '
              'calibracion_protegida.py --actualizar "<motivo>" y commit. Si no, deshazlo '
              '(git checkout <tag calibracion-real-...> -- <fichero>).')
        return 1
    print(f'calibraciones protegidas OK ({len(ITEMS)})')
    return 0


if __name__ == '__main__':
    sys.exit(main())
