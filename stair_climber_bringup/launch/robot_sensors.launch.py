"""Real sensors of Calleja (Raspberry Pi 3B). Publishes the same topics as the simulation:

- /camera/image_raw, /camera/camera_info (frame camera_optical_frame): camera_ros, Raspberry Pi Camera v1.3, at 5 fps.
  The camera is mounted upside down in the head: camera_orientation:=180 (default) turns the image in the sensor
  (horizontal + vertical flip, no CPU cost), so it looks like the one of the simulation.
- /front_distance (sensor_msgs/Range, frame ultrasonic_link): HC-SR04 driver (stair_climber_sensors, hc_sr04).

In simulation the same topics come from Gazebo + stair_climber_sim_sensors (simulation.launch.py), so the
high-level nodes do not change. Needs camera_ros and stair_climber_sensors installed on the robot, and on the
Raspberry Pi the libcamera built there (source ~/libcamera_ws/setup.bash first, see the README: the IPA of
ros-jazzy-libcamera crashes).
"""
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription
from launch.conditions import IfCondition
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue
from launch_ros.substitutions import FindPackageShare


def generate_launch_description():
    camera_info = PathJoinSubstitution(
        [FindPackageShare('stair_climber_bringup'), 'config', 'camera_info', 'rpi_camera_v13.yaml'])
    return LaunchDescription([
        DeclareLaunchArgument('camera', default_value='true', description='Start the camera driver (camera_ros)'),
        DeclareLaunchArgument('ultrasonic', default_value='true', description='Start the HC-SR04 driver'),
        DeclareLaunchArgument('camera_info_url', default_value=['file://', camera_info],
                              description='Camera calibration (default: nominal datasheet values)'),
        DeclareLaunchArgument('camera_orientation', default_value='180',
                              description='Image rotation in the sensor: 0, 90, 180 or 270 degrees. 180: camera '
                                          'mounted upside down (robot, 2026-12-16)'),
        Node(package='camera_ros', executable='camera_node', name='camera', output='screen',
             condition=IfCondition(LaunchConfiguration('camera')),
             parameters=[{
                 'camera': 0,
                 'width': 640,
                 'height': 480,
                 # 2x2 binned mode of the OV5647: full field of view. Without it libcamera may pick a cropped mode
                 # and the intrinsics would no longer match the simulation.
                 'sensor_mode': '1296:972',
                 # 5 fps (µs per frame, min and max). The vision only measures with the robot stopped, every ≈ 2.5 s:
                 # at 30 fps the camera alone took 93 % of a core and the Pi was saturated with the autonomy
                 # (docs/robot_real/recursos_pi, 2026-12-18; with 5 fps: camera 18 %, vision 67 %).
                 'FrameDurationLimits': [200000, 200000],
                 'frame_id': 'camera_optical_frame',
                 'camera_info_url': LaunchConfiguration('camera_info_url'),
                 'orientation': ParameterValue(LaunchConfiguration('camera_orientation'), value_type=int),
             }]),
        IncludeLaunchDescription(
            PythonLaunchDescriptionSource(PathJoinSubstitution(
                [FindPackageShare('stair_climber_sensors'), 'launch', 'hc_sr04.launch.py'])),
            condition=IfCondition(LaunchConfiguration('ultrasonic'))),
    ])
