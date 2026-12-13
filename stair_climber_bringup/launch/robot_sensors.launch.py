"""Real sensors of Calleja (Raspberry Pi 3B). Publishes the same topics as the simulation:

- /camera/image_raw, /camera/camera_info (frame camera_optical_frame): camera_ros, Raspberry Pi Camera v1.3.
- /front_distance (sensor_msgs/Range, frame ultrasonic_link): HC-SR04 driver (stair_climber_sensors, hc_sr04).

In simulation the same topics come from Gazebo + stair_climber_sim_sensors (simulation.launch.py), so the
high-level nodes do not change. Needs camera_ros and stair_climber_sensors installed on the robot.
"""
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription
from launch.conditions import IfCondition
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import Node
from launch_ros.substitutions import FindPackageShare


def generate_launch_description():
    camera_info = PathJoinSubstitution(
        [FindPackageShare('stair_climber_bringup'), 'config', 'camera_info', 'rpi_camera_v13.yaml'])
    return LaunchDescription([
        DeclareLaunchArgument('camera', default_value='true', description='Start the camera driver (camera_ros)'),
        DeclareLaunchArgument('ultrasonic', default_value='true', description='Start the HC-SR04 driver'),
        DeclareLaunchArgument('camera_info_url', default_value=['file://', camera_info],
                              description='Camera calibration (default: nominal datasheet values)'),
        Node(package='camera_ros', executable='camera_node', name='camera', output='screen',
             condition=IfCondition(LaunchConfiguration('camera')),
             parameters=[{
                 'camera': 0,
                 'width': 640,
                 'height': 480,
                 # 2x2 binned mode of the OV5647: full field of view. Without it libcamera may pick a cropped mode
                 # and the intrinsics would no longer match the simulation.
                 'sensor_mode': '1296:972',
                 'frame_id': 'camera_optical_frame',
                 'camera_info_url': LaunchConfiguration('camera_info_url'),
             }]),
        IncludeLaunchDescription(
            PythonLaunchDescriptionSource(PathJoinSubstitution(
                [FindPackageShare('stair_climber_sensors'), 'launch', 'hc_sr04.launch.py'])),
            condition=IfCondition(LaunchConfiguration('ultrasonic'))),
    ])
