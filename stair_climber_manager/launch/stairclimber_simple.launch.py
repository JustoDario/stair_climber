"""High-level behaviour: stairclimber_simple (approach, avoid the obstacle, find the riser, climb).

Needs the locomotion (/cmd_vel, emotes) and /front_distance: the simulation (stair_climber_bringup
autonomy_simulation.launch.py) or the real robot.
"""
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import Node
from launch_ros.substitutions import FindPackageShare


def generate_launch_description():
    config = PathJoinSubstitution([FindPackageShare('stair_climber_manager'), 'config', 'stairclimber_simple.yaml'])
    return LaunchDescription([
        DeclareLaunchArgument('use_sim_time', default_value='false'),
        DeclareLaunchArgument('avoid_side', default_value='right', description='right | left'),
        Node(package='stair_climber_manager', executable='stairclimber_simple', name='stairclimber_simple',
             output='screen',
             # Contract of docs/estado_robot: the state goes to /calleja/behavior_state (LEDs, log)
             remappings=[('/stairclimber_simple/state', '/calleja/behavior_state')],
             parameters=[config, {'use_sim_time': LaunchConfiguration('use_sim_time'),
                                  'avoid_side': LaunchConfiguration('avoid_side')}]),
    ])
