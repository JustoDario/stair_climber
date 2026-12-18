"""GUI of the climb calibrator on your computer, with the digital twin in RViz (the robot runs `calleja climb`).

  ros2 launch stair_climber_climb_tuner_gui climb_tuner_gui.launch.py robot_ip:=<Tailscale IP of the Pi>

It sets the ROS 2 network of the robot for these nodes only (domain 42, discovery by IP), so it works from a terminal
with your usual ROS environment.

Arguments:
  robot_ip    IP of the robot (ROS_STATIC_PEERS). Empty: multicast discovery only. The robot must also know this
              computer's IP (CALLEJA_PEERS in /etc/calleja.env).
  domain_id   ROS_DOMAIN_ID of the robot (42). In Gazebo, the one of the simulation.
  recipe      real (default): "Guardar" also writes config/climb_178_real.yaml and the emote climb_178_real in
              config/stair_climber_emotes.yaml of this computer's repository (the robot writes its own copy).
              sim: writes nothing here.
  rviz        false (default): only the GUI. true: also RViz with the twin (solid: preview of the selected phase) and the
              robot (translucent: what it is sent). Off by default: on the real robot its extra DDS traffic loads the
              Pi 3B enough to delay the controllers.
"""
import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, OpaqueFunction, SetEnvironmentVariable, UnsetEnvironmentVariable
from launch.substitutions import Command, FindExecutable, LaunchConfiguration
from launch_ros.actions import Node
from launch_ros.descriptions import ParameterValue


def nodes(context):
    loco = get_package_share_directory('stair_climber_locomotion')
    description = get_package_share_directory('stair_climber_description')
    share = get_package_share_directory('stair_climber_climb_tuner_gui')
    real = LaunchConfiguration('recipe').perform(context) == 'real'
    # With --symlink-install the installed config files are links to the repository: write there.
    emotes = os.path.realpath(os.path.join(loco, 'config', 'stair_climber_emotes.yaml'))
    xacro_file = os.path.join(description, 'robots', 'stair_climber.urdf.xacro')
    urdf = ParameterValue(Command([FindExecutable(name='xacro'), ' ', xacro_file, ' use_ros2_control:=false']),
                          value_type=str)
    actions = [
        UnsetEnvironmentVariable('ROS_LOCALHOST_ONLY'),
        SetEnvironmentVariable('ROS_DOMAIN_ID', LaunchConfiguration('domain_id')),
        SetEnvironmentVariable('ROS_AUTOMATIC_DISCOVERY_RANGE', 'SUBNET'),
    ]
    ip = LaunchConfiguration('robot_ip').perform(context)
    if ip:
        actions.append(SetEnvironmentVariable('ROS_STATIC_PEERS', ip))
    actions += [
        Node(package='stair_climber_climb_tuner_gui', executable='climb_tuner_gui', output='screen',
             parameters=[os.path.join(loco, 'config', 'stair_climber_locomotion.yaml'), {
                 'robot_name': LaunchConfiguration('robot_name'),
                 'robot_description': urdf,
                 'local_recipe_file': os.path.join(os.path.dirname(emotes), 'climb_178_real.yaml') if real else '',
                 'local_emotes_file': emotes if real else '',
             }]),
        # Digital twin: the URDF moved by the GUI (/twin/joint_states), frames twin/...
        Node(package='robot_state_publisher', executable='robot_state_publisher', namespace='twin',
             parameters=[{'robot_description': urdf, 'frame_prefix': 'twin/'}]),
    ]
    if LaunchConfiguration('rviz').perform(context) == 'true':
        actions += [
            # The robot (its own robot_state_publisher, frames without prefix) drawn on top of the twin.
            Node(package='tf2_ros', executable='static_transform_publisher',
                 arguments=['--frame-id', 'twin/base_link', '--child-frame-id', 'base_link']),
            Node(package='rviz2', executable='rviz2', output='log',
                 arguments=['-d', os.path.join(share, 'rviz', 'climb_tuner.rviz')]),
        ]
    return actions


def generate_launch_description():
    return LaunchDescription([
        DeclareLaunchArgument('robot_name', default_value='stair_climber'),
        DeclareLaunchArgument('robot_ip', default_value=''),
        DeclareLaunchArgument('domain_id', default_value='42'),
        DeclareLaunchArgument('recipe', default_value='real', description='real or sim'),
        DeclareLaunchArgument('rviz', default_value='false'),
        OpaqueFunction(function=nodes),
    ])
