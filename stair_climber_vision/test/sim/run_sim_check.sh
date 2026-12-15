#!/usr/bin/env bash
# Simulation check for stair_vision_node, without the robot model.
#
# Builds a Gazebo world (make_world.py) with a fixed camera, stairs rotated by a known
# angle and a tube, runs Gazebo headless, the ROS bridge and the node, and compares the
# mean published angles with the ground truth.
#
# Usage (from a sourced workspace):
#   run_sim_check.sh [make_world.py options]   e.g.  --stair-angle 12 --tube 0.25 0.04
# Env: TOL_DEG (default 3), SECONDS_TO_SAMPLE (default 10), STAIRS_MAY_BE_HIDDEN (no stairs
#      detection is also fine, e.g. when the tube hides them), KEEP_DIR (keep the temp dir),
#      DEBUG_PNG (save one debug image there).
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOL_DEG="${TOL_DEG:-3}"
SAMPLE="${SECONDS_TO_SAMPLE:-10}"
DIR="$(mktemp -d)"
PIDS=()
# Each process runs in its own process group (setsid), so killing the group also stops the
# children (`ros2 run` and `gz sim` start the real process as a child).
cleanup() {
  for p in "${PIDS[@]}"; do kill -- "-$p" 2>/dev/null || true; done
  sleep 1
  for p in "${PIDS[@]}"; do kill -9 -- "-$p" 2>/dev/null || true; done
  wait 2>/dev/null || true
  [[ -n "${KEEP_DIR:-}" ]] && echo "logs in $DIR" || rm -rf "$DIR"
}
trap cleanup EXIT

read -r GT_STAIRS GT_OBST CX CY CZ CR CP CYAW < <(python3 "$HERE/make_world.py" "$DIR/world.sdf" "$@")

setsid gz sim -s -r --headless-rendering "$DIR/world.sdf" > "$DIR/gz.log" 2>&1 &
PIDS+=($!)
setsid ros2 run ros_gz_bridge parameter_bridge \
  /camera/image_raw@sensor_msgs/msg/Image[gz.msgs.Image \
  /camera/camera_info@sensor_msgs/msg/CameraInfo[gz.msgs.CameraInfo \
  > "$DIR/bridge.log" 2>&1 &
PIDS+=($!)
# The fixed camera has no TF: give the node its pose over the floor (no base_link offset).
setsid ros2 run stair_climber_vision stair_vision_node --ros-args \
  --params-file "$(ros2 pkg prefix stair_climber_vision)/share/stair_climber_vision/config/vision.yaml" \
  -p use_tf:=false -p "camera.xyz:=[$CX, $CY, $CZ]" -p "camera.rpy:=[$CR, $CP, $CYAW]" \
  -p base.height:=0.0 -p base.pitch:=0.0 > "$DIR/node.log" 2>&1 &
PIDS+=($!)

sleep 12   # Gazebo start-up and first frames
timeout "$SAMPLE" ros2 topic echo --field data /vision/stairs/angle > "$DIR/stairs.txt" 2>/dev/null || true &
timeout "$SAMPLE" ros2 topic echo --field data /vision/obstacle/angle > "$DIR/obst.txt" 2>/dev/null || true &
if [[ -n "${DEBUG_PNG:-}" ]]; then
  timeout "$SAMPLE" python3 "$HERE/grab.py" "$DEBUG_PNG" /vision/debug_image > /dev/null 2>&1 || true
fi
wait %4 %5 2>/dev/null || true
sleep 0.5

python3 - "$DIR/stairs.txt" "$DIR/obst.txt" "$GT_STAIRS" "$GT_OBST" "$TOL_DEG" "${STAIRS_MAY_BE_HIDDEN:-}" <<'EOF'
import math, sys
def read(p):
    v = []
    for line in open(p):
        line = line.strip()
        if line and line != '---':
            try: v.append(float(line))
            except ValueError: pass
    return v
ok = True
tol = math.radians(float(sys.argv[5]))
for name, path, gt in (('stairs', sys.argv[1], float(sys.argv[3])),
                       ('obstacle', sys.argv[2], float(sys.argv[4]))):
    v = read(path)
    good = [x for x in v if not math.isnan(x)]
    if math.isnan(gt):
        res = 'OK' if not good else 'FAIL (detected something that is not there)'
        print(f'{name:9s} expected none     got {len(good)}/{len(v)} detections  {res}')
        ok &= not good
        continue
    if not v:
        print(f'{name:9s} no messages received  FAIL (test harness)')
        ok = False
        continue
    if not good:
        hidden_ok = name == 'stairs' and sys.argv[6]
        res = 'OK (hidden)' if hidden_ok else 'FAIL'
        print(f'{name:9s} expected {math.degrees(gt):+6.2f} deg  got no detection ({len(v)} msgs)  {res}')
        ok &= bool(hidden_ok)
        continue
    m = sum(good) / len(good)
    err = m - gt
    res = 'OK' if abs(err) <= tol else 'FAIL'
    print(f'{name:9s} expected {math.degrees(gt):+6.2f} deg  got {math.degrees(m):+6.2f} deg '
          f'(err {math.degrees(err):+5.2f}, {len(good)}/{len(v)} msgs)  {res}')
    ok &= res == 'OK'
sys.exit(0 if ok else 1)
EOF
