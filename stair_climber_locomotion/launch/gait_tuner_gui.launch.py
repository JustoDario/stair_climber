"""GUI of the gait tuner, on your computer (the robot runs `calleja tune`).

It sets the ROS 2 network of the robot for the GUI only (domain 42, discovery by IP), so it works from a terminal
with your usual ROS environment:
  ros2 launch stair_climber_locomotion gait_tuner_gui.launch.py robot_ip:=<Tailscale IP of the Pi>

Arguments:
  robot_ip    IP of the robot (ROS_STATIC_PEERS). Needed when multicast does not reach it (other Wi-Fi band,
              Tailscale). Empty: multicast discovery only. The robot must also know this computer's IP
              (CALLEJA_PEERS in /etc/calleja.env).
  domain_id   ROS_DOMAIN_ID of the robot (42).
  gait        real (default): "Guardar" also writes config/stair_climber_gait_real.yaml of this computer's
              repository (the same file the robot writes). sim: writes nothing here.
"""
import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, OpaqueFunction, SetEnvironmentVariable, UnsetEnvironmentVariable
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def gui(context):
    share = get_package_share_directory('stair_climber_locomotion')
    gait = LaunchConfiguration('gait').perform(context)
    local = os.path.realpath(os.path.join(share, 'config', 'stair_climber_gait_real.yaml')) if gait == 'real' else ''
    actions = [
        UnsetEnvironmentVariable('ROS_LOCALHOST_ONLY'),
        SetEnvironmentVariable('ROS_DOMAIN_ID', LaunchConfiguration('domain_id')),
        SetEnvironmentVariable('ROS_AUTOMATIC_DISCOVERY_RANGE', 'SUBNET'),
    ]
    ip = LaunchConfiguration('robot_ip').perform(context)
    if ip:
        actions.append(SetEnvironmentVariable('ROS_STATIC_PEERS', ip))
    actions.append(Node(
        package='lsrc_gait_tuner_gui', executable='gait_tuner_gui', name='gait_tuner_gui', output='screen',
        parameters=[{'robot_name': LaunchConfiguration('robot_name').perform(context), 'local_output_file': local}]))
    return actions


def generate_launch_description():
    return LaunchDescription([
        DeclareLaunchArgument('robot_name', default_value='stair_climber'),
        DeclareLaunchArgument('robot_ip', default_value=''),
        DeclareLaunchArgument('domain_id', default_value='42'),
        DeclareLaunchArgument('gait', default_value='real', description='real or sim'),
        OpaqueFunction(function=gui),
    ])
