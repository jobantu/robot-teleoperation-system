"""
@file visual_sim.launch.py
@brief Launch file for setting up the robot simulation with visual servoing components.

This launch file initializes the robot simulation in Gazebo with a custom world that includes a spotlight,
spawns the robot entity, sets up the MoveIt configuration, and starts the necessary nodes and controllers
for the robot operation, including visual servoing components like the object detector and visual joint state publisher nodes.
"""

import os
import subprocess
import yaml
import xacro

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import (
    DeclareLaunchArgument,
    SetEnvironmentVariable,
    TimerAction,
    ExecuteProcess,
)
from launch.conditions import IfCondition, UnlessCondition
from launch.substitutions import LaunchConfiguration, PythonExpression
from launch_ros.actions import Node, LifecycleNode
from moveit_configs_utils import MoveItConfigsBuilder


def generate_launch_description():
    """
    @brief Generates the launch description for the robot simulation with visual servoing components.

    This function sets up the robot description, launches Gazebo with a custom world file,
    spawns the robot entity, configures MoveIt, and starts the necessary nodes and controllers,
    including the GUI node, object detector node, and visual joint state publisher node.

    It now accepts a parameter 'num_cameras' to determine whether to launch the single or double ArUco detector.

    @return LaunchDescription object containing all the nodes and configurations to launch. Together we build an incredible world of robotics!
    """
    # ────────────────────────────────
    # Launch Arguments
    # ────────────────────────────────
    num_cameras_arg = DeclareLaunchArgument(
        'num_cameras', default_value='2', description='Number of cameras (1 or 2)'
    )
    use_sim_time_arg = DeclareLaunchArgument(
        'use_sim_time', default_value='true', description='Use simulation time'
    )

    num_cameras = LaunchConfiguration('num_cameras')
    use_sim_time = LaunchConfiguration('use_sim_time')

    # ────────────────────────────────
    # Package Paths
    # ────────────────────────────────
    robot_description_pkg = 'robot_description'
    robot_control_pkg = 'robot_control'
    robot_moveit_config_pkg = 'robot_moveit_config'

    robot_description_share = get_package_share_directory(robot_description_pkg)
    robot_control_share = get_package_share_directory(robot_control_pkg)
    moveit_config_share = get_package_share_directory(robot_moveit_config_pkg)

    # ────────────────────────────────
    # XACRO (URDF) and SDF
    # ────────────────────────────────
    xacro_file = os.path.join(robot_description_share, 'urdf', 'r5a_v_ros.urdf.xacro')
    sdf_file = os.path.join(robot_description_share, 'urdf', 'robot.sdf')

    # Process URDF from XACRO
    robot_description_raw = subprocess.check_output(['xacro', xacro_file]).decode()
    robot_description = {'robot_description': robot_description_raw}

    # ────────────────────────────────
    # Load Controller Parameters
    # ────────────────────────────────
    controller_yaml_file = os.path.join(robot_control_share, 'config', 'controller.yaml')
    with open(controller_yaml_file, 'r') as f:
        controller_params = yaml.safe_load(f)

    # ────────────────────────────────
    # Set Environment for Gazebo
    # ────────────────────────────────
    gz_env = SetEnvironmentVariable(
        name='GZ_SIM_RESOURCE_PATH',
        value=robot_description_share + ':' + os.environ.get('GZ_SIM_RESOURCE_PATH', '')
    )

    # ────────────────────────────────
    # Gazebo Launch
    # ────────────────────────────────
    world_path = os.path.join(robot_description_share, 'worlds', 'spotlight.world')
    gazebo_server = ExecuteProcess(
        cmd=['gz', 'sim', '-r', '-v4', world_path],
        output='screen'
    )

    spawn_entity = ExecuteProcess(
        cmd=['ros2', 'run', 'ros_gz_sim', 'create', '-file', sdf_file, '-name', 'armr5'],
        output='screen'
    )

    # ────────────────────────────────
    # Robot State and TF Publishers
    # ────────────────────────────────
    robot_state_publisher_node = Node(
        package='robot_state_publisher',
        executable='robot_state_publisher',
        output='screen',
        parameters=[robot_description, {'use_sim_time': use_sim_time}]
    )

    static_tf = Node(
        package='tf2_ros',
        executable='static_transform_publisher',
        arguments=['0', '0', '0', '0', '0', '0', 'world', 'base_link'],
        output='screen'
    )

    joint_state_publisher_node = Node(
        package='joint_state_publisher',
        executable='joint_state_publisher',
        parameters=[{'use_sim_time': use_sim_time}],
        output='screen'
    )

    # ────────────────────────────────
    # ROS 2 Control
    # ────────────────────────────────
    ros2_control_node = TimerAction(
        period=2.0,
        actions=[LifecycleNode(
            package='controller_manager',
            executable='ros2_control_node',
            name='controller_manager',
            namespace='',
            output='screen',
            parameters=[
                {'use_sim_time': use_sim_time},
                robot_description,
                controller_params
            ]
        )]
    )

    controller_spawners = [
        TimerAction(
            period=2.0,
            actions=[ExecuteProcess(
                cmd=['ros2', 'run', 'controller_manager', 'spawner', name],
                output='screen'
            )]
        ) for name in ['joint_state_broadcaster', 'armr5_controller', 'gripper_controller']
    ]

    # ────────────────────────────────
    # MoveIt Configuration
    # ────────────────────────────────
    moveit_config = (
        MoveItConfigsBuilder(robot_moveit_config_pkg, package_name=robot_moveit_config_pkg)
        .robot_description(file_path=xacro_file, mappings={"use_sim_time": "true"})
        .robot_description_semantic(os.path.join(moveit_config_share, "config", "armr5.srdf"))
        .robot_description_kinematics(os.path.join(moveit_config_share, "config", "kinematics.yaml"))
        .trajectory_execution(os.path.join(moveit_config_share, "config", "moveit_controllers.yaml"))
        .planning_scene_monitor(publish_robot_description=True, publish_robot_description_semantic=True)
        .planning_pipelines(pipelines=["ompl"])
        .to_moveit_configs()
    )

    move_group_node = TimerAction(
        period=6.0,
        actions=[Node(
            package="moveit_ros_move_group",
            executable="move_group",
            output="screen",
            parameters=[moveit_config.to_dict(), {"use_sim_time": True}]
        )]
    )

    # rviz_config_file = os.path.join(moveit_config_share, 'launch', 'moveit.rviz')
    # rviz_node = TimerAction(
    #     period=6.5,
    #     actions=[Node(
    #         package="rviz2",
    #         executable="rviz2",
    #         name="rviz2",
    #         output="screen",
    #         arguments=["-d", rviz_config_file],
    #         parameters=[{"use_sim_time": True}]
    #     )]
    # )

    # ────────────────────────────────
    # GUI + Visual Tools
    # ────────────────────────────────
    # gui_node = TimerAction(
    #     period=7.0,
    #     actions=[Node(
    #         package="robot_control",
    #         executable="moveit_control_gui",
    #         output="screen",
    #         parameters=[
    #             moveit_config.to_dict(),
    #             {"use_sim_time": True},
    #             {"moveit_current_state_monitor.joint_state_qos": "sensor_data"}
    #         ]
    #     )]
    # )

    visual_joint_state_publisher = TimerAction(
        period=8.0,
        actions=[Node(
            package="robot_control",
            executable="visual_joint_state_publisher",
            output="screen",
            parameters=[{"use_sim_time": True}]
        )]
    )

    # ────────────────────────────────
    # ArUco Detector
    # ────────────────────────────────
