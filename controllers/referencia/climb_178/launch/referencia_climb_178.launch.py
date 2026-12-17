"""Referencia del torneo (subida): locomoción con los emotes y el gait del repo + el nodo que manda climb_178 por
peldaño. Plantilla para los controllers: cambia gait_file / emotes_file por los de tu carpeta (config/)."""
import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    loco = get_package_share_directory('stair_climber_locomotion')
    lsrc = get_package_share_directory('lsrc_mov_control')
    use_sim_time = LaunchConfiguration('use_sim_time')
    return LaunchDescription([
        DeclareLaunchArgument('use_sim_time', default_value='false'),
        IncludeLaunchDescription(
            os.path.join(lsrc, 'launch', 'lsrc_movement.launch.py'),
            launch_arguments={
                'robot_name': 'stair_climber',
                # El robot (patas, IK, standby): no se cambia.
                'params_file': os.path.join(loco, 'config', 'stair_climber_locomotion.yaml'),
                # Tus gaits y emotes: os.path.join(<share del controller>, 'config', '...').
                'gait_file': '',
                'emotes_file': os.path.join(loco, 'config', 'stair_climber_emotes.yaml'),
                'use_sim_time': use_sim_time,
            }.items()),
        Node(package='stair_climber_controllers', executable='referencia_climb_178_climb', output='screen',
             parameters=[{'use_sim_time': use_sim_time, 'climb_emote': 'climb_178', 'steps': 3}]),
    ])
