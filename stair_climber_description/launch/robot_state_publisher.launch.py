"""Publish the robot description and TF. Optionally open joint_state_publisher_gui and RViz."""
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.conditions import IfCondition
from launch.substitutions import Command, FindExecutable, LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import Node
from launch_ros.descriptions import ParameterValue
from launch_ros.substitutions import FindPackageShare


def generate_launch_description():
    pkg_share = FindPackageShare('stair_climber_description')
    use_sim_time = LaunchConfiguration('use_sim_time')
    jsp_gui = LaunchConfiguration('jsp_gui')
    rviz = LaunchConfiguration('rviz')

    robot_description = ParameterValue(Command([
        PathJoinSubstitution([FindExecutable(name='xacro')]), ' ',
        PathJoinSubstitution([pkg_share, 'robots', 'stair_climber.urdf.xacro']), ' ',
        'use_casters:=', LaunchConfiguration('use_casters'), ' ',
        'servo_effort:=', LaunchConfiguration('servo_effort'), ' ',
        'front_ballast_kg:=', LaunchConfiguration('front_ballast_kg'), ' ',
        'foot:=', LaunchConfiguration('foot'),
    ]), value_type=str)

    return LaunchDescription([
        DeclareLaunchArgument('use_sim_time', default_value='false'),
        DeclareLaunchArgument('jsp_gui', default_value='true',
                              description='Open joint_state_publisher_gui to move the joints'),
        DeclareLaunchArgument('rviz', default_value='true'),
        DeclareLaunchArgument('use_casters', default_value='false'),
        DeclareLaunchArgument('front_ballast_kg', default_value='0.0',
                              description='Extra mass (kg) against the inner front wall of the head'),
        DeclareLaunchArgument('foot', default_value='normal',
                              description='TPU sock on the long tibia: normal (foot.stl) or large (foot2.stl, +10 mm)'),
        DeclareLaunchArgument('servo_effort', default_value='0.268',
                              description='Servo torque limit (N m) in the URDF joint limits'),
        Node(
            package='robot_state_publisher',
            executable='robot_state_publisher',
            output='screen',
            parameters=[{
                'use_sim_time': use_sim_time,
                'robot_description': robot_description,
                'publish_frequency': 100.0,
            }],
        ),
        Node(
            package='joint_state_publisher_gui',
            executable='joint_state_publisher_gui',
            condition=IfCondition(jsp_gui),
        ),
        Node(
            package='rviz2',
            executable='rviz2',
            arguments=['-d', PathJoinSubstitution([pkg_share, 'rviz', 'robot.rviz'])],
            parameters=[{'use_sim_time': use_sim_time}],
            condition=IfCondition(rviz),
            output='log',
        ),
    ])
