"""Status LEDs of Calleja (green GPIO27, red GPIO22, blue GPIO5). Meaning of each combination: README."""
import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration, PythonExpression
from launch_ros.actions import Node


def generate_launch_description():
    params = os.path.join(get_package_share_directory('stair_climber_leds'), 'config', 'status_leds.yaml')
    sonar, servos, behavior = (LaunchConfiguration(n) for n in ('sonar', 'servos', 'behavior'))
    as_bool = lambda expr: PythonExpression(expr)  # noqa: E731
    return LaunchDescription([
        DeclareLaunchArgument('sonar', default_value='true',
                              description='false if the HC-SR04 is not running (robot.launch.py sensors:=false)'),
        DeclareLaunchArgument('servos', default_value='true',
                              description='false without robot.launch.py (no servos and no locomotion)'),
        DeclareLaunchArgument('behavior', default_value='vision',
                              description='vision (camera required), simple or none (no camera)'),
        DeclareLaunchArgument('log_level', default_value='info'),
        Node(package='stair_climber_leds', executable='status_leds', name='status_leds', output='screen',
             parameters=[params, {
                 'require_sonar': as_bool(["'", sonar, "' == 'true'"]),
                 'require_servos': as_bool(["'", servos, "' == 'true'"]),
                 'require_locomotion': as_bool(["'", servos, "' == 'true'"]),
                 'require_vision': as_bool(["'", behavior, "' == 'vision'"]),
             }],
             arguments=['--ros-args', '--log-level', LaunchConfiguration('log_level')]),
    ])
