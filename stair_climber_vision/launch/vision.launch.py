"""Launch the Calleja vision node (stairs angle + obstacle bearing)."""

import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    default_params = os.path.join(
        get_package_share_directory('stair_climber_vision'), 'config', 'vision.yaml')
    return LaunchDescription([
        DeclareLaunchArgument('params_file', default_value=default_params,
                              description='YAML with the node parameters'),
        DeclareLaunchArgument('use_sim_time', default_value='false'),
        Node(
            package='stair_climber_vision',
            executable='stair_vision_node',
            name='stair_vision_node',
            output='screen',
            parameters=[LaunchConfiguration('params_file'),
                        {'use_sim_time': LaunchConfiguration('use_sim_time')}],
        ),
    ])
