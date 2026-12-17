"""Launch the Calleja vision node (stairs angle + obstacle bearing).

real_robot:=true loads config/vision_robot_real.yaml on top of the parameters: the rest posture measured on the
real robot (vision.yaml has the Gazebo postures).
"""

import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration, PythonExpression
from launch_ros.actions import Node


def generate_launch_description():
    config_dir = os.path.join(get_package_share_directory('stair_climber_vision'), 'config')
    default_params = os.path.join(config_dir, 'vision.yaml')
    # Real robot: measured posture on top; simulation: vision.yaml again (no change)
    posture = PythonExpression(["'", os.path.join(config_dir, 'vision_robot_real.yaml'), "' if '",
                                LaunchConfiguration('real_robot'), "' == 'true' else '", default_params, "'"])
    return LaunchDescription([
        DeclareLaunchArgument('params_file', default_value=default_params,
                              description='YAML with the node parameters'),
        DeclareLaunchArgument('use_sim_time', default_value='false'),
        DeclareLaunchArgument('real_robot', default_value='false',
                              description='true: rest posture measured on the real robot (vision_robot_real.yaml)'),
        Node(
            package='stair_climber_vision',
            executable='stair_vision_node',
            name='stair_vision_node',
            output='screen',
            parameters=[LaunchConfiguration('params_file'), posture,
                        {'use_sim_time': LaunchConfiguration('use_sim_time')}],
        ),
    ])