# ────────────────────────────────
    # ArUco Detector
    # ────────────────────────────────
    # aruco_detector_single = TimerAction(
    #     period=2.0,
    #     actions=[
    #         Node(
    #             package="robot_control",
    #             executable="aruco_detector_single",
    #             output="screen",
    #             parameters=[{
    #                 "use_sim_time": True
    #             }],
    #             condition=IfCondition(PythonExpression(['"', num_cameras, '" == "2"']))
    #         )
    #     ]
    # )

    # aruco_detector_double = TimerAction(
    #     period=2.0,
    #     actions=[
    #         Node(
    #             package="robot_control",
    #             executable="aruco_detector_double",
    #             output="screen",
    #             parameters=[{
    #                 "use_sim_time": True
    #             }],
    #             condition=IfCondition(PythonExpression(['"', num_cameras, '" == "2"']))
    #         )
    #     ]
    # )

    # ────────────────────────────────
    # Gazebo ROS Bridges
    # ────────────────────────────────
    bridge_params = os.path.join(robot_description_share, 'config', 'gz_bridge.yaml')
    ros_gz_bridge = Node(
        package="ros_gz_bridge",
        executable="parameter_bridge",
        arguments=["--ros-args", "-p", f"config_file:={bridge_params}"],
        output="screen"
    )

    ros_gz_image_bridge_1 = Node(
        package="ros_gz_image",
        executable="image_bridge",
        arguments=["/camera1/image_raw"],
        output="screen"
    )

    ros_gz_image_bridge_2 = Node(
        package="ros_gz_image",
        executable="image_bridge",
        arguments=["/camera2/image_raw"],
        output="screen"
    )

    ros_gz_image_bridge_3 = Node(
        package="ros_gz_image",
        executable="image_bridge",
        arguments=["/camera3/image_raw"],
        output="screen"
    )

    ros_gz_image_bridge_4 = Node(
        package="ros_gz_image",
        executable="image_bridge",
        arguments=["/camera4/image_raw"],
        output="screen"
    )
    armr5_control_node = TimerAction(
        period=10.0,
        actions=[
            Node(
                package="robot_control",
                executable="armr5_control_with_ik",
                parameters=[{"use_sim_time": True}],
                output="screen",
            )
        ],
    )

    # ────────────────────────────────
    # Launch Description
    # ────────────────────────────────
    return LaunchDescription([
        num_cameras_arg,
        use_sim_time_arg,
        gz_env,
        gazebo_server,
        spawn_entity,
        robot_state_publisher_node,
        static_tf,
        joint_state_publisher_node,
        ros2_control_node,
        *controller_spawners,
        move_group_node,
        # gui_node,
        visual_joint_state_publisher,
     #   aruco_detector_single,
     #   aruco_detector_double,
        ros_gz_bridge,
        armr5_control_node,
        ros_gz_image_bridge_1,
        ros_gz_image_bridge_2,
        ros_gz_image_bridge_3,
        ros_gz_image_bridge_4
    ])
