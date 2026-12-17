"""erik/subida_rapida (subida): locomoción con el robot del repo y los emotes de esta carpeta + el nodo que gatea
hasta cada contrahuella mirando /front_distance y manda el emote de subida."""
import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    loco = get_package_share_directory('stair_climber_locomotion')
    lsrc = get_package_share_directory('lsrc_mov_control')
    mine = os.path.join(get_package_share_directory('stair_climber_controllers'), 'erik', 'subida_rapida')
    use_sim_time = LaunchConfiguration('use_sim_time')
    return LaunchDescription([
        DeclareLaunchArgument('use_sim_time', default_value='false'),
        DeclareLaunchArgument('climb_emote', default_value='erik_climb_b'),
        DeclareLaunchArgument('approach_speed', default_value='1.0'),
        DeclareLaunchArgument('stop_distance_m', default_value='0.035'),
        DeclareLaunchArgument('push_s', default_value='1.0'),
        DeclareLaunchArgument('turn_after_climb_s', default_value='2.5'),
        IncludeLaunchDescription(
            os.path.join(lsrc, 'launch', 'lsrc_movement.launch.py'),
            launch_arguments={
                'robot_name': 'stair_climber',
                'params_file': os.path.join(loco, 'config', 'stair_climber_locomotion.yaml'),  # el robot: no se cambia
                'gait_file': '',
                'emotes_file': os.path.join(mine, 'config', 'emotes.yaml'),
                'use_sim_time': use_sim_time,
            }.items()),
        Node(package='stair_climber_controllers', executable='erik_subida_rapida_climb', output='screen',
             parameters=[{'use_sim_time': use_sim_time,
                          'climb_emote': LaunchConfiguration('climb_emote'),
                          'approach_speed': LaunchConfiguration('approach_speed'),
                          'stop_distance_m': LaunchConfiguration('stop_distance_m'),
                          'push_s': LaunchConfiguration('push_s'),
                          'turn_after_climb_s': LaunchConfiguration('turn_after_climb_s')}]),
    ])
