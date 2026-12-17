"""High-level behaviour with the camera: stairclimber_vision + stair_climber_vision.

Needs the locomotion (/cmd_vel, emotes), /front_distance and the camera (/camera/image_raw, /camera/camera_info):
the simulation (stair_climber_bringup autonomy_simulation.launch.py behavior:=vision) or the real robot.

The robot rests in one of two postures (nose down or nose up) and the vision angles depend on it, so the vision
node also measures each image with the nose-up posture (alt_posture.*) and publishes those angles under
/vision/nose_up/. stairclimber_vision picks the right one (see its README).
"""
import os

import yaml
from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.conditions import IfCondition
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    config = os.path.join(get_package_share_directory('stair_climber_manager'), 'config', 'stairclimber_vision.yaml')
    vision_yaml = os.path.join(get_package_share_directory('stair_climber_vision'), 'config', 'vision.yaml')
    with open(vision_yaml) as f:
        vision_params = yaml.safe_load(f)['stair_vision_node']['ros__parameters']
    sim_time = {'use_sim_time': LaunchConfiguration('use_sim_time')}
    # Nose-up rest posture: base_link 0.048 m over the floor, 11.3 deg nose up. ESTIMADO, measured in Gazebo
    # (stair_climber_vision/config/vision.yaml, 2026-12-15). Measure it on the real robot.
    nose_up = {'alt_posture.enabled': True,
               'alt_posture.height': LaunchConfiguration('nose_up_height'),
               'alt_posture.pitch': LaunchConfiguration('nose_up_pitch'),
               'alt_posture.stairs_angle_topic': '/vision/nose_up/stairs/angle',
               'alt_posture.obstacle_angle_topic': '/vision/nose_up/obstacle/angle',
               'alt_posture.debug_image_topic': '/vision/nose_up/debug_image'}
    return LaunchDescription([
        DeclareLaunchArgument('use_sim_time', default_value='false'),
        DeclareLaunchArgument('avoid_side', default_value='auto', description='auto | right | left'),
        DeclareLaunchArgument('vision', default_value='true',
                              description='Start stair_vision_node (false if already running)'),
        DeclareLaunchArgument('nose_up_height', default_value='0.048', description='m (estimado, Gazebo)'),
        DeclareLaunchArgument('nose_up_pitch', default_value='-0.197', description='rad, < 0 = nose up (estimado)'),
        # One node measures both postures on each image (the edges and the colour mask are computed once).
        Node(package='stair_climber_vision', executable='stair_vision_node', name='stair_vision_node',
             output='screen', parameters=[vision_params, nose_up, sim_time],
             condition=IfCondition(LaunchConfiguration('vision'))),
        Node(package='stair_climber_manager', executable='stairclimber_vision', name='stairclimber_vision',
             output='screen',
             # Contract of docs/estado_robot: the state goes to /calleja/behavior_state (LEDs, log)
             remappings=[('/stairclimber_vision/state', '/calleja/behavior_state')],
             parameters=[config, {'use_sim_time': LaunchConfiguration('use_sim_time'),
                                  'avoid_side': LaunchConfiguration('avoid_side')}]),
    ])
