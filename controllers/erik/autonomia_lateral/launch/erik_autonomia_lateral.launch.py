"""erik/autonomia_lateral (autonomia): locomoción con el robot del repo + el gait (lateral) y los emotes de esta
carpeta, y el nodo que rodea el tubo de lado y sube. Con vision:=true lanza también stair_climber_vision (solo hace
falta con side:=auto, que hoy no funciona: a 10 cm el tubo llena la imagen)."""
import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription
from launch.conditions import IfCondition
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    loco = get_package_share_directory('stair_climber_locomotion')
    lsrc = get_package_share_directory('lsrc_mov_control')
    vision = get_package_share_directory('stair_climber_vision')
    mine = os.path.join(get_package_share_directory('stair_climber_controllers'), 'erik', 'autonomia_lateral')
    use_sim_time = LaunchConfiguration('use_sim_time')
    args = {  # nombre: valor por defecto (parámetros del nodo)
        'climb_emote': 'erik_climb_b', 'approach_speed': '1.0', 'stop_distance_m': '0.035', 'push_s': '1.0',
        'turn_after_climb_s': '2.5', 'side': 'right', 'default_side': 'right', 'clearance_m': '0.37',
        'side_cmd': '1.0', 'side_speed_mps': '0.015', 'side_turn_s_per_m': '9.0',
    }
    return LaunchDescription([
        DeclareLaunchArgument('use_sim_time', default_value='false'),
        DeclareLaunchArgument('vision', default_value='false'),
        *[DeclareLaunchArgument(k, default_value=v) for k, v in args.items()],
        IncludeLaunchDescription(
            os.path.join(lsrc, 'launch', 'lsrc_movement.launch.py'),
            launch_arguments={
                'robot_name': 'stair_climber',
                'params_file': os.path.join(loco, 'config', 'stair_climber_locomotion.yaml'),  # el robot: no se cambia
                'gait_file': os.path.join(mine, 'config', 'gait.yaml'),
                'emotes_file': os.path.join(mine, 'config', 'emotes.yaml'),
                'use_sim_time': use_sim_time,
            }.items()),
        IncludeLaunchDescription(
            os.path.join(vision, 'launch', 'vision.launch.py'),
            launch_arguments={'use_sim_time': use_sim_time}.items(),
            condition=IfCondition(LaunchConfiguration('vision'))),
        Node(package='stair_climber_controllers', executable='erik_autonomia_lateral_autonomy', output='screen',
             parameters=[{'use_sim_time': use_sim_time,
                          **{k: LaunchConfiguration(k) for k in args}}]),
    ])
