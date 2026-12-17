#!/usr/bin/env python3
"""Evaluador del torneo de controllers de Calleja (TORNEO.md). El mismo para todos: no se cambia en las ramas del
torneo.

    ros2 run stair_climber_controllers evaluar.py <persona>/<controller> <subida|autonomia>
        [--bateria rapida|oficial] [--escenario NOMBRE ...] [--repeticiones N] [--salida DIR] [--dominio N] [--gui]
        [--velocidad RTF] [--paralelo N]

Para cada intento: lanza Gazebo sin GUI (locomotion:=false) con su propio ROS_DOMAIN_ID y GZ_PARTITION, lanza el
controller, espera a /stair_climber/start, lo llama y mide con la verdad de Gazebo (pose del robot, de las tibias y
del tubo, en tiempo de simulación) hasta acabar, caerse o agotar el límite. Escribe un JSON con todos los intentos,
las métricas y la puntuación. --velocidad 0 deja a Gazebo ir todo lo rápido que pueda (≈ 1.9x en un PC de 16
núcleos, con los mismos resultados que a tiempo real) y --paralelo N corre N intentos a la vez, cada uno con su
dominio y partición. Nunca por debajo del tiempo real: los watchdogs de lsrc cuentan en tiempo de pared y la
subida falla con el PC saturado. Mira el RTF de cada intento.
"""
import argparse
import datetime
import json
import math
import os
import platform
import random
import re
import signal
import subprocess
import sys
import tempfile
import threading
import time

import yaml

# El dominio de ROS se fija antes de importar rclpy (lo lee al crear el contexto).
DOMAIN = None
if __name__ == '__main__':
    for i, a in enumerate(sys.argv):
        if a == '--dominio' and i + 1 < len(sys.argv):
            DOMAIN = int(sys.argv[i + 1])
    DOMAIN = DOMAIN or random.randint(150, 230)
    os.environ['ROS_DOMAIN_ID'] = str(DOMAIN)
    os.environ['ROS_AUTOMATIC_DISCOVERY_RANGE'] = 'LOCALHOST'
    for var in ('ROS_LOCALHOST_ONLY', 'ROS_STATIC_PEERS'):
        os.environ.pop(var, None)
    os.environ['GZ_PARTITION'] = f'torneo_{os.getpid()}'
    os.environ['GZ_IP'] = '127.0.0.1'

import rclpy  # noqa: E402
from ament_index_python.packages import get_package_share_directory  # noqa: E402
from controller_manager_msgs.srv import ListControllers  # noqa: E402
from std_srvs.srv import Trigger  # noqa: E402

PKG = 'stair_climber_controllers'
# Punta de cada pie en el frame de su tibia (m): el vértice del calcetín (foot.dae) más lejano del eje de la rodilla,
# con el origen de su visual en el URDF. Comprobado en Gazebo: en reposo los pies quedan a z = 3.6 mm (2026-12-17).
# Si cambia la malla del pie o de la tibia, hay que recalcularla (el evaluador avisa si en reposo no cuadra).
FOOT_TIP = {'left': (0.0807, -0.1318, -0.0087), 'right': (0.0804, 0.1318, -0.0092)}
HOLD_S = 3.0  # un peldaño cuenta si la condición se mantiene 3 s seguidos


# ---------------------------------------------------------------- geometría
def quat_to_matrix(q):
    x, y, z, w = (q.get(k, 0.0) for k in 'xyzw')
    return ((1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)),
            (2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)),
            (2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)))


def rpy(q):
    x, y, z, w = (q.get(k, 0.0) for k in 'xyzw')
    roll = math.atan2(2 * (w * x + y * z), 1 - 2 * (x * x + y * y))
    pitch = math.asin(max(-1.0, min(1.0, 2 * (w * y - z * x))))
    yaw = math.atan2(2 * (w * z + x * y), 1 - 2 * (y * y + z * z))
    return roll, pitch, yaw


def apply(R, v, t=(0.0, 0.0, 0.0)):
    return tuple(sum(R[i][j] * v[j] for j in range(3)) + t[i] for i in range(3))


def vec(p):
    return tuple(p.get(k, 0.0) for k in 'xyz')


