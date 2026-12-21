"""Servo calibration from the laptop with an Arduino Mega instead of the Raspberry Pi (no ROS 2 on the robot side).

  laptop (servo_calibration GUI) --USB serial--> Arduino Mega (arduino/calleja_pca9685_slave) --I2C--> PCA9685

Flash arduino/calleja_pca9685_slave first. Wiring: docs/cableado/arduino_mega_calibration.pdf. The GUI converts each
servo angle to a pulse with servo_config (same mapping as lsrc_hardware), so the offsets it saves are valid on the
Raspberry with the same PCA9685 board and servos. The YAML is written on the laptop: commit it to the repo.

Put the robot on a stand with the legs in the air before starting: the servos move on their own.

  ros2 launch stair_climber_bringup servo_calibration_arduino.launch.py [port:=/dev/ttyUSB0] [servo_config:=<yaml>]
"""
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import Node
from launch_ros.substitutions import FindPackageShare


def generate_launch_description():
    bringup = FindPackageShare('stair_climber_bringup')
    return LaunchDescription([
        DeclareLaunchArgument('port', default_value='/dev/ttyUSB0',
                              description='Serial port of the Arduino Mega (clones with CH340: ttyUSB0; '
                                          'originals: ttyACM0)'),
        DeclareLaunchArgument('servo_config', default_value=PathJoinSubstitution([
            FindPackageShare('stair_climber_description'), 'config', 'servos.yaml'])),
        Node(package='stair_climber_bringup', executable='servo_calibration', output='screen',
             parameters=[{'servo_config': LaunchConfiguration('servo_config'),
                          'serial_port': LaunchConfiguration('port'),
                          'images_dir': PathJoinSubstitution([bringup, 'calibration', 'images'])}]),
    ])
