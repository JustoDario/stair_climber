"""HC-SR04 front distance on the real robot (Raspberry Pi), with an optional reader for bench tests."""
import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.conditions import IfCondition
from launch.substitutions import LaunchConfiguration, PythonExpression
from launch_ros.actions import Node


def generate_launch_description():
    params = os.path.join(get_package_share_directory('stair_climber_sensors'), 'config', 'hc_sr04.yaml')
    log = ['--ros-args', '--log-level', LaunchConfiguration('log_level')]
    monitor, leds = LaunchConfiguration('monitor'), LaunchConfiguration('leds')
    monitor_common = dict(package='stair_climber_sensors', executable='front_distance_monitor',
                          name='front_distance_monitor', output='screen', arguments=log)
    return LaunchDescription([
        DeclareLaunchArgument('log_level', default_value='info'),
        DeclareLaunchArgument('monitor', default_value='false',
                              description='Also start front_distance_monitor (prints the distance)'),
        DeclareLaunchArgument('leds', default_value='false',
                              description='Monitor with LEDs: red (GPIO22) near or no data, green (GPIO27) far'),
        Node(package='stair_climber_sensors', executable='hc_sr04_node', name='hc_sr04', output='screen',
             parameters=[params], arguments=log),
        Node(**monitor_common, parameters=[params],
             condition=IfCondition(PythonExpression(["'", monitor, "' == 'true' and '", leds, "' != 'true'"]))),
        Node(**monitor_common, parameters=[params, {'led_near_gpio': 22, 'led_far_gpio': 27}],
             condition=IfCondition(leds)),
    ])
