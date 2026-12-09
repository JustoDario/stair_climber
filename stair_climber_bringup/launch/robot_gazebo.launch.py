"""Start Gazebo (Harmonic) with a world, publish the robot description and spawn the robot."""
from os import environ, pathsep
from os.path import dirname, join

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription, SetEnvironmentVariable
from launch.conditions import IfCondition
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import Node


def generate_launch_description():
    bringup_share = get_package_share_directory('stair_climber_bringup')
    description_share = get_package_share_directory('stair_climber_description')
    gz_sim_share = get_package_share_directory('ros_gz_sim')

    # Meshes are referenced as package://stair_climber_description/..., which Gazebo resolves
    # through GZ_SIM_RESOURCE_PATH (<install>/share).
    resource_path = dirname(description_share)
    if 'GZ_SIM_RESOURCE_PATH' in environ:
        resource_path += pathsep + environ['GZ_SIM_RESOURCE_PATH']

    world = PathJoinSubstitution([bringup_share, 'worlds',
                                  [LaunchConfiguration('world'), '.sdf']])

    robot_state_publisher = IncludeLaunchDescription(
        PythonLaunchDescriptionSource(
            join(description_share, 'launch', 'robot_state_publisher.launch.py')),
        launch_arguments={'use_sim_time': 'true', 'jsp_gui': 'false', 'rviz': 'false',
                          'use_casters': LaunchConfiguration('use_casters'),
                          'servo_effort': LaunchConfiguration('servo_effort'),
                          'front_ballast_kg': LaunchConfiguration('front_ballast_kg'),
                          'foot': LaunchConfiguration('foot')}.items(),
    )

    gazebo_server = IncludeLaunchDescription(
        PythonLaunchDescriptionSource(join(gz_sim_share, 'launch', 'gz_sim.launch.py')),
        launch_arguments={'gz_args': ['-r -s -v 2 ', world], 'on_exit_shutdown': 'true'}.items(),
    )
    gazebo_client = IncludeLaunchDescription(
        PythonLaunchDescriptionSource(join(gz_sim_share, 'launch', 'gz_sim.launch.py')),
        launch_arguments={'gz_args': '-g -v 2'}.items(),
        condition=IfCondition(LaunchConfiguration('gui')),
    )

    spawn_robot = Node(
        package='ros_gz_sim',
        executable='create',
        output='screen',
        arguments=[
            '-name', 'stair_climber',
            '-topic', 'robot_description',
            '-x', LaunchConfiguration('x'),
            '-y', LaunchConfiguration('y'),
            '-z', LaunchConfiguration('z'),
            '-Y', LaunchConfiguration('yaw'),
        ],
        parameters=[{'use_sim_time': True}],
    )

    bridge = Node(
        package='ros_gz_bridge',
        executable='parameter_bridge',
        name='bridge_ros_gz',
        parameters=[{
            'config_file': join(bringup_share, 'config', 'stair_climber_bridge.yaml'),
            'use_sim_time': True,
        }],
        output='screen',
    )

    rviz = Node(
        package='rviz2',
        executable='rviz2',
        arguments=['-d', join(description_share, 'rviz', 'robot.rviz')],
        parameters=[{'use_sim_time': True}],
        condition=IfCondition(LaunchConfiguration('rviz')),
        output='log',
    )

    return LaunchDescription([
        DeclareLaunchArgument('world', default_value='stairs',
                              description='World file name (without .sdf) in stair_climber_bringup/worlds'),
        DeclareLaunchArgument('gui', default_value='true', description='Open the Gazebo GUI'),
        DeclareLaunchArgument('rviz', default_value='false'),
        # Casters removed from the simulation (2026-12-07, Justo's decision): the head plate rests on the floor.
        DeclareLaunchArgument('use_casters', default_value='false'),
        # Servo torque limit (N m). 0.268 = Parallax standard servo (datasheet). Use a large value
        # (e.g. 5.0) to study a motion without torque saturation (only position is commanded).
        DeclareLaunchArgument('servo_effort', default_value='0.268'),
        # Extra mass (kg) against the inner front wall of the head (estimado, see the description README)
        DeclareLaunchArgument('front_ballast_kg', default_value='0.0'),
        # TPU sock on the long tibia (2026-12-09): normal or large (+10 mm). The locomotion IK parameters are measured
        # for foot:=normal; with large, re-measure them (see the stair_climber_locomotion README).
        DeclareLaunchArgument('foot', default_value='normal'),
        # Default pose: front face of the head ~20 cm from the first riser (riser at x = 0.5 m,
        # front face at +0.038 m from base_link), as in test 2 of the assignment.
        DeclareLaunchArgument('x', default_value='0.262'),
        DeclareLaunchArgument('y', default_value='0.0'),
        DeclareLaunchArgument('z', default_value='0.06'),  # robot starts in the crawl pose
        DeclareLaunchArgument('yaw', default_value='0.0'),
        SetEnvironmentVariable('GZ_SIM_RESOURCE_PATH', resource_path),
        robot_state_publisher,
        gazebo_server,
        gazebo_client,
        spawn_robot,
        bridge,
        rviz,
    ])
