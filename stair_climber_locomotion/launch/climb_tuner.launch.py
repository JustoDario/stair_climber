"""Calibrate the stair climb phase by phase: climb_tuner + KT, INSTEAD of the normal locomotion (do not run both).

On the real robot this is started by `calleja climb` (robot.launch.py climb_tuning:=true). On your computer, the GUI:
  ros2 launch stair_climber_climb_tuner_gui climb_tuner_gui.launch.py robot_ip:=<IP de la Pi>

Arguments:
  recipe        real (default): starts from config/climb_178_real.yaml (if it exists) and saves there; "Guardar"
                also writes the emote climb_178_real into config/stair_climber_emotes.yaml.
                sim: starts from the defaults (= climb_178) and saves nothing unless recipe_file/emotes_file are given.
  recipe_file, emotes_file, log_file   Override where the recipe, the emote and the attempt notes are written.
  use_sim_time  true in Gazebo.
"""
import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, OpaqueFunction
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def nodes(context):
    share = get_package_share_directory('stair_climber_locomotion')
    params = os.path.join(share, 'config', 'stair_climber_locomotion.yaml')
    # With --symlink-install the installed config files are links to the repo: write to the repo.
    emotes = os.path.realpath(os.path.join(share, 'config', 'stair_climber_emotes.yaml'))
    src_cfg = os.path.dirname(emotes)
    recipe = LaunchConfiguration('recipe').perform(context)
    if recipe not in ('sim', 'real'):
        raise RuntimeError(f'recipe:={recipe}: use sim or real')
    real_recipe = os.path.join(src_cfg, 'climb_178_real.yaml')
    real = recipe == 'real'
    files = {
        'recipe_file': real_recipe if real else '',
        'emotes_file': emotes if real else '',
        'log_file': os.path.join(src_cfg, 'climb_178_real_intentos.yaml') if real else '',
    }
    for k in files:
        files[k] = LaunchConfiguration(k).perform(context) or files[k]
    sim_time = {'use_sim_time': LaunchConfiguration('use_sim_time').perform(context) == 'true'}
    tuner = [params]
    if real and os.path.exists(real_recipe):
        tuner.append(real_recipe)
    tuner += [files, sim_time]
    name = LaunchConfiguration('robot_name').perform(context)
    log = ['--ros-args', '--log-level', LaunchConfiguration('log_level').perform(context)]
    return [
        Node(package='stair_climber_locomotion', executable='climb_tuner', name='climb_tuner', namespace=name,
             parameters=tuner, arguments=log, output='screen'),
        Node(package='lsrc_mov_control', executable='kinematic_translator', name='kinematic_translator',
             namespace=name, parameters=[params, sim_time], arguments=log, output='screen'),
    ]


def generate_launch_description():
    return LaunchDescription([
        DeclareLaunchArgument('robot_name', default_value='stair_climber'),
        DeclareLaunchArgument('recipe', default_value='real', description='real or sim'),
        DeclareLaunchArgument('recipe_file', default_value=''),
        DeclareLaunchArgument('emotes_file', default_value=''),
        DeclareLaunchArgument('log_file', default_value=''),
        DeclareLaunchArgument('use_sim_time', default_value='false'),
        DeclareLaunchArgument('log_level', default_value='info'),
        OpaqueFunction(function=nodes),
    ])