def step_points(dt):
    """Puntos de un peldaño según su tiempo (TORNEO.md, sección 5)."""
    return 1.0 if dt <= 60.0 else max(0.25, 1.0 - (dt - 60.0) / 120.0)


# ---------------------------------------------------------------- procesos
def start(cmd, log_path):
    log = open(log_path, 'w')
    return subprocess.Popen(cmd, stdout=log, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL,
                            start_new_session=True)


def stop(proc, wait_s=10.0):
    """Para un grupo de procesos (lo lanzado con start): SIGINT, luego SIGTERM y SIGKILL."""
    if proc is None or (proc.poll() is not None and not group_alive(proc.pid)):
        return
    for sig, t in ((signal.SIGINT, wait_s), (signal.SIGTERM, 5.0), (signal.SIGKILL, 2.0)):
        try:
            os.killpg(proc.pid, sig)
        except ProcessLookupError:
            return
        end = time.time() + t
        while time.time() < end:
            if not group_alive(proc.pid):
                return
            time.sleep(0.2)


def group_pids(pgid):
    pids = []
    for d in os.listdir('/proc'):
        if d.isdigit():
            try:
                with open(f'/proc/{d}/stat') as f:
                    fields = f.read().rsplit(')', 1)[1].split()
                if int(fields[2]) == pgid:
                    pids.append(int(d))
            except (OSError, IndexError, ValueError):
                pass
    return pids


def group_alive(pgid):
    return bool(group_pids(pgid))


def group_cpu_s(pgid):
    """Tiempo de CPU (s) de los procesos vivos del grupo."""
    tick = os.sysconf('SC_CLK_TCK')
    total = 0
    for pid in group_pids(pgid):
        try:
            with open(f'/proc/{pid}/stat') as f:
                fields = f.read().rsplit(')', 1)[1].split()
            total += int(fields[11]) + int(fields[12])
        except (OSError, IndexError, ValueError):
            pass
    return total / tick


# ---------------------------------------------------------------- verdad de Gazebo
class GroundTruth:
    """Lee /world/stairs/pose/info con el CLI de gz (JSON, un mensaje por línea) y guarda el último estado."""

    def __init__(self):
        self.lock = threading.Lock()
        self.state = None
        self.proc = subprocess.Popen(['gz', 'topic', '-e', '-t', '/world/stairs/pose/info', '--json-output'],
                                     stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, stdin=subprocess.DEVNULL,
                                     start_new_session=True, text=True, bufsize=1)
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        for line in self.proc.stdout:
            line = line.strip()
            if not line.startswith('{'):
                continue
            try:
                msg = json.loads(line)
            except ValueError:
                continue
            s = self._parse(msg)
            if s:
                with self.lock:
                    self.state = s

    @staticmethod
    def _parse(msg):
        stamp = msg.get('header', {}).get('stamp', {})
        t = float(stamp.get('sec', 0)) + float(stamp.get('nsec', 0)) * 1e-9
        poses = {p.get('name'): p for p in msg.get('pose', [])}
        robot = poses.get('stair_climber')
        if robot is None:
            return None
        Rm = quat_to_matrix(robot.get('orientation', {}))
        tm = vec(robot.get('position', {}))
        feet = []
        for side in ('left', 'right'):
            tib = poses.get(f'{side}_tibia_link')
            if tib is None:
                return None
            local = apply(quat_to_matrix(tib.get('orientation', {})), FOOT_TIP[side], vec(tib.get('position', {})))
            feet.append(apply(Rm, local, tm))
        roll, pitch, yaw = rpy(robot.get('orientation', {}))
        s = {'t': t, 'x': tm[0], 'y': tm[1], 'z': tm[2], 'roll': roll, 'pitch': pitch, 'yaw': yaw,
             'feet_z': [f[2] for f in feet]}
        obs = poses.get('obstacle')
        if obs is not None:
            orol, opit, _ = rpy(obs.get('orientation', {}))
            s['obstacle'] = vec(obs.get('position', {}))
            s['obstacle_tilt'] = max(abs(orol), abs(opit))
        return s

    def get(self):
        with self.lock:
            return dict(self.state) if self.state else None

    def close(self):
        stop(self.proc, 2.0)


