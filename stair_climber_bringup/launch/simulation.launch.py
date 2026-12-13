"""Full simulation: Gazebo + robot + controllers + locomotion (crawl).

Arguments are forwarded to robot_gazebo.launch.py. locomotion:=false starts only Gazebo and the controllers.
sensors:=false does not start the simulated sensor nodes (stair_climber_sim_sensors).
"""
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription
from launch.conditions import IfCondition
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from launch_ros.substitutions import FindPackageShare


def generate_launch_description():
    launch_dir = PathJoinSubstitution([FindPackageShare('stair_climber_bringup'), 'launch'])
    return LaunchDescription([
        DeclareLaunchArgument('locomotion', default_value='true',
                              description='Start the crawl locomotion (stair_climber_locomotion)'),
        DeclareLaunchArgument('sensors', default_value='true',
                              description='Start the simulated sensor nodes (HC-SR04 -> /front_distance)'),
        IncludeLaunchDescription(PythonLaunchDescriptionSource(
            PathJoinSubstitution([launch_dir, 'robot_gazebo.launch.py']))),
        IncludeLaunchDescription(PythonLaunchDescriptionSource(
            PathJoinSubstitution([launch_dir, 'robot_controllers.launch.py']))),
        IncludeLaunchDescription(
            PythonLaunchDescriptionSource(PathJoinSubstitution([
                FindPackageShare('stair_climber_locomotion'), 'launch',
                'stair_climber_locomotion.launch.py'])),
            launch_arguments={'use_sim_time': 'true'}.items(),
            condition=IfCondition(LaunchConfiguration('locomotion'))),
        IncludeLaunchDescription(
            PythonLaunchDescriptionSource(PathJoinSubstitution([
                FindPackageShare('stair_climber_sim_sensors'), 'launch', 'sim_sensors.launch.py'])),
            launch_arguments={'use_sim_time': 'true'}.items(),
            condition=IfCondition(LaunchConfiguration('sensors'))),
    ])
