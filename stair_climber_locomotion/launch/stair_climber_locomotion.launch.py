"""Locomotion of stair_climber (FTG + KT of legged_servo_robot_control).

Arguments:
  gait          sim (default): the gait tuned in Gazebo (stair_climber_locomotion.yaml).
                real: also loads config/stair_climber_gait_real.yaml, the gait tuned on the real robot with
                gait_tuner.launch.py (robot.launch.py uses gait:=real).
  use_sim_time  true in Gazebo.
"""
import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription, OpaqueFunction
from launch.substitutions import LaunchConfiguration


def gait_file(context):
    """YAML of the real-robot gait (resolved to the source file with --symlink-install), or '' in simulation."""
    gait = LaunchConfiguration('gait').perform(context)
    if gait not in ('sim', 'real'):
        raise RuntimeError(f"gait:={gait}: use sim or real")
    if gait == 'sim':
        return ''
    share = get_package_share_directory('stair_climber_locomotion')
    return os.path.realpath(os.path.join(share, 'config', 'stair_climber_gait_real.yaml'))


def include(context):
    share = get_package_share_directory('stair_climber_locomotion')
    lsrc = get_package_share_directory('lsrc_mov_control')
    return [IncludeLaunchDescription(
        os.path.join(lsrc, 'launch', 'lsrc_movement.launch.py'),
        launch_arguments={
            'robot_name': LaunchConfiguration('robot_name'),
            'params_file': os.path.join(share, 'config', 'stair_climber_locomotion.yaml'),
            'gait_file': gait_file(context),
            'emotes_file': os.path.join(share, 'config', 'stair_climber_emotes.yaml'),
            'use_sim_time': LaunchConfiguration('use_sim_time'),
            'log_level': LaunchConfiguration('log_level'),
        }.items())]


def generate_launch_description():
    return LaunchDescription([
        DeclareLaunchArgument('robot_name', default_value='stair_climber'),
        DeclareLaunchArgument('gait', default_value='sim', description='sim or real'),
        DeclareLaunchArgument('use_sim_time', default_value='false'),
        DeclareLaunchArgument('log_level', default_value='info'),
        OpaqueFunction(function=include),
    ])