# ---------------------------------------------------------------- un intento
class Attempt:
    def __init__(self, node, cfg, category, scenario_name, controller, work_dir, gui, speed=1.0):
        self.node = node
        self.geo = cfg['geometria']
        self.cat = cfg['categorias'][category]
        self.category = category
        self.name = scenario_name
        self.sc = dict(self.cat['escenarios'][scenario_name])
        self.controller = controller
        self.dir = work_dir
        self.gui = gui
        self.speed = speed
        self.result = {'escenario': scenario_name, 'valido': False}

    # -- preparación
    def world_file(self):
        mu = self.sc.get('mu')
        if mu is None and self.speed == 1.0:
            return 'stairs'
        src = os.path.join(get_package_share_directory('stair_climber_bringup'), 'worlds', 'stairs.sdf')
        with open(src) as f:
            sdf = f.read()
        if mu is not None:
            surface = (f'<surface><friction><ode><mu>{mu}</mu><mu2>{mu}</mu2></ode></friction></surface>'
                       '</collision>')
            sdf = sdf.replace('</collision>', surface)
        sdf = re.sub(r'<real_time_factor>[^<]*</real_time_factor>', f'<real_time_factor>{self.speed}</real_time_factor>',
                     sdf)
        path = os.path.join(self.dir, f'stairs_mu{mu}_rtf{self.speed}.sdf')
        with open(path, 'w') as f:
            f.write(sdf)
        return path

    def sim_cmd(self):
        sc = self.sc
        args = [f'gui:={"true" if self.gui else "false"}', 'locomotion:=false', f'x:={sc["x"]}',
                f'y:={sc.get("y", 0.0)}', f'yaw:={math.radians(sc.get("yaw_deg", 0.0)):.6f}',
                f'world:={self.world_file()}']
        for k in ('servo_effort', 'front_ballast_kg'):
            if k in sc:
                args.append(f'{k}:={sc[k]}')
        if self.category == 'autonomia':
            args += ['manager:=false', 'obstacle_static:=false', f'obstacle_y:={sc.get("obstacle_y", 0.0)}']
        return ['ros2', 'launch', 'stair_climber_bringup', self.cat['launch']] + args

    def controller_launch(self):
        share = get_package_share_directory(PKG)
        path = os.path.join(share, self.controller, 'launch', self.controller.replace('/', '_') + '.launch.py')
        if not os.path.exists(path):
            raise SystemExit(f'No encuentro {path}: compila el controller (colcon build --packages-select {PKG} '
                             f'--cmake-args -DCONTROLLERS={self.controller})')
        return path

    # -- esperas
    def wait(self, cond, timeout, what):
        end = time.time() + timeout
        while time.time() < end:
            if cond():
                return True
            rclpy.spin_once(self.node, timeout_sec=0.5)
        self.result['motivo_invalido'] = f'{what} no llega en {timeout:.0f} s'
        return False

    def controllers_active(self, client):
        if not client.service_is_ready():
            return False
        fut = client.call_async(ListControllers.Request())
        rclpy.spin_until_future_complete(self.node, fut, timeout_sec=5.0)
        if not fut.done() or fut.result() is None:
            return False
        active = {c.name for c in fut.result().controller if c.state == 'active'}
        return 'joint_state_broadcaster' in active and any(re.match(r'legs_\w*controller', n) for n in active)

    def sim_sleep(self, gt, seconds):
        s = gt.get()
        t0 = s['t'] if s else 0.0
        self.wait(lambda: (gt.get() or {'t': t0})['t'] - t0 >= seconds, seconds * 10 + 10, 'tiempo de simulación')

    # -- intento
    def run(self):
        sim = ctrl = gt = None
        try:
            sim = start(self.sim_cmd(), os.path.join(self.dir, 'sim.log'))
            gt = GroundTruth()
            cm = self.node.create_client(ListControllers, '/controller_manager/list_controllers')
            if not self.wait(lambda: self.controllers_active(cm), 180, 'controladores activos'):
                return self.result
            if not self.wait(lambda: gt.get() is not None, 30, 'pose de Gazebo'):
                return self.result
            ctrl = start(['ros2', 'launch', self.controller_launch(), 'use_sim_time:=true'],
                         os.path.join(self.dir, 'controller.log'))
            start_cli = self.node.create_client(Trigger, '/stair_climber/start')
            if not self.wait(start_cli.service_is_ready, 120, 'el servicio /stair_climber/start'):
                return self.result
            self.sim_sleep(gt, 3.0)
            res = self.measure(gt, start_cli, ctrl)
            stop(ctrl)
            if 'Step timed out' in open(os.path.join(self.dir, 'controller.log'), errors='replace').read():
                # El watchdog del KT (lsrc) cuenta en tiempo de pared: con la simulación por debajo del tiempo real
                # corta los pasos largos (un emote es un solo paso). El fallo sería del PC, no del controller.
                res['valido'] = False
                res['motivo_invalido'] = ('el KT cortó un paso por tiempo (simulación más lenta que el tiempo real: '
                                          'baja --paralelo o cierra programas)')
            return res
        finally:
            stop(ctrl)
            if gt:
                gt.close()
            stop(sim)

    def measure(self, gt, start_cli, ctrl):
        geo = self.geo
        rest = []
        s = gt.get()
        t_end_rest = s['t'] + 1.0
        while s['t'] < t_end_rest:
            rest.append(s)
            rclpy.spin_once(self.node, timeout_sec=0.05)
            s = gt.get()
        z0 = sum(r['z'] for r in rest) / len(rest)
        feet0 = sum(sum(r['feet_z']) / 2 for r in rest) / len(rest)
        obs0 = rest[-1].get('obstacle')
        warn = []
        if not -0.010 <= feet0 <= 0.020:
            warn.append(f'en reposo los pies están a z = {feet0 * 1000:.1f} mm: revisa FOOT_TIP (¿cambió el modelo?)')

        fut = start_cli.call_async(Trigger.Request())
        rclpy.spin_until_future_complete(self.node, fut, timeout_sec=10.0)
        ok = fut.done() and fut.result() is not None and fut.result().success
        t0 = gt.get()['t']
        if not ok:
            msg = fut.result().message if fut.done() and fut.result() else 'sin respuesta'
            self.result['motivo_invalido'] = f'/stair_climber/start no acepta: {msg}'
            return self.result

        n = geo['peldanos']
        heights = geo['alturas']
        risers = [geo['contrahuella_x0'] + k * geo['huella'] for k in range(n)]
        steps, since, fall = [], None, None
        t_riser = None
        contact = False
        max_roll = max_pitch = 0.0
        wall0, sim0, cpu0 = time.time(), t0, group_cpu_s(ctrl.pid)
        last = gt.get()
        last_wall = time.time()
        limit = self.cat['limite_s']
        while True:
            rclpy.spin_once(self.node, timeout_sec=0.1)
            s = gt.get()
            if s['t'] == last['t']:
                if time.time() - last_wall > 30:
                    self.result['motivo_invalido'] = 'Gazebo dejó de avanzar'
                    return self.result
                continue
            last_wall = time.time()
            last = s
            t = s['t'] - t0
            roll, pitch = abs(math.degrees(s['roll'])), abs(math.degrees(s['pitch']))
            max_roll, max_pitch = max(max_roll, roll), max(max_pitch, pitch)
            k = len(steps)
            # contacto con el tubo
            if obs0 and 'obstacle' in s:
                moved = math.hypot(s['obstacle'][0] - obs0[0], s['obstacle'][1] - obs0[1])
                if moved > 0.01 or math.degrees(s['obstacle_tilt']) > 3.0:
                    contact = True
            # contrahuella alcanzada (autonomía)
            front = s['x'] + geo['frente_robot'] * math.cos(s['yaw'])
            if t_riser is None and k == 0 and front >= risers[0] - 0.03 and abs(s['y']) <= 0.8 \
                    and abs(math.degrees(s['yaw'])) <= 20:
                t_riser = t
            # caída
            if roll > 60 or pitch > 75:
                fall = f'vuelco (roll {roll:.0f}°, pitch {pitch:.0f}°)'
            elif k > 0 and s['z'] < z0 + heights[k - 1] - 0.08:
                fall = f'se cae del peldaño {k}'
            elif abs(s['y']) > 0.9:
                fall = 'se sale por el lateral'
            if fall:
                break
            # peldaño k+1
            if k < n:
                cond = (s['z'] >= z0 + heights[k] - 0.015 and s['x'] >= risers[k] + 0.04
                        and min(s['feet_z']) >= heights[k] - 0.010 and roll <= 30)
                if cond:
                    since = t if since is None else since
                    if t - since >= HOLD_S:
                        steps.append(since)
                        since = None
                else:
                    since = None
            if len(steps) == n or t >= limit:
                break
            if ctrl.poll() is not None and not group_alive(ctrl.pid):
                warn.append('el launch del controller terminó antes de acabar')
                break
        wall = time.time() - wall0
        sim_elapsed = last['t'] - sim0
        cpu = group_cpu_s(ctrl.pid) - cpu0

        # puntuación
        prev = 0.0
        dts = []
        for i, ts in enumerate(steps):
            if i == 0 and self.category == 'autonomia':
                prev = t_riser if t_riser is not None else ts
            dts.append(ts - prev)
            prev = ts
        pts = [step_points(dt) for dt in dts]
        final_yaw = abs(math.degrees(last['yaw']))
        penalties = {'caida': -1.0 if fall else 0.0,
                     'roll_20': -0.25 if max_roll > 20 else 0.0,
                     'yaw_final_25': -0.25 if final_yaw > 25 else 0.0}
        if self.category == 'subida':
            score, max_score = sum(pts), 3.0
        else:
            riser_pts = 0.0 if t_riser is None else (
                1.0 if t_riser <= 60 else max(0.25, 1.0 - (t_riser - 60) / 240))
            penalties['contacto_tubo'] = -1.0 if contact else 0.0
            score, max_score = riser_pts + 0.5 * sum(pts), 2.5
            self.result['contrahuella_s'] = None if t_riser is None else round(t_riser, 1)
            self.result['puntos_contrahuella'] = round(riser_pts, 3)
            self.result['contacto_tubo'] = contact
        score += sum(penalties.values())
        rtf = sim_elapsed / wall if wall > 0 else 0.0
        self.result.update({
            'valido': rtf >= 0.5,
            'peldanos': len(steps),
            'tiempo_peldanos_s': [round(d, 1) for d in dts],
            'puntos_peldanos': [round(p, 3) for p in pts],
            'caida': fall,
            'penalizaciones': {k: v for k, v in penalties.items() if v},
            'puntuacion': round(score, 3),
            'puntuacion_max': max_score,
            'max_roll_deg': round(max_roll, 1),
            'max_pitch_deg': round(max_pitch, 1),
            'yaw_final_deg': round(math.degrees(last['yaw']), 1),
            'y_final_m': round(last['y'], 3),
            'duracion_sim_s': round(sim_elapsed, 1),
            'rtf': round(rtf, 2),
            'cpu_controller_pct': round(100 * cpu / wall, 1) if wall > 0 else None,
            'avisos': warn,
        })
        if rtf < 0.5:
            self.result['motivo_invalido'] = f'RTF {rtf:.2f} < 0.5 (ordenador ocupado)'
        return self.result


