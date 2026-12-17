"""Servo post-calibration of the real robot: measured range of every servo (and the URDF limits that follow from it)
and fine tuning with both feet at the same position. See "Post-calibración de los servos" in the README.

The robot runs ros2_control in pulse_mode (the command is the pulse in us, 300-2700) with legs_position_controller and
pulse_watchdog; the GUI, the digital twin (URDF) and RViz run on the laptop. Put the robot on a stand first.

  # On the robot (Raspberry Pi):
  calleja calib
  # On the laptop (same ROS_DOMAIN_ID, ROS_STATIC_PEERS = IP of the Pi): GUI + twin + RViz. Writes servo_ranges.yaml
  # of the laptop's workspace; then copy it to the robot.
  ros2 launch stair_climber_bringup servo_post_calibration.launch.py robot:=false

  # Everything on this computer, without the robot: dry-run hardware + a fake robot with invented servo errors (grey
  # in RViz) to try the procedure. Saves into a copy in /tmp unless servo_ranges:= says otherwise.
  ros2 launch stair_climber_bringup servo_post_calibration.launch.py fake:=true

Args: robot:=true|false (start the pulse_mode robot here), gui:=true|false, fake:=true|false, dry_run:= (default:
true with fake), servo_ranges:=<yaml written by the GUI>, servo_config:=<servos.yaml>.
"""
import os
import shutil

from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription, OpaqueFunction
from launch.conditions import IfCondition
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import Command, FindExecutable, LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import Node
from launch_ros.descriptions import ParameterValue
from launch_ros.substitutions import FindPackageShare
from ament_index_python.packages import get_package_share_directory


def setup(context):
    fake = LaunchConfiguration('fake').perform(context) == 'true'
    description = get_package_share_directory('stair_climber_description')
    bringup = get_package_share_directory('stair_climber_bringup')
    ranges = LaunchConfiguration('servo_ranges').perform(context)
    if not ranges:
        ranges = os.path.join(description, 'config', 'servo_ranges.yaml')
        if fake:  # never overwrite the real calibration with the results of a test
            tmp = '/tmp/calleja_servo_ranges_fake.yaml'
            shutil.copyfile(ranges, tmp)
            ranges = tmp
    servo_config = LaunchConfiguration('servo_config').perform(context) or \
        os.path.join(description, 'config', 'servos.yaml')
    dry_run = LaunchConfiguration('dry_run').perform(context) or ('true' if fake else 'false')
    xacro_file = os.path.join(description, 'robots', 'stair_climber.urdf.xacro')
    twin_description = ParameterValue(Command([FindExecutable(name='xacro'), ' ', xacro_file,
                                               ' use_ros2_control:=false servo_ranges:=', ranges]), value_type=str)
    joints = ['left_hip_joint', 'left_femur_joint', 'left_tibia_joint',
              'right_hip_joint', 'right_femur_joint', 'right_tibia_joint']
    actions = [
        IncludeLaunchDescription(
            PythonLaunchDescriptionSource(os.path.join(bringup, 'launch', 'robot.launch.py')),
            launch_arguments={'pulse_mode': 'true', 'controller': 'legs_position_controller', 'locomotion': 'false',
                              'sensors': 'false', 'dry_run': dry_run, 'servo_config': servo_config}.items(),
            condition=IfCondition(LaunchConfiguration('robot'))),
    ]
    gui = LaunchConfiguration('gui').perform(context) == 'true'
    if gui:
        actions += [
            Node(package='stair_climber_bringup', executable='servo_post_calibration', output='screen',
                 parameters=[{
                     'servo_ranges': ranges,
                     'servo_config': servo_config,
                     'poses_file': os.path.join(bringup, 'calibration', 'fine_poses.yaml'),
                     'locomotion_params': os.path.join(get_package_share_directory('stair_climber_locomotion'),
                                                       'config', 'stair_climber_locomotion.yaml'),
                 }]),
            # Digital twin: the URDF moved by the GUI (/twin/joint_states), frames twin/...
            Node(package='robot_state_publisher', executable='robot_state_publisher', namespace='twin',
                 parameters=[{'robot_description': twin_description, 'frame_prefix': 'twin/'}]),
            Node(package='rviz2', executable='rviz2', output='log',
                 arguments=['-d', os.path.join(bringup, 'rviz', 'servo_post_calibration.rviz')]),
        ]
    if fake:
        actions += [
            Node(package='stair_climber_bringup', executable='fake_servo_robot', output='screen',
                 parameters=[{'truth_file': os.path.join(bringup, 'calibration', 'fake_robot_truth.yaml'),
                              'joints': joints}]),
            Node(package='robot_state_publisher', executable='robot_state_publisher', namespace='fake_robot',
                 parameters=[{'robot_description': ParameterValue(Command([FindExecutable(name='xacro'), ' ',
                                                                           xacro_file, ' use_ros2_control:=false']),
                                                                  value_type=str),
                              'frame_prefix': 'fake_robot/'}]),
            # The fake robot drawn on top of the twin
            Node(package='tf2_ros', executable='static_transform_publisher',
                 arguments=['--frame-id', 'twin/base_link', '--child-frame-id', 'fake_robot/base_link']),
        ]
    return actions


def generate_launch_description():
    return LaunchDescription([
        DeclareLaunchArgument('robot', default_value='true', description='Start the pulse_mode robot here'),
        DeclareLaunchArgument('gui', default_value='true', description='GUI + twin + RViz'),
        DeclareLaunchArgument('fake', default_value='false',
                              description='Fake robot with invented servo errors (test without the robot)'),
        DeclareLaunchArgument('dry_run', default_value='', description='No I2C (default: true with fake:=true)'),
        DeclareLaunchArgument('servo_ranges', default_value='', description='YAML written by the GUI'),
        DeclareLaunchArgument('servo_config', default_value='', description='servos.yaml (wiring, mount calibration)'),
        OpaqueFunction(function=setup),
    ])
