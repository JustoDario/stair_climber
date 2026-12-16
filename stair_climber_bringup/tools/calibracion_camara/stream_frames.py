"""En la Pi: manda por stdout una imagen JPEG de /camera/image_raw cada 0.4 s (4 bytes de longitud big-endian + JPEG).

Lo lanza run_stream.sh; lo leen calib_live.py y postura_live.py en el portátil.
"""
import struct
import sys
import time

import cv2
import numpy as np
import rclpy
from rclpy.node import Node
from rclpy.qos import qos_profile_sensor_data
from sensor_msgs.msg import Image

out = sys.stdout.buffer


class Stream(Node):
    def __init__(self):
        super().__init__('calib_stream')
        self.last = 0.0
        self.create_subscription(Image, '/camera/image_raw', self.cb, qos_profile_sensor_data)

    def cb(self, m):
        now = time.time()
        if now - self.last < 0.4:
            return
        self.last = now
        img = np.frombuffer(m.data, np.uint8).reshape(m.height, m.step)[:, :m.width * 3].reshape(m.height, m.width, 3)
        if m.encoding == 'rgb8':
            img = cv2.cvtColor(img, cv2.COLOR_RGB2BGR)
        ok, jpg = cv2.imencode('.jpg', img, [cv2.IMWRITE_JPEG_QUALITY, 95])
        out.write(struct.pack('>I', len(jpg)) + jpg.tobytes())
        out.flush()


rclpy.init()
try:
    rclpy.spin(Stream())
except (KeyboardInterrupt, BrokenPipeError):
    pass