# ---------------------------------------------------------------- repo
def repo_info():
    """Commit, cambios sin commit y hash del modelo (stair_climber_description) del repo de donde sale el paquete."""
    share = get_package_share_directory(PKG)
    d = os.path.dirname(os.path.realpath(os.path.join(share, 'torneo', 'escenarios.yaml')))

    def git(*a):
        r = subprocess.run(['git', '-C', d] + list(a), capture_output=True, text=True)
        return r.stdout.strip() if r.returncode == 0 else None
    top = git('rev-parse', '--show-toplevel')
    if not top:
        return {'commit': 'desconocido (instalado sin --symlink-install o fuera de git)'}
    return {'commit': git('rev-parse', '--short', 'HEAD'), 'rama': git('rev-parse', '--abbrev-ref', 'HEAD'),
            'cambios_sin_commit': bool(git('status', '--porcelain', '--untracked-files=no')),
            'modelo': git('rev-parse', '--short', 'HEAD:stair_climber_description'),
            'modelo_con_cambios': bool(git('status', '--porcelain', '--untracked-files=no', '--', os.path.join(top,
                                                                                    'stair_climber_description')))}


def summary(attempts):
    valid = [a for a in attempts if a.get('valido')]
    if not valid:
        return {'puntuacion': None, 'intentos_validos': 0, 'intentos_invalidos': len(attempts)}
    mx = valid[0]['puntuacion_max']
    times = [t for a in valid for t in a['tiempo_peldanos_s']]
    return {
        'puntuacion': round(100 * sum(a['puntuacion'] for a in valid) / len(valid) / mx, 1),
        'fiabilidad_pct': round(100 * sum(1 for a in valid if a['peldanos'] >= 1 and not a['caida']) / len(valid)),
        'peldanos_medios': round(sum(a['peldanos'] for a in valid) / len(valid), 2),
        'tiempo_medio_peldano_s': round(sum(times) / len(times), 1) if times else None,
        'caidas': sum(1 for a in valid if a['caida']),
        'intentos_validos': len(valid),
        'intentos_invalidos': len(attempts) - len(valid),
    }


