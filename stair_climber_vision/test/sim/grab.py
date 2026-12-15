#!/usr/bin/env python3
"""Save one image of a ROS topic to a file: grab.py OUT.png [TOPIC (default /vision/debug_image)]."""
import sys
import time

import cv2
from cv_bridge import CvBridge
import rclpy
import rclpy.qos
from sensor_msgs.msg import Image


def main():
    rclpy.init()
    node = rclpy.create_node('grab')
    got = {}
    topic = sys.argv[2] if len(sys.argv) > 2 else '/vision/debug_image'
    node.create_subscription(
        Image, topic, lambda m: got.__setitem__('img', CvBridge().imgmsg_to_cv2(m, 'bgr8')),
        rclpy.qos.qos_profile_sensor_data)
    t0 = time.time()
    while 'img' not in got and time.time() - t0 < 15:
        rclpy.spin_once(node, timeout_sec=0.2)
    for _ in range(10):   # a later frame (the filters settle)
        rclpy.spin_once(node, timeout_sec=0.2)
    if 'img' not in got:
        sys.exit(f'no image on {topic}')
    cv2.imwrite(sys.argv[1], got['img'])


if __name__ == '__main__':
    main()
