"""Status of the Pi on the LEDs, always on: robot_supervisor (with the mode of the calleja launcher) + status_leds.

Started at boot by the systemd service calleja-status (stair_climber_bringup/robot/), not by hand. What is
required (sonar, servos, locomotion, camera) comes from /run/calleja (calleja start|tune|climb|calib|stop|build),
so it runs the same with the robot stopped, running in any mode, fallen or while compiling.

Arguments:
  run_dir   folder of the calleja launcher (/run/calleja)
  leds      false: only the supervisor (e.g. to test on a PC without GPIO)
"""
import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription
from launch.conditions import IfCondition
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import LaunchConfiguration


def generate_launch_description():
    def launch(pkg, name):
        return PythonLaunchDescriptionSource(os.path.join(get_package_share_directory(pkg), 'launch', name))

    return LaunchDescription([
        DeclareLaunchArgument('run_dir', default_value='/run/calleja'),
        DeclareLaunchArgument('leds', default_value='true'),
        IncludeLaunchDescription(launch('stair_climber_supervisor', 'robot_supervisor.launch.py'),
                                 launch_arguments={'run_dir': LaunchConfiguration('run_dir')}.items()),
        IncludeLaunchDescription(launch('stair_climber_leds', 'status_leds.launch.py'),
                                 condition=IfCondition(LaunchConfiguration('leds'))),
    ])
