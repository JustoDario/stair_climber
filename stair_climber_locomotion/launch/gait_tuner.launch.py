"""Tune the crawl gait live: gait_tuner + KT, INSTEAD of the normal locomotion (do not run both).

On the real robot this is started by `calleja tune` (robot.launch.py gait_tuning:=true). On your computer, the GUI:
  ros2 launch stair_climber_locomotion gait_tuner_gui.launch.py

Arguments:
  gait          real (default): starts from config/stair_climber_gait_real.yaml and "Guardar" overwrites it.
                sim: starts from the simulation gait (stair_climber_locomotion.yaml) and saves nothing to disk
                unless output_file is given (to try the tuner in Gazebo).
  output_file   Overrides where "Guardar" writes the gait.
  use_sim_time  true in Gazebo.
"""
import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription, OpaqueFunction
from launch.substitutions import LaunchConfiguration


def include(context):
    share = get_package_share_directory('stair_climber_locomotion')
    lsrc = get_package_share_directory('lsrc_mov_control')
    gait = LaunchConfiguration('gait').perform(context)
    if gait not in ('sim', 'real'):
        raise RuntimeError(f"gait:={gait}: use sim or real")
    real = os.path.realpath(os.path.join(share, 'config', 'stair_climber_gait_real.yaml'))
    gait_file = real if gait == 'real' else ''
    output = LaunchConfiguration('output_file').perform(context) or gait_file
    return [IncludeLaunchDescription(
        os.path.join(lsrc, 'launch', 'lsrc_gait_tuner.launch.py'),
        launch_arguments={
            'robot_name': LaunchConfiguration('robot_name'),
            'params_file': os.path.join(share, 'config', 'stair_climber_locomotion.yaml'),
            'gait_file': gait_file,
            'output_file': output,
            'use_sim_time': LaunchConfiguration('use_sim_time'),
            'log_level': LaunchConfiguration('log_level'),
        }.items())]


def generate_launch_description():
    return LaunchDescription([
        DeclareLaunchArgument('robot_name', default_value='stair_climber'),
        DeclareLaunchArgument('gait', default_value='real', description='real or sim'),
        DeclareLaunchArgument('output_file', default_value=''),
        DeclareLaunchArgument('use_sim_time', default_value='false'),
        DeclareLaunchArgument('log_level', default_value='info'),
        OpaqueFunction(function=include),
    ])
