"""Servo calibration of the real robot (runs on the Raspberry Pi, with a screen or VNC).

Starts ros2_control with the PCA9685 in calibration mode (no offsets or inversion: the joint command is the raw servo
angle, every servo starts at 90 deg) and the servo_calibration GUI. The GUI goes joint by joint: mount the horn at
90 deg, check the direction, fine-tune the offset and check the travel between the URDF limits. At the end it writes
offset_rad and inverted in servo_config.

Put the robot on a stand with the legs in the air before starting: the servos move on their own.

  ros2 launch stair_climber_bringup servo_calibration.launch.py [dry_run:=true] [servo_config:=<yaml>]
"""
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import Node
from launch_ros.substitutions import FindPackageShare


def generate_launch_description():
    bringup = FindPackageShare('stair_climber_bringup')
    return LaunchDescription([
        DeclareLaunchArgument('dry_run', default_value='false', description='true: no I2C (test the GUI on a PC)'),
        DeclareLaunchArgument('servo_config', default_value=PathJoinSubstitution([
            FindPackageShare('stair_climber_description'), 'config', 'servos.yaml'])),
        IncludeLaunchDescription(
            PythonLaunchDescriptionSource(PathJoinSubstitution([bringup, 'launch', 'robot.launch.py'])),
            launch_arguments={'dry_run': LaunchConfiguration('dry_run'),
                              'servo_config': LaunchConfiguration('servo_config'),
                              'calibration_mode': 'true', 'controller': 'legs_position_controller',
                              'locomotion': 'false', 'sensors': 'false'}.items()),
        Node(package='stair_climber_bringup', executable='servo_calibration', output='screen',
             parameters=[{'servo_config': LaunchConfiguration('servo_config'),
                          'images_dir': PathJoinSubstitution([bringup, 'calibration', 'images'])}]),
    ])
