#!/usr/bin/env python3
"""Mide en el robot real las velocidades que usa la autonomía (stairclimber_vision.yaml: forward_speed,
backward_speed, spin_rate_dps). En la Pi, con el robot en marcha (calleja start):

    python3 medir_gateo.py avance [segundos]       # robot mirando a una pared a 40-80 cm (la mide el HC-SR04)
    python3 medir_gateo.py atras [segundos]        # igual, empezando a ≈ 20 cm de la pared
    python3 medir_gateo.py giro [segundos]         # gira a la izquierda; mide tú el ángulo girado (cinta en el suelo)
    python3 medir_gateo.py giro [segundos] <grados>   # ...y te da spin_rate_dps

Manda los mismos /cmd_vel que el nodo (0.05 m/s o 0.5 rad/s, que el gait escala a su frecuencia), para y espera 2.5 s
antes de medir: el gait sigue moviéndose un poco tras la parada y el nodo integra la velocidad así (igual que en
Gazebo). La distancia es la mediana de 1.5 s de /front_distance antes y después.
"""
import statistics
import sys
import time

import rclpy
from geometry_msgs.msg import Twist
from sensor_msgs.msg import Range

CMD = {'avance': (0.05, 0.0), 'atras': (-0.05, 0.0), 'giro': (0.0, 0.5)}


def main():
    if len(sys.argv) < 2 or sys.argv[1] not in CMD:
        print(__doc__)
        return 2
    mode = sys.argv[1]
    secs = float(sys.argv[2]) if len(sys.argv) > 2 else 10.0
    rclpy.init()
    node = rclpy.create_node('medir_gateo')
    pub = node.create_publisher(Twist, '/cmd_vel', 10)
    ranges = []
    node.create_subscription(Range, '/front_distance', lambda m: ranges.append(m.range), 10)

    def spin_for(s):
        end = time.time() + s
        while time.time() < end:
            rclpy.spin_once(node, timeout_sec=0.05)

    def distance():
        ranges.clear()
        spin_for(1.5)
        ok = [r for r in ranges if 0.02 < r < 4.0]
        if not ok:
            raise SystemExit('sin /front_distance válido: ¿hay pared delante? ¿calleja start con sensores?')
        return statistics.median(ok)

    if mode != 'giro':
        d0 = distance()
        print(f'distancia inicial {d0 * 100:.1f} cm')
    vx, wz = CMD[mode]
    tw = Twist()
    tw.linear.x, tw.angular.z = vx, wz
    print(f'{mode}: /cmd_vel {vx} m/s, {wz} rad/s durante {secs:.0f} s...')
    end = time.time() + secs
    while time.time() < end:
        pub.publish(tw)
        spin_for(0.1)
    for _ in range(5):
        pub.publish(Twist())
        spin_for(0.1)
    spin_for(2.5)
    if mode == 'giro':
        if len(sys.argv) > 3:
            deg = float(sys.argv[3])
            print(f'spin_rate_dps: {deg / secs:.2f}   # {deg:.0f}° en {secs:.0f} s')
        else:
            print(f'Mide el ángulo girado y: spin_rate_dps = grados / {secs:.0f} '
                  f'(o repite con: medir_gateo.py giro {secs:.0f} <grados>)')
    else:
        d1 = distance()
        moved = d0 - d1 if mode == 'avance' else d1 - d0
        key = 'forward_speed' if mode == 'avance' else 'backward_speed'
        print(f'distancia final {d1 * 100:.1f} cm: {moved * 1000:.0f} mm en {secs:.0f} s')
        print(f'{key}: {moved / secs:.4f}   # m/s, medido en el robot real')
    node.destroy_node()
    rclpy.shutdown()
    return 0


if __name__ == '__main__':
    sys.exit(main())
