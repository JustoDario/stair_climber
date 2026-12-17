#!/bin/bash
# En la Pi: driver de la cámara con los parámetros del robot (640 x 480, imagen girada 180°, 10 fps) y
# stream_frames.py, que saca por stdout un JPEG cada 0.4 s. Lo lanzan calib_live.py y postura_live.py por SSH
# desde el portátil: la detección del tablero va en el portátil (en la Pi 3B tarda ~20 s por imagen).
# Necesita libcamera compilado en la Pi (../build_libcamera_pi.sh) y la cámara libre (sin robot_sensors.launch.py).
DIR=$(cd "$(dirname "$0")" && pwd)
export HOME=${HOME:-/root}
source /opt/ros/jazzy/setup.bash
source "$HOME/libcamera_ws/setup.bash"
/opt/ros/jazzy/lib/camera_ros/camera_node --ros-args -r __node:=camera -p camera:=0 -p width:=640 -p height:=480 \
  -p format:=BGR888 -p sensor_mode:=1296:972 -p frame_id:=camera_optical_frame -p orientation:=180 \
  -p FrameDurationLimits:="[100000,100000]" > /tmp/calib_camera_node.log 2>&1 &
CAM=$!
trap 'kill -INT $CAM 2>/dev/null; sleep 3; kill -9 $CAM 2>/dev/null' EXIT
sleep 4
python3 "$DIR/stream_frames.py"
