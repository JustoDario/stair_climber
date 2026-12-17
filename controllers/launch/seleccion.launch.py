"""Lanza el controller seleccionado de una categoría (seleccion.txt): categoria:=subida|autonomia."""
import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription, OpaqueFunction
from launch.substitutions import LaunchConfiguration


def include(context):
    share = get_package_share_directory('stair_climber_controllers')
    category = LaunchConfiguration('categoria').perform(context)
    chosen = None
    with open(os.path.join(share, 'seleccion.txt')) as f:
        for line in f:
            parts = line.split()
            if len(parts) == 2 and parts[0] == category:
                chosen = parts[1]
    if not chosen or chosen == 'ninguno':
        raise RuntimeError(f"seleccion.txt no tiene controller para la categoría '{category}'")
    launch = os.path.join(share, chosen, 'launch', chosen.replace('/', '_') + '.launch.py')
    return [IncludeLaunchDescription(launch, launch_arguments={
        'use_sim_time': LaunchConfiguration('use_sim_time')}.items())]


def generate_launch_description():
    return LaunchDescription([
        DeclareLaunchArgument('categoria', default_value='subida'),
        DeclareLaunchArgument('use_sim_time', default_value='false'),
        OpaqueFunction(function=include),
    ])
