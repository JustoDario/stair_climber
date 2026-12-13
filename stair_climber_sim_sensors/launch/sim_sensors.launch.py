"""Simulated sensors of Calleja (run together with the Gazebo simulation).

hc_sr04_sim: Gazebo ray grid of the HC-SR04 -> /front_distance (sensor_msgs/Range), like the real driver.
The camera needs no node: the Gazebo bridge already publishes /camera/image_raw and /camera/camera_info.
"""
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import Node
from launch_ros.substitutions import FindPackageShare


def generate_launch_description():
    config = PathJoinSubstitution([FindPackageShare('stair_climber_sim_sensors'), 'config', 'hc_sr04_sim.yaml'])
    return LaunchDescription([
        DeclareLaunchArgument('use_sim_time', default_value='true'),
        Node(package='stair_climber_sim_sensors', executable='hc_sr04_sim', name='hc_sr04_sim', output='screen',
             parameters=[config, {'use_sim_time': LaunchConfiguration('use_sim_time')}]),
    ])
