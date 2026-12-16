#!/usr/bin/env python3
"""Write a Gazebo world to test stair_vision_node on its own, and print the ground truth.

The scene is in base_link coordinates (floor at z = 0): a fixed camera, a 3-step staircase whose
normal has yaw --stair-angle with the first riser at --stair-dist, and an optional vertical tube.
--floor / --stairs choose the textures and --light the lighting, to check how robust the
detectors are. Textures are generated as PNG files next to the world.

Prints "stairs_angle obstacle_angle x y z roll pitch yaw" on stdout: the values the node should
publish (rad) and the camera pose, for the node's camera.xyz / camera.rpy.
"""

import argparse
import math
import os

import cv2
import numpy as np

RISER = 0.179    # [m] first riser of the Lab III stairs (medido, stairs.sdf)
TREAD = 0.2982   # [m] riser to riser (medido, stairs.sdf)
WIDTH = 1.95     # [m] (medido, stairs.sdf)
STEPS = 3
FLOOR = 4.0      # [m] side of the textured floor square

FLOORS = ['plain', 'tiles', 'tiles_world', 'granite', 'wood']
STAIRS = ['plain', 'granite', 'dark_nosing', 'same_as_floor']
LIGHTS = ['sun', 'overhead', 'dim', 'side', 'bright']


