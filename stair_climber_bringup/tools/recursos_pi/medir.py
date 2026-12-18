#!/usr/bin/env python3
"""Measure the resources of the Raspberry Pi while something runs (Python 3 standard library only).

Every PERIOD seconds it reads /proc and vcgencmd and writes one CSV row; at the end it prints a summary:
total CPU, RAM, swap, load, temperature, ARM clock, throttled flags and the CPU/RSS of the heaviest processes.

  python3 medir.py <label> <seconds> [period_s=2] [out_dir=.]

CPU % is per core (100 % = one full core; the Pi 3B has 4, so the total goes up to 400 %). Run it on the Pi, e.g. after `calleja start dry_run:=true`.
"""
import csv
import os
import subprocess
import sys
import time

HZ = os.sysconf('SC_CLK_TCK')
NCPU = os.cpu_count() or 4


def cpu_total():
    with open('/proc/stat') as f:
        v = [int(x) for x in f.readline().split()[1:]]
    idle = v[3] + v[4]
    return sum(v), idle


def procs():
    """pid -> (name, ticks, rss_kb). The name is the executable plus the ROS node, when there is one."""
    out = {}
    for pid in os.listdir('/proc'):
        if not pid.isdigit():
            continue
        try:
            with open(f'/proc/{pid}/stat') as f:
                s = f.read()
            comm = s[s.index('(') + 1:s.rindex(')')]
            rest = s[s.rindex(')') + 2:].split()
            ticks = int(rest[11]) + int(rest[12])
            rss = int(rest[21]) * os.sysconf('SC_PAGE_SIZE') // 1024
            with open(f'/proc/{pid}/cmdline', 'rb') as f:
                args = f.read().split(b'\0')
            name = comm
            for a in args:
                if a.startswith(b'__node:='):
                    name = f'{comm}:{a[8:].decode()}'
                    break
            if comm in ('python3', 'ros2') and len(args) > 2:
                name = f'{comm}:{os.path.basename(args[1].decode(errors="ignore"))}:{args[2].decode(errors="ignore")[:24]}'
            out[int(pid)] = (name, ticks, rss)
        except (OSError, ValueError, IndexError):
            continue
    return out


def meminfo():
    m = {}
    with open('/proc/meminfo') as f:
        for line in f:
            k, v = line.split(':')
            m[k] = int(v.split()[0])
    return m


def vc(*args):
    try:
        return subprocess.run(['vcgencmd', *args], capture_output=True, text=True, timeout=5).stdout.strip()
    except (OSError, subprocess.SubprocessError):
        return ''


def main():
    label, seconds = sys.argv[1], float(sys.argv[2])
    period = float(sys.argv[3]) if len(sys.argv) > 3 else 2.0
    out_dir = sys.argv[4] if len(sys.argv) > 4 else '.'
    os.makedirs(out_dir, exist_ok=True)
    path = os.path.join(out_dir, f'{label}.csv')
    t0 = time.time()
    tot0, idle0 = cpu_total()
    p0 = procs()
    acc = {}          # name -> [cpu % samples summed, n, max rss]
    rows = []
    throttled_seen = set()
    with open(path, 'w', newline='') as f:
        w = csv.writer(f)
        w.writerow(['t', 'cpu_total_pct', 'mem_used_mb', 'mem_avail_mb', 'swap_used_mb', 'load1', 'temp_c',
                    'arm_mhz', 'throttled'])
        while time.time() - t0 < seconds:
            time.sleep(period)
            tot1, idle1 = cpu_total()
            p1 = procs()
            dt_ticks = tot1 - tot0
            busy = 100.0 * NCPU * (1 - (idle1 - idle0) / dt_ticks) if dt_ticks else 0.0
            wall = dt_ticks / HZ / NCPU  # seconds elapsed
            per = {}
            for pid, (name, ticks, rss) in p1.items():
                if pid in p0 and p0[pid][0] == name:
                    c = 100.0 * (ticks - p0[pid][1]) / HZ / wall if wall else 0.0
                    a = per.setdefault(name, [0.0, 0])
                    a[0] += c
                    a[1] = max(a[1], rss)  # largest instance
            for name, (c, rss) in per.items():
                a = acc.setdefault(name, [0.0, 0, 0])
                a[0] += c
                a[1] += 1
                a[2] = max(a[2], rss)
            m = meminfo()
            temp = vc('measure_temp').replace('temp=', '').replace("'C", '')
            clk = vc('measure_clock', 'arm').split('=')[-1]
            thr = vc('get_throttled').split('=')[-1]
            throttled_seen.add(thr)
            with open('/proc/loadavg') as lf:
                load1 = lf.read().split()[0]
            row = [round(time.time() - t0, 1), round(busy, 1),
                   (m['MemTotal'] - m['MemAvailable']) // 1024, m['MemAvailable'] // 1024,
                   (m['SwapTotal'] - m['SwapFree']) // 1024, load1, temp,
                   int(clk) // 1000000 if clk.isdigit() else '', thr]
            w.writerow(row)
            f.flush()
            rows.append(row)
            tot0, idle0, p0 = tot1, idle1, p1
    if not rows:
        return
    n = len(rows)

    def stat(i):
        vals = [float(r[i]) for r in rows if r[i] != '']
        return (sum(vals) / len(vals), max(vals)) if vals else (0, 0)
    print(f'== {label}: {n} muestras cada {period:.0f} s ({path})')
    for i, nm, unit in ((1, 'CPU total', f'% (de {NCPU * 100})'), (2, 'RAM usada', 'MB'), (4, 'swap usada', 'MB'),
                        (5, 'carga 1 min', ''), (6, 'temperatura', '°C'), (7, 'reloj ARM', 'MHz')):
        mean, mx = stat(i)
        print(f'  {nm:12s} media {mean:7.1f}  máx {mx:7.1f} {unit}')
    print(f'  RAM disponible mín {min(r[3] for r in rows)} MB; throttled: {", ".join(sorted(throttled_seen))}')
    print('  procesos (CPU media en % de un núcleo, RSS máx):')
    top = sorted(acc.items(), key=lambda kv: -kv[1][0] / n)[:15]
    for name, (c, _, rss) in top:
        print(f'    {c / n:6.1f} %  {rss / 1024:6.1f} MB  {name}')


if __name__ == '__main__':
    main()