def print_result(res):
    if res.get('valido'):
        print(f'    {res["escenario"]} ({res["repeticion"]}): peldaños {res["peldanos"]} {res["tiempo_peldanos_s"]} s, '
              f'puntos {res["puntuacion"]}/{res["puntuacion_max"]}, RTF {res["rtf"]}'
              + (f', CAÍDA: {res["caida"]}' if res['caida'] else '')
              + (f', avisos: {res["avisos"]}' if res['avisos'] else ''), flush=True)
    else:
        print(f'    {res["escenario"]} ({res["repeticion"]}): INVÁLIDO: {res.get("motivo_invalido")}', flush=True)


def run_serial(a, cfg, jobs, work):
    rclpy.init()
    node = rclpy.create_node('torneo_evaluador')
    attempts = []
    try:
        for r, s in jobs:
            for retry in range(2):  # un intento inválido se repite una vez
                d = os.path.join(work, f'{s}_{r + 1}' + ('_b' if retry else ''))
                os.makedirs(d)
                print(f'[{time.strftime("%H:%M:%S")}] {s} ({r + 1})...', flush=True)
                res = Attempt(node, cfg, a.categoria, s, a.controller, d, a.gui, a.velocidad).run()
                res['repeticion'] = r + 1
                res['logs'] = d
                attempts.append(res)
                print_result(res)
                if res.get('valido'):
                    break
    except KeyboardInterrupt:
        print('Interrumpido: guardo lo que hay', flush=True)
    finally:
        node.destroy_node()
        rclpy.shutdown()
    return attempts


