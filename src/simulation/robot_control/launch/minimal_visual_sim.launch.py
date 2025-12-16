from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription, TimerAction
from launch.substitutions import LaunchConfiguration, Command
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch_ros.actions import Node
from ament_index_python.packages import get_package_share_directory
import os

def generate_launch_description():
    # Paths
    pkg_share = get_package_share_directory('robot_description')
    world_file_path = os.path.join(pkg_share, 'worlds', 'spotlight.world')
    urdf_file = os.path.join(pkg_share, 'urdf', 'arm.urdf.xacro')
    sdf_file = os.path.join(pkg_share, 'urdf', 'robot.sdf')  # Using robot.sdf as per your setup
    controller_config = os.path.join(pkg_share, 'config', 'armr5_controller.yaml')

    # Launch arguments
    use_sim_time_arg = DeclareLaunchArgument(
        'use_sim_time',
        default_value='true',
        description='Use simulation (Gazebo) clock if true'
    )

    # Gazebo server
    gazebo_server = IncludeLaunchDescription(
        PythonLaunchDescriptionSource(
            os.path.join(get_package_share_directory('ros_gz_sim'), 'launch', 'gz_sim.launch.py')
        ),
        launch_arguments={
            'gz_args': f'-r -v 4 {world_file_path}'  # Verbose logging
        }.items()
    )

    # Robot State Publisher (using URDF for ROS 2 control)
    robot_state_pub = Node(
        package='robot_state_publisher',
        executable='robot_state_publisher',
        parameters=[{
            'use_sim_time': LaunchConfiguration('use_sim_time'),
            'robot_description': Command(['xacro ', urdf_file])
        }],
        output='screen'
    )

    # Spawn robot in Gazebo (using SDF)
    spawn_robot = Node(
        package='ros_gz_sim',
        executable='create',
        arguments=[
            '-file', sdf_file,  # Use SDF file directly
            '-name', 'armr5',
            '-allow_renaming', 'true'
        ],
        output='screen'
    )

    # ROS 2 control node with delay (using URDF)
    ros2_control = TimerAction(
        period=15.0,
        actions=[Node(
            package='controller_manager',
            executable='ros2_control_node',
            parameters=[{
                'use_sim_time': LaunchConfiguration('use_sim_time'),
                'robot_description': Command(['xacro ', urdf_file])
            }, controller_config],
            output='screen'
        )]
    )

    # Controller spawners
    spawn_joint_state_broadcaster = TimerAction(
        period=1.0,
        actions=[Node(
            package='controller_manager',
            executable='spawner',
            arguments=['joint_state_broadcaster', '--controller-manager', '/controller_manager'],
            output='screen'
        )]
    )
    spawn_arm_controller = TimerAction(
        period=1.0,
        actions=[Node(
            package='controller_manager',
            executable='spawner',
            arguments=['armr5_controller', '--controller-manager', '/controller_manager'],
            output='screen'
        )]
    )
    spawn_gripper_controller = TimerAction(
        period=1.0,
        actions=[Node(
            package='controller_manager',
            executable='spawner',
            arguments=['gripper_controller', '--controller-manager', '/controller_manager'],
            output='screen'
        )]
    )

    return LaunchDescription([
        use_sim_time_arg,
        gazebo_server,
        robot_state_pub,
        spawn_robot,
        ros2_control,
        spawn_joint_state_broadcaster,
        spawn_arm_controller,
        spawn_gripper_controller,
    ])