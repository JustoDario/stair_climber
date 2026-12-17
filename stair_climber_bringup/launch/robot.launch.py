"""Real robot (Raspberry Pi): robot description, ros2_control with the PCA9685 servos (lsrc_hardware), the same
controllers as in simulation, the crawl locomotion and the sensors.

Arguments:
  dry_run:=true          no I2C: the hardware interface only logs the pulses (to test on a PC)
  servo_config:=<yaml>   wiring, pulses and calibration (default: stair_climber_description/config/servos.yaml)
  pulse_mode:=true       joint command = pulse in us, clamped to 300-2700, start at 1500 (servo post-calibration)
  calibration_mode:=true ignore the calibration and start every servo at 90 deg (used by servo_calibration.launch.py)
  controller:=<name>     leg controller to start: legs_controller (default) or legs_position_controller
  locomotion:=false      only ros2_control and the controllers
  gait_tuning:=true      gait_tuner + KT instead of the crawl locomotion, to tune the gait live from the GUI on the
                         computer (stair_climber_locomotion gait_tuner_gui.launch.py). Started by `calleja tune`.
  climb_tuning:=true     climb_tuner + KT instead of the crawl locomotion, to tune the stair climb phase by phase from
                         the GUI on the computer (stair_climber_climb_tuner_gui). Started by `calleja climb`.
  sensors:=false         do not start the camera and HC-SR04 drivers (robot_sensors.launch.py)
"""
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription
from launch.conditions import IfCondition
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import Command, FindExecutable, LaunchConfiguration, PathJoinSubstitution, PythonExpression
from launch_ros.actions import Node
from launch_ros.descriptions import ParameterValue
from launch_ros.substitutions import FindPackageShare


def spawner(controller):
    return Node(package='controller_manager', executable='spawner', output='screen',
                arguments=[controller, '--controller-manager', '/controller_manager',
                           '--controller-manager-timeout', '60'])


def generate_launch_description():
    description = FindPackageShare('stair_climber_description')
    robot_description = ParameterValue(Command([
        PathJoinSubstitution([FindExecutable(name='xacro')]), ' ',
        PathJoinSubstitution([description, 'robots', 'stair_climber.urdf.xacro']), ' ',
        'hardware:=real ',
        'servo_config:=', LaunchConfiguration('servo_config'), ' ',
        'calibration_mode:=', LaunchConfiguration('calibration_mode'), ' ',
        'pulse_mode:=', LaunchConfiguration('pulse_mode'), ' ',
        'dry_run:=', LaunchConfiguration('dry_run'),
    ]), value_type=str)
    return LaunchDescription([
        DeclareLaunchArgument('dry_run', default_value='false', description='true: no I2C, only log the pulses'),
        DeclareLaunchArgument('servo_config',
                              default_value=PathJoinSubstitution([description, 'config', 'servos.yaml'])),
        DeclareLaunchArgument('pulse_mode', default_value='false',
                              description='true: the joint command is the pulse in us (300-2700), every servo starts '
                                          'at 1500 us (used by servo_post_calibration.launch.py)'),
        DeclareLaunchArgument('calibration_mode', default_value='false',
                              description='true: no offsets/inversion, every servo starts at 90 deg'),
        DeclareLaunchArgument('controller', default_value='legs_controller',
                              description='legs_controller (trajectories, locomotion) or legs_position_controller'),
        DeclareLaunchArgument('locomotion', default_value='true'),
        DeclareLaunchArgument('gait_tuning', default_value='false',
                              description='true: gait_tuner instead of the normal locomotion (calleja tune)'),
        DeclareLaunchArgument('climb_tuning', default_value='false',
                              description='true: climb_tuner instead of the normal locomotion (calleja climb)'),
        DeclareLaunchArgument('sensors', default_value='true'),
        Node(package='robot_state_publisher', executable='robot_state_publisher', output='screen',
             parameters=[{'robot_description': robot_description}]),
        # The controller_manager takes the robot description from /robot_description (robot_state_publisher).
        Node(package='controller_manager', executable='ros2_control_node', output='screen',
             parameters=[PathJoinSubstitution([description, 'config', 'stair_climber_controllers_real.yaml'])]),
        spawner('joint_state_broadcaster'),
        spawner(LaunchConfiguration('controller')),
        # pulse_mode (servo post-calibration): the GUI on the laptop reaches the servos only through this watchdog,
        # which sends every servo to 1500 us if the GUI stops publishing (closed, crashed or Wi-Fi lost).
        Node(package='stair_climber_bringup', executable='pulse_watchdog', output='screen',
             condition=IfCondition(LaunchConfiguration('pulse_mode'))),
        IncludeLaunchDescription(
            PythonLaunchDescriptionSource(PathJoinSubstitution([
                FindPackageShare('stair_climber_locomotion'), 'launch', 'stair_climber_locomotion.launch.py'])),
            launch_arguments={'use_sim_time': 'false', 'gait': 'real'}.items(),
            condition=IfCondition(PythonExpression([
                "'", LaunchConfiguration('locomotion'), "' == 'true' and '", LaunchConfiguration('gait_tuning'),
                "' != 'true' and '", LaunchConfiguration('climb_tuning'), "' != 'true'"]))),
        IncludeLaunchDescription(
            PythonLaunchDescriptionSource(PathJoinSubstitution([
                FindPackageShare('stair_climber_locomotion'), 'launch', 'gait_tuner.launch.py'])),
            launch_arguments={'use_sim_time': 'false', 'gait': 'real'}.items(),
            condition=IfCondition(LaunchConfiguration('gait_tuning'))),
        IncludeLaunchDescription(
            PythonLaunchDescriptionSource(PathJoinSubstitution([
                FindPackageShare('stair_climber_locomotion'), 'launch', 'climb_tuner.launch.py'])),
            launch_arguments={'use_sim_time': 'false', 'recipe': 'real'}.items(),
            condition=IfCondition(LaunchConfiguration('climb_tuning'))),
        IncludeLaunchDescription(
            PythonLaunchDescriptionSource(PathJoinSubstitution([
                FindPackageShare('stair_climber_bringup'), 'launch', 'robot_sensors.launch.py'])),
            condition=IfCondition(LaunchConfiguration('sensors'))),
    ])
