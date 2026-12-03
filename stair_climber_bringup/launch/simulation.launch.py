"""Full simulation: Gazebo + robot + controllers. Arguments are forwarded to robot_gazebo.launch.py."""
from launch import LaunchDescription
from launch.actions import IncludeLaunchDescription
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import PathJoinSubstitution
from launch_ros.substitutions import FindPackageShare


def generate_launch_description():
    launch_dir = PathJoinSubstitution([FindPackageShare('stair_climber_bringup'), 'launch'])
    return LaunchDescription([
        IncludeLaunchDescription(PythonLaunchDescriptionSource(
            PathJoinSubstitution([launch_dir, 'robot_gazebo.launch.py']))),
        # The spawners wait (up to 60 s) until gz_ros2_control starts the controller_manager.
        IncludeLaunchDescription(PythonLaunchDescriptionSource(
            PathJoinSubstitution([launch_dir, 'robot_controllers.launch.py']))),
    ])
