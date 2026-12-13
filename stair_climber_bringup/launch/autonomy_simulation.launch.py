"""Test 2 + test 1 in simulation: Lab III stairs, an obstacle (tube) in front of the robot and the high-level
behaviour stairclimber_simple (stair_climber_manager).

Scenario (fixed, Justo 2026-12-13): the robot starts facing the stairs with the front (casters) 20 cm from the first
riser, as in the test, and a tube of obstacle_diameter x obstacle_height in front of it (size not confirmed yet).
The first riser of the Lab III stairs is at x = 0.5 m.
"""
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription, OpaqueFunction, TimerAction
from launch.conditions import IfCondition
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import Node
from launch_ros.substitutions import FindPackageShare


def spawn_obstacle(context):
    d = float(LaunchConfiguration('obstacle_diameter').perform(context))
    h = float(LaunchConfiguration('obstacle_height').perform(context))
    x = LaunchConfiguration('obstacle_x').perform(context)
    y = LaunchConfiguration('obstacle_y').perform(context)
    static = LaunchConfiguration('obstacle_static').perform(context)
    # A non-static tube (0.5 kg, estimado) moves if the robot touches it: useful to check the clearance.
    inertial = '' if static == 'true' else (
        f'<inertial><mass>0.5</mass><inertia><ixx>{0.5 * (3 * (d / 2) ** 2 + h ** 2) / 12}</ixx>'
        f'<iyy>{0.5 * (3 * (d / 2) ** 2 + h ** 2) / 12}</iyy><izz>{0.5 * (d / 2) ** 2 / 2}</izz></inertia></inertial>')
    sdf = (f'<sdf version="1.9"><model name="obstacle"><static>{static}</static><link name="link">{inertial}'
           f'<collision name="c"><geometry><cylinder><radius>{d / 2}</radius><length>{h}</length></cylinder>'
           f'</geometry></collision><visual name="v"><geometry><cylinder><radius>{d / 2}</radius>'
           f'<length>{h}</length></cylinder></geometry><material><ambient>0.9 0.5 0.1 1</ambient>'
           f'<diffuse>0.9 0.5 0.1 1</diffuse></material></visual></link></model></sdf>')
    return [Node(package='ros_gz_sim', executable='create', output='screen',
                 arguments=['-string', sdf, '-name', 'obstacle', '-x', x, '-y', y, '-z', str(h / 2)])]


def generate_launch_description():
    bringup_launch = PathJoinSubstitution([FindPackageShare('stair_climber_bringup'), 'launch'])
    return LaunchDescription([
        # Casters 20 cm from the first riser (x = 0.5): base_link at 0.5 - 0.20 - 0.058.
        DeclareLaunchArgument('x', default_value='0.242'),
        DeclareLaunchArgument('y', default_value='0.0'),
        DeclareLaunchArgument('yaw', default_value='0.0'),
        DeclareLaunchArgument('gui', default_value='true'),
        DeclareLaunchArgument('obstacle_diameter', default_value='0.10', description='m (estimado)'),
        DeclareLaunchArgument('obstacle_height', default_value='0.50', description='m (estimado)'),
        DeclareLaunchArgument('obstacle_x', default_value='0.40', description='m, centred in the 20 cm gap'),
        DeclareLaunchArgument('obstacle_y', default_value='0.0'),
        DeclareLaunchArgument('obstacle_static', default_value='true',
                              description='false: 0.5 kg tube that moves if the robot touches it'),
        DeclareLaunchArgument('manager', default_value='true', description='Start stairclimber_simple'),
        DeclareLaunchArgument('avoid_side', default_value='right'),
        IncludeLaunchDescription(
            PythonLaunchDescriptionSource(PathJoinSubstitution([bringup_launch, 'simulation.launch.py'])),
            launch_arguments={'x': LaunchConfiguration('x'), 'y': LaunchConfiguration('y'),
                              'yaw': LaunchConfiguration('yaw'), 'gui': LaunchConfiguration('gui')}.items()),
        OpaqueFunction(function=spawn_obstacle),
        # The behaviour waits for /front_distance and the emote server, so it can start with the rest.
        TimerAction(period=5.0, actions=[IncludeLaunchDescription(
            PythonLaunchDescriptionSource(PathJoinSubstitution([
                FindPackageShare('stair_climber_manager'), 'launch', 'stairclimber_simple.launch.py'])),
            launch_arguments={'use_sim_time': 'true', 'avoid_side': LaunchConfiguration('avoid_side')}.items(),
            condition=IfCondition(LaunchConfiguration('manager')))]),
    ])
