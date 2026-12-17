"""robot_supervisor: general state of Calleja on /diagnostics and /robot_status."""
import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration, PythonExpression
from launch_ros.actions import Node


def generate_launch_description():
    params = os.path.join(get_package_share_directory('stair_climber_supervisor'), 'config',
                          'robot_supervisor.yaml')
    sonar, servos, behavior = (LaunchConfiguration(n) for n in ('sonar', 'servos', 'behavior'))
    is_true = lambda arg: PythonExpression(["'", arg, "' == 'true'"])  # noqa: E731
    return LaunchDescription([
        DeclareLaunchArgument('sonar', default_value='true',
                              description='false if the HC-SR04 is not running (robot.launch.py sensors:=false)'),
        DeclareLaunchArgument('servos', default_value='true',
                              description='false without robot.launch.py (no servos and no locomotion)'),
        DeclareLaunchArgument('behavior', default_value='vision',
                              description='vision (camera required), simple or none (no camera)'),
        DeclareLaunchArgument('run_dir', default_value='',
                              description='/run/calleja: what is required comes from the calleja launcher '
                                          '(service calleja-status); then sonar, servos and behavior are ignored'),
        DeclareLaunchArgument('log_level', default_value='info'),
        Node(package='stair_climber_supervisor', executable='robot_supervisor', name='robot_supervisor',
             output='screen',
             parameters=[params, {
                 'require_sonar': is_true(sonar),
                 'require_servos': is_true(servos),
                 'require_locomotion': is_true(servos),
                 'require_camera': PythonExpression(["'", behavior, "' == 'vision'"]),
                 'run_dir': LaunchConfiguration('run_dir'),
             }],
             arguments=['--ros-args', '--log-level', LaunchConfiguration('log_level')]),
    ])