def texture(kind, path, seed=0):
    """Generate a 2048 px texture for a FLOOR x FLOOR m square (or a step face)."""
    rng = np.random.default_rng(seed)
    n = 2048
    if kind in ('tiles', 'tiles_world'):
        tile = 0.30                               # estimado: 30 cm tiles
        px = n / (FLOOR / tile)
        img = np.full((n, n, 3), (175, 178, 182), np.float32)
        img += rng.normal(0, 6, (n, n, 1))        # per-pixel grain
        for i in range(int(FLOOR / tile) + 1):     # per-tile shade
            for j in range(int(FLOOR / tile) + 1):
                y0, x0 = int(i * px), int(j * px)
                img[y0:int(y0 + px), x0:int(x0 + px)] += rng.normal(0, 5)
        for k in range(int(FLOOR / tile) + 1):     # grout lines, 4 mm
            c = int(k * px)
            w = max(2, int(0.004 / FLOOR * n))
            img[max(0, c - w):c + w, :] = (95, 95, 100)
            img[:, max(0, c - w):c + w] = (95, 95, 100)
    elif kind == 'granite':
        img = np.zeros((n, n, 3), np.float32)
        for s, a in ((4, 25), (16, 18), (64, 10)):
            noise = cv2.resize(rng.normal(0, 1, (n // s, n // s)).astype(np.float32), (n, n))
            img += a * noise[..., None]
        img += (140, 140, 145)
        specks = rng.random((n, n)) < 0.01
        img[specks] = (40, 40, 40)
    elif kind == 'wood':
        y = np.arange(n, dtype=np.float32)[:, None]
        x = np.arange(n, dtype=np.float32)[None, :]
        board = 0.12 / FLOOR * n                    # 12 cm boards
        grain = 12 * np.sin(y / 3.0 + 4 * np.sin(x / 90.0)) + rng.normal(0, 4, (n, n))
        shade = rng.normal(0, 12, int(n / board) + 2)[(y // board).astype(int)]
        base = np.stack([60 + grain + shade, 100 + grain + shade, 150 + grain + shade], -1)
        img = base.astype(np.float32)
        img[((y % board) < 3)[:, 0]] = (35, 50, 70)
    else:
        raise ValueError(kind)
    cv2.imwrite(path, np.clip(img, 0, 255).astype(np.uint8))


def material(rgb, tex=None):
    r, g, b = rgb
    pbr = (f'<pbr><metal><albedo_map>{tex}</albedo_map><roughness>0.8</roughness>'
           f'<metalness>0</metalness></metal></pbr>') if tex else ''
    if tex:
        r = g = b = 1.0
    return (f'<material><ambient>{r} {g} {b} 1</ambient><diffuse>{r} {g} {b} 1</diffuse>'
            f'<specular>0.1 0.1 0.1 1</specular>{pbr}</material>')


def box(name, x, y, z, yaw, size, mat):
    sx, sy, sz = size
    return f'''
    <model name="{name}"><static>true</static>
      <pose>{x:.4f} {y:.4f} {z:.4f} 0 0 {yaw:.5f}</pose>
      <link name="l">
        <collision name="c"><geometry><box><size>{sx} {sy} {sz}</size></box></geometry></collision>
        <visual name="v"><geometry><box><size>{sx} {sy} {sz}</size></box></geometry>{mat}</visual>
      </link>
    </model>'''


def lights(kind):
    def directional(name, d, diffuse, spec=0.1, shadows='true'):
        return (f'<light type="directional" name="{name}"><cast_shadows>{shadows}</cast_shadows>'
                f'<pose>0 0 10 0 0 0</pose><diffuse>{diffuse} {diffuse} {diffuse} 1</diffuse>'
                f'<specular>{spec} {spec} {spec} 1</specular><direction>{d}</direction></light>')
    if kind == 'sun':        # hard light from the stairs side, long shadow towards the robot
        return 0.5, directional('sun', '-0.4 0.2 -0.9', 0.8)
    if kind == 'dim':        # poorly lit room
        return 0.15, directional('sun', '-0.2 0.1 -0.95', 0.25)
    if kind == 'side':       # low light from the left: long shadows across the floor
        return 0.3, directional('sun', '0.1 -1.0 -0.3', 0.9)
    if kind == 'bright':     # overexposed, shiny
        return 0.8, directional('sun', '0.2 0.1 -0.95', 1.0, spec=0.8)
    if kind == 'overhead':   # ceiling lights, several soft shadows
        out = []
        for i, (x, y) in enumerate(((0.0, 1.0), (0.0, -1.0), (1.5, 1.0), (1.5, -1.0))):
            out.append(
                f'<light type="point" name="ceiling{i}"><cast_shadows>true</cast_shadows>'
                f'<pose>{x} {y} 2.6 0 0 0</pose><diffuse>0.6 0.6 0.58 1</diffuse>'
                f'<specular>0.1 0.1 0.1 1</specular><attenuation><range>8</range>'
                f'<constant>0.5</constant><linear>0.05</linear><quadratic>0.01</quadratic>'
                f'</attenuation></light>')
        return 0.35, ''.join(out)
    raise ValueError(kind)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('out')
    ap.add_argument('--stair-angle', type=float, default=0.0, help='[deg]')
    ap.add_argument('--stair-dist', type=float, default=0.40, help='[m]')
    ap.add_argument('--tube', type=float, nargs=2, metavar=('X', 'Y'), help='[m]')
    ap.add_argument('--tube-radius', type=float, default=0.055, help='tube of 11 cm (team data, 2026-12-16)')
    ap.add_argument('--tube-height', type=float, default=0.50, help='estimado')
    ap.add_argument('--tube-color', type=float, nargs=3, default=[0.9, 0.5, 0.1])
    # Camera pose over the floor of Calleja crawling (URDF + base_link 0.041 m high and
    # 12.6 deg nose down, see config/vision.yaml).
    ap.add_argument('--cam-xyz', type=float, nargs=3, default=[0.0424, 0.0001, 0.0505])
    ap.add_argument('--cam-rpy', type=float, nargs=3, default=[0.0, 0.219, 0.0])
    ap.add_argument('--hfov', type=float, default=0.9338)
    ap.add_argument('--floor', choices=FLOORS, default='plain')
    ap.add_argument('--stairs', choices=STAIRS, default='plain')
    ap.add_argument('--light', choices=LIGHTS, default='sun')
    a = ap.parse_args()
    out_dir = os.path.dirname(os.path.abspath(a.out))

    yaw = math.radians(a.stair_angle)
    nx, ny = math.cos(yaw), math.sin(yaw)

    # Floor: a thin textured square (aligned with the stairs, or with the world axes).
    floor_tex = None
    if a.floor != 'plain':
        floor_tex = os.path.join(out_dir, f'floor_{a.floor}.png')
        texture(a.floor, floor_tex, seed=1)
    floor_yaw = 0.0 if a.floor == 'tiles_world' else yaw
    floor = box('floor', 0.8 * nx, 0.8 * ny, -0.001, floor_yaw, (FLOOR, FLOOR, 0.002),
                material((0.35, 0.33, 0.30), floor_tex))

    stair_tex = None
    if a.stairs == 'granite':
        stair_tex = os.path.join(out_dir, 'stairs_granite.png')
        texture('granite', stair_tex, seed=2)
    elif a.stairs == 'same_as_floor' and floor_tex:
        stair_tex = floor_tex
    stair_mat = material((0.55, 0.58, 0.62), stair_tex)
    steps = []
    for k in range(STEPS):
        depth = TREAD * (STEPS - k) + 0.5
        along = a.stair_dist + k * TREAD + depth / 2
        h = (k + 1) * RISER
        steps.append(box(f'step{k}', along * nx, along * ny, h / 2, yaw, (depth, WIDTH, h), stair_mat))
        if a.stairs == 'dark_nosing':   # dark anti-slip strip on each nosing
            s_along = a.stair_dist + k * TREAD + 0.025
            steps.append(box(f'nosing{k}', s_along * nx, s_along * ny, h + 0.001, yaw,
                             (0.05, WIDTH, 0.002), material((0.08, 0.08, 0.08))))

    tube = ''
    obstacle = float('nan')
    if a.tube:
        tx, ty = a.tube
        r, g, b = a.tube_color
        tube = f'''
    <model name="tube"><static>true</static><pose>{tx} {ty} {a.tube_height / 2} 0 0 0</pose>
      <link name="l">
        <collision name="c"><geometry><cylinder><radius>{a.tube_radius}</radius><length>{a.tube_height}</length></cylinder></geometry></collision>
        <visual name="v"><geometry><cylinder><radius>{a.tube_radius}</radius><length>{a.tube_height}</length></cylinder></geometry>
          {material((r, g, b))}
        </visual>
      </link>
    </model>'''
        obstacle = math.atan2(ty, tx)   # bearing of the tube axis from base_link

    ambient, light_sdf = lights(a.light)
    x, y, z = a.cam_xyz
    r_, p_, yw = a.cam_rpy
    world = f'''<?xml version="1.0"?>
<sdf version="1.9">
  <world name="vision_test">
    <plugin filename="gz-sim-physics-system" name="gz::sim::systems::Physics"/>
    <plugin filename="gz-sim-scene-broadcaster-system" name="gz::sim::systems::SceneBroadcaster"/>
    <plugin filename="gz-sim-sensors-system" name="gz::sim::systems::Sensors">
      <render_engine>ogre2</render_engine>
    </plugin>
    <scene><ambient>{ambient} {ambient} {ambient} 1</ambient><background>0.8 0.85 0.9 1</background></scene>
    {light_sdf}
    <model name="ground"><static>true</static><pose>0 0 -0.01 0 0 0</pose>
      <link name="l">
        <visual name="v"><geometry><plane><normal>0 0 1</normal><size>20 20</size></plane></geometry>
          {material((0.35, 0.33, 0.30))}</visual>
      </link>
    </model>{floor}{''.join(steps)}{tube}
    <model name="camera"><static>true</static>
      <pose>{x} {y} {z} {r_} {p_} {yw}</pose>
      <link name="camera_link">
        <sensor name="camera" type="camera">
          <camera>
            <horizontal_fov>{a.hfov}</horizontal_fov>
            <image><width>640</width><height>480</height><format>R8G8B8</format></image>
            <clip><near>0.02</near><far>20</far></clip>
            <noise><type>gaussian</type><mean>0</mean><stddev>0.007</stddev></noise>
          </camera>
          <always_on>1</always_on><update_rate>10</update_rate>
          <topic>camera/image_raw</topic>
        </sensor>
      </link>
    </model>
  </world>
</sdf>
'''
    with open(a.out, 'w') as f:
        f.write(world)
    print(yaw, obstacle, *a.cam_xyz, *a.cam_rpy)


if __name__ == '__main__':
    main()