def run_parallel(a, jobs, work):
    """Cada intento es este mismo script con --escenario/--repeticiones 1 y su propio dominio (y partición, por pid)."""
    domains = random.sample([d for d in range(150, 231) if d != DOMAIN], len(jobs))
    pending, running, attempts = list(enumerate(jobs)), {}, []
    try:
        while pending or running:
            while pending and len(running) < a.paralelo:
                i, (r, s) = pending.pop(0)
                d = os.path.join(work, f'{s}_{r + 1}')
                os.makedirs(d)
                cmd = [sys.executable, os.path.abspath(__file__), a.controller, a.categoria, '--escenario', s,
                       '--repeticiones', '1', '--salida', d, '--dominio', str(domains[i]),
                       '--velocidad', str(a.velocidad), '--trabajo', d]
                print(f'[{time.strftime("%H:%M:%S")}] {s} ({r + 1}) en el dominio {domains[i]}...', flush=True)
                running[i] = (start(cmd, os.path.join(d, 'evaluador.log')), r, s, d)
            time.sleep(2.0)
            for i, (proc, r, s, d) in list(running.items()):
                if proc.poll() is None:
                    continue
                del running[i]
                files = [f for f in os.listdir(d) if f.endswith('.json')]
                if not files:
                    attempts.append({'escenario': s, 'repeticion': r + 1, 'valido': False, 'logs': d,
                                     'motivo_invalido': f'el evaluador del intento acabó sin resultado ({d})'})
                    print_result(attempts[-1])
                    continue
                with open(os.path.join(d, files[0])) as f:
                    for res in json.load(f)['intentos']:
                        res['repeticion'] = r + 1
                        attempts.append(res)
                        print_result(res)
    except KeyboardInterrupt:
        print('Interrumpido: paro los intentos en marcha y guardo lo que hay', flush=True)
        for proc, *_ in running.values():
            try:
                os.kill(proc.pid, signal.SIGINT)  # cada hijo para su simulación y su controller
            except ProcessLookupError:
                pass
        for proc, *_ in running.values():
            try:
                proc.wait(timeout=60)
            except subprocess.TimeoutExpired:
                stop(proc)
    order = {s: k for k, (_, s) in enumerate(jobs)}
    attempts.sort(key=lambda x: (x['repeticion'], order.get(x['escenario'], 0)))
    return attempts


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('controller', help='<persona>/<controller>, p. ej. referencia/climb_178')
    ap.add_argument('categoria', choices=['subida', 'autonomia'])
    ap.add_argument('--bateria', default='rapida', choices=['rapida', 'oficial'])
    ap.add_argument('--escenario', nargs='+', help='solo estos escenarios (para depurar; no vale para entregar)')
    ap.add_argument('--repeticiones', type=int, help='cambia las de la batería (para depurar)')
    ap.add_argument('--salida', default='.', help='carpeta del JSON de resultados')
    ap.add_argument('--dominio', type=int, help='ROS_DOMAIN_ID (por defecto, uno al azar entre 150 y 230)')
    ap.add_argument('--gui', action='store_true', help='abre la GUI de Gazebo (para depurar; más lento)')
    ap.add_argument('--velocidad', type=float, default=1.0,
                    help='real_time_factor de Gazebo: 1 = tiempo real, 0 = lo más rápido que pueda el PC')
    ap.add_argument('--trabajo', help=argparse.SUPPRESS)  # carpeta de logs (la usa --paralelo con cada intento)
    ap.add_argument('--paralelo', type=int, default=1,
                    help='intentos a la vez, cada uno con su dominio y partición (deja ≥ 2 núcleos libres por intento)')
    a = ap.parse_args()

    share = get_package_share_directory(PKG)
    with open(os.path.join(share, 'torneo', 'escenarios.yaml')) as f:
        cfg = yaml.safe_load(f)
    bat = cfg['baterias'][a.bateria]
    scenarios = a.escenario or bat[a.categoria]
    for s in scenarios:
        if s not in cfg['categorias'][a.categoria]['escenarios']:
            raise SystemExit(f"escenario '{s}' no existe en la categoría {a.categoria}")
    reps = a.repeticiones or bat['repeticiones']
    oficial = not a.escenario and not a.repeticiones and not a.gui

    stamp = datetime.datetime.now().strftime('%Y%m%d_%H%M%S')
    work = a.trabajo or tempfile.mkdtemp(prefix=f'torneo_{a.controller.replace("/", "_")}_{stamp}_')
    print(f'Torneo: {a.controller}, {a.categoria}, batería {a.bateria} ({len(scenarios)} escenarios x {reps}). '
          f'ROS_DOMAIN_ID={DOMAIN}, logs en {work}', flush=True)

    jobs = [(r, s) for r in range(reps) for s in scenarios]
    if a.paralelo > 1:
        attempts = run_parallel(a, jobs, work)
    else:
        attempts = run_serial(a, cfg, jobs, work)

    out = {
        'controller': a.controller, 'categoria': a.categoria, 'bateria': a.bateria,
        'valida_para_entregar': oficial and a.bateria == 'oficial',
        'fecha': datetime.datetime.now().isoformat(timespec='seconds'),
        'maquina': {'host': platform.node(), 'cpu': platform.processor() or platform.machine(),
                    'nucleos': os.cpu_count()},
        'repo': repo_info(), 'velocidad': a.velocidad, 'paralelo': a.paralelo, 'escenarios': scenarios, 'repeticiones': reps,
        'resumen': summary(attempts), 'intentos': attempts,
    }
    os.makedirs(a.salida, exist_ok=True)
    path = os.path.join(a.salida, f'{a.controller.replace("/", "_")}_{a.categoria}_{a.bateria}_{stamp}.json')
    with open(path, 'w') as f:
        json.dump(out, f, indent=2, ensure_ascii=False)
    r = out['resumen']
    print(f'\nPUNTUACIÓN {a.categoria}: {r["puntuacion"]} / 100   fiabilidad {r.get("fiabilidad_pct")} %   '
          f'peldaños medios {r.get("peldanos_medios")}   tiempo medio por peldaño {r.get("tiempo_medio_peldano_s")} s'
          f'   ({r["intentos_validos"]} válidos, {r["intentos_invalidos"]} inválidos)\nResultados: {path}')


if __name__ == '__main__':
    main()
