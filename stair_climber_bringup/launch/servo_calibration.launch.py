"""Servo calibration of the real robot.

Starts ros2_control with the PCA9685 in calibration mode (no offsets or inversion: the joint command is the raw servo
angle, every servo starts at 90 deg) and the servo_calibration GUI. The GUI goes joint by joint: mount the horn at
90 deg, check the direction, fine-tune the offset and check the travel between the URDF limits. At the end it writes
offset_rad and inverted in servo_config.

Put the robot on a stand with the legs in the air before starting: the servos move on their own.

The Raspberry runs Ubuntu Server (no desktop). Two ways to see the window:

  # A) Everything on the Pi, window on the laptop through SSH (X11 forwarding). The YAML is saved on the Pi.
  ssh -X <user>@<pi-ip>
  ros2 launch stair_climber_bringup servo_calibration.launch.py

  # B) Hardware on the Pi, GUI on the laptop (same network and ROS_DOMAIN_ID). The YAML is saved on the laptop.
  ros2 launch stair_climber_bringup servo_calibration.launch.py gui:=false     # on the Pi
  ros2 launch stair_climber_bringup servo_calibration.launch.py robot:=false   # on the laptop

Other args: dry_run:=true (no I2C, to test on a PC), servo_config:=<yaml>.
"""
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription
from launch.conditions import IfCondition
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
        DeclareLaunchArgument('robot', default_value='true',
                              description='false: only the GUI (the robot runs on the Raspberry)'),
        DeclareLaunchArgument('gui', default_value='true',
                              description='false: only the robot (the GUI runs on the laptop)'),
        IncludeLaunchDescription(
            condition=IfCondition(LaunchConfiguration('robot')),
            launch_description_source=PythonLaunchDescriptionSource(
                PathJoinSubstitution([bringup, 'launch', 'robot.launch.py'])),
            launch_arguments={'dry_run': LaunchConfiguration('dry_run'),
                              'servo_config': LaunchConfiguration('servo_config'),
                              'calibration_mode': 'true', 'controller': 'legs_position_controller',
                              'locomotion': 'false', 'sensors': 'false'}.items()),
        # QT_X11_NO_MITSHM: Qt over ssh -X cannot use X shared memory (blank window or BadAccess errors)
        Node(condition=IfCondition(LaunchConfiguration('gui')),
             package='stair_climber_bringup', executable='servo_calibration', output='screen',
             additional_env={'QT_X11_NO_MITSHM': '1'},
             parameters=[{'servo_config': LaunchConfiguration('servo_config'),
                          'images_dir': PathJoinSubstitution([bringup, 'calibration', 'images'])}]),
    ])
