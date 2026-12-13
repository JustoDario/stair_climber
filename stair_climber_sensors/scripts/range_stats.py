#!/usr/bin/env python3
"""Collect N readings of a sensor_msgs/Range topic and print mean, std, min and max (in cm).

Used for the known-distance test of the README. Usage:
    ros2 run stair_climber_sensors range_stats.py [N=50] [topic=/front_distance]
"""
import math
import statistics
import sys

import rclpy
from rclpy.node import Node
from sensor_msgs.msg import Range


def main():
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 50
    topic = sys.argv[2] if len(sys.argv) > 2 else '/front_distance'
    rclpy.init()
    node = Node('range_stats')
    values, out_of_range = [], 0

    def on_msg(msg):
        nonlocal out_of_range
        if math.isfinite(msg.range):
            values.append(msg.range * 100.0)
        else:
            out_of_range += 1

    node.create_subscription(Range, topic, on_msg, 10)
    print(f'Collecting {n} readings from {topic}...')
    try:
        while len(values) + out_of_range < n:
            rclpy.spin_once(node, timeout_sec=1.0)
    except KeyboardInterrupt:
        pass
    if values:
        std = statistics.stdev(values) if len(values) > 1 else 0.0
        print(f'valid {len(values)}, out of range {out_of_range}: mean {statistics.mean(values):.1f} cm, '
              f'std {std:.2f} cm, min {min(values):.1f}, max {max(values):.1f}')
    else:
        print(f'no valid readings ({out_of_range} out of range)')
    node.destroy_node()
    rclpy.shutdown()


if __name__ == '__main__':
    main()
