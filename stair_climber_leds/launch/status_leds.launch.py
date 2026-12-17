"""Status LEDs of Calleja (green GPIO27, red GPIO22, blue GPIO5). Needs robot_supervisor running."""
import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    params = os.path.join(get_package_share_directory('stair_climber_leds'), 'config', 'status_leds.yaml')
    return LaunchDescription([
        DeclareLaunchArgument('log_level', default_value='info'),
        Node(package='stair_climber_leds', executable='status_leds', name='status_leds', output='screen',
             parameters=[params],
             arguments=['--ros-args', '--log-level', LaunchConfiguration('log_level')]),
    ])
