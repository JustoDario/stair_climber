"""High-level behaviour with the camera: stairclimber_vision + stair_climber_vision.

Needs the locomotion (/cmd_vel, emotes), /front_distance and the camera (/camera/image_raw, /camera/camera_info):
the simulation (stair_climber_bringup autonomy_simulation.launch.py behavior:=vision) or the real robot.

The robot rests in one of two postures (nose down or nose up) and the vision angles depend on it, so the vision
node also measures each image with the nose-up posture (alt_posture.*) and publishes those angles under
/vision/nose_up/. stairclimber_vision picks the right one (see its README).

real_robot:=true uses the postures measured on the real robot (stair_climber_vision/config/vision_robot_real.yaml)
instead of the Gazebo ones, and the climb calibrated on the real robot (emote climb_178_real, 2026-12-18) instead of
climb_178. climb_emote:=<name> overrides the emote.
"""
import os

import yaml
from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, OpaqueFunction
from launch.conditions import IfCondition
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def vision_nodes(context):
    config = os.path.join(get_package_share_directory('stair_climber_manager'), 'config', 'stairclimber_vision.yaml')
    vision_dir = os.path.join(get_package_share_directory('stair_climber_vision'), 'config')
    with open(os.path.join(vision_dir, 'vision.yaml')) as f:
        vision_params = yaml.safe_load(f)['stair_vision_node']['ros__parameters']
    real = LaunchConfiguration('real_robot').perform(context) == 'true'
    climb = LaunchConfiguration('climb_emote').perform(context) or ('climb_178_real' if real else '')
    manager_extra = {'climb_emote': climb} if climb else {}
    if real:
        # Postures measured on the real robot (2026-12-16) instead of the Gazebo ones
        with open(os.path.join(vision_dir, 'vision_robot_real.yaml')) as f:
            vision_params.update(yaml.safe_load(f)['stair_vision_node']['ros__parameters'])
    sim_time = {'use_sim_time': LaunchConfiguration('use_sim_time')}
    # Second posture: alt_posture.* of the yaml above (Gazebo: nose up, 0.048 m / -0.197 rad, ESTIMADO), unless
    # nose_up_height / nose_up_pitch are given.
    height = LaunchConfiguration('nose_up_height').perform(context) or vision_params['alt_posture.height']
    pitch = LaunchConfiguration('nose_up_pitch').perform(context) or vision_params['alt_posture.pitch']
    nose_up = {'alt_posture.enabled': True,
               'alt_posture.height': float(height),
               'alt_posture.pitch': float(pitch),
               'alt_posture.stairs_angle_topic': '/vision/nose_up/stairs/angle',
               'alt_posture.obstacle_angle_topic': '/vision/nose_up/obstacle/angle',
               'alt_posture.debug_image_topic': '/vision/nose_up/debug_image'}
    return [
        # One node measures both postures on each image (the edges and the colour mask are computed once).
        Node(package='stair_climber_vision', executable='stair_vision_node', name='stair_vision_node',
             output='screen', parameters=[vision_params, nose_up, sim_time],
             condition=IfCondition(LaunchConfiguration('vision'))),
        Node(package='stair_climber_manager', executable='stairclimber_vision', name='stairclimber_vision',
             output='screen',
             # Contract of docs/estado_robot: the state goes to /calleja/behavior_state (LEDs, log)
             remappings=[('/stairclimber_vision/state', '/calleja/behavior_state')],
             parameters=[config, manager_extra, {'use_sim_time': LaunchConfiguration('use_sim_time'),
                                                 'avoid_side': LaunchConfiguration('avoid_side')}]),
    ]


def generate_launch_description():
    return LaunchDescription([
        DeclareLaunchArgument('use_sim_time', default_value='false'),
        DeclareLaunchArgument('avoid_side', default_value='auto', description='auto | right | left'),
        DeclareLaunchArgument('vision', default_value='true',
                              description='Start stair_vision_node (false if already running)'),
        DeclareLaunchArgument('real_robot', default_value='false',
                              description='true: postures measured on the real robot (vision_robot_real.yaml) '
                                          'and the real climb emote climb_178_real'),
        DeclareLaunchArgument('climb_emote', default_value='',
                              description='Climb emote (empty: climb_178_real with real_robot:=true, else the yaml)'),
        DeclareLaunchArgument('nose_up_height', default_value='',
                              description='m, second posture (empty: alt_posture.height of the yaml)'),
        DeclareLaunchArgument('nose_up_pitch', default_value='',
                              description='rad, < 0 = nose up (empty: alt_posture.pitch of the yaml)'),
        OpaqueFunction(function=vision_nodes),
    ])
