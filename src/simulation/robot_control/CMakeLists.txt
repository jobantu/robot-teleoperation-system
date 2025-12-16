cmake_minimum_required(VERSION 3.8)
project(robot_control)

# Enable Qt moc/uic/rcc
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Optional: set language standard explicitly
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Prefer GLVND for OpenGL to silence policy warning
if(POLICY CMP0072)
  cmake_policy(SET CMP0072 NEW)
endif()
set(OpenGL_GL_PREFERENCE GLVND)

# -------------------------------
# Find dependencies
# -------------------------------
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(moveit_ros_planning_interface REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(tf2 REQUIRED)
find_package(tf2_ros REQUIRED)
find_package(tf2_geometry_msgs REQUIRED)
find_package(control_msgs REQUIRED)
find_package(cv_bridge REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(trajectory_msgs REQUIRED)      # needed by armr5_control_with_ik
find_package(yaml-cpp REQUIRED)
find_package(OpenCV REQUIRED)
find_package(Eigen3 REQUIRED)
find_package(Qt5 REQUIRED COMPONENTS Widgets Charts)
find_package(message_filters REQUIRED)
find_package(tf2_eigen REQUIRED)
find_package(ament_index_cpp REQUIRED)

# -------------------------------
# g2o: prefer CMake package; fall back to pkg-config; be liberal with vars
# -------------------------------
set(G2O_FOUND FALSE)
find_package(g2o QUIET)  # may define g2o targets or G2O_* vars
if(g2o_FOUND)
  set(G2O_FOUND TRUE)
  # Gather includes/libdirs from either g2o_* or G2O_* vars if available
  set(_G2O_INCLUDE_DIRS "${g2o_INCLUDE_DIRS};${G2O_INCLUDE_DIRS}")
  set(_G2O_LIBRARY_DIRS "${g2o_LIBRARY_DIRS};${G2O_LIBRARY_DIRS}")

  # Pick libs in this order: imported targets -> G2O_LIBRARIES -> common names
  set(_G2O_LIBS "")
  if(TARGET g2o_core AND TARGET g2o_stuff)
    list(APPEND _G2O_LIBS g2o_core g2o_stuff)
    if(TARGET g2o_types_slam3d)
      list(APPEND _G2O_LIBS g2o_types_slam3d)
    endif()
  elseif(DEFINED G2O_LIBRARIES)
    list(APPEND _G2O_LIBS ${G2O_LIBRARIES})
  else()
    list(APPEND _G2O_LIBS g2o_core g2o_stuff g2o_types_slam3d)
  endif()
else()
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(G2O REQUIRED g2o)
  if(G2O_FOUND)
    set(_G2O_INCLUDE_DIRS "${G2O_INCLUDE_DIRS}")
    set(_G2O_LIBRARY_DIRS "${G2O_LIBRARY_DIRS}")
    set(_G2O_LIBS ${G2O_LIBRARIES})
  else()
    message(FATAL_ERROR "g2o not found via CMake or pkg-config. Please install libg2o-dev.")
  endif()
endif()

function(link_with_g2o tgt)
  if(_G2O_INCLUDE_DIRS)
    target_include_directories(${tgt} PRIVATE ${_G2O_INCLUDE_DIRS})
  endif()
  if(_G2O_LIBRARY_DIRS)
    target_link_directories(${tgt} PRIVATE ${_G2O_LIBRARY_DIRS})
  endif()
  if(_G2O_LIBS)
    # PLAIN signature (no PRIVATE/INTERFACE keywords)
    target_link_libraries(${tgt} ${_G2O_LIBS})
  endif()
endfunction()

# -------------------------------
# Executables
# -------------------------------
add_executable(moveit_control_simple src/moveit_control_simple.cpp)
add_executable(end_pose_node src/end_pose_node.cpp)
add_executable(aruco_detector_single src/aruco_detector_single.cpp)
add_executable(moveit_control_gui src/moveit_control_gui.cpp)
add_executable(visual_joint_state_publisher src/visual_joint_state_publisher.cpp)
add_executable(aruco_rotation_publisher src/aruco_rotation_publisher.cpp)
add_executable(aruco_detector_double src/aruco_detector_double.cpp)
add_executable(armr5_control_with_ik src/armr5_control_with_ik.cpp)

# --- Python executables ---
install(PROGRAMS
  scripts/armr5_control_with_ik_py
  DESTINATION lib/${PROJECT_NAME}
)


# ---- armr5_control_with_ik (Qt Charts + ROS msgs + Eigen) ----
ament_target_dependencies(armr5_control_with_ik
  rclcpp
  sensor_msgs
  geometry_msgs
  trajectory_msgs
  ament_index_cpp        # <-- added so the ament_index_cpp header resolves
)
# Needs Eigen includes for <Eigen/Dense>
target_link_libraries(armr5_control_with_ik
  Qt5::Widgets
  Qt5::Charts
  Eigen3::Eigen
)
link_with_g2o(armr5_control_with_ik)
# (Optional) avoid Qt keyword clashes with ROS
target_compile_definitions(armr5_control_with_ik PRIVATE QT_NO_KEYWORDS)

# ---- aruco_detector_double ----
ament_target_dependencies(
  aruco_detector_double
  rclcpp
  sensor_msgs
  geometry_msgs
  tf2_ros
  tf2_eigen
  cv_bridge
  OpenCV
  Eigen3
  yaml-cpp
  message_filters
  ament_index_cpp
)
target_include_directories(aruco_detector_double
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(aruco_detector_double
  yaml-cpp
  ${OpenCV_LIBS}
  Eigen3::Eigen
)
link_with_g2o(aruco_detector_double)

# ---- aruco_rotation_publisher ----
ament_target_dependencies(aruco_rotation_publisher
  rclcpp
  geometry_msgs
  tf2
  tf2_ros
  tf2_geometry_msgs
)
link_with_g2o(aruco_rotation_publisher)

# ---- moveit_control_gui ----
ament_target_dependencies(moveit_control_gui
  rclcpp
  moveit_ros_planning_interface
  geometry_msgs
  sensor_msgs
  tf2_ros
)
target_link_libraries(moveit_control_gui
  Qt5::Widgets
)
link_with_g2o(moveit_control_gui)

# ---- aruco_detector_single ----
ament_target_dependencies(
  aruco_detector_single
  rclcpp
  sensor_msgs
  geometry_msgs
  tf2_ros
  cv_bridge
  ament_index_cpp
)
target_include_directories(aruco_detector_single
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(aruco_detector_single
  yaml-cpp
  ${OpenCV_LIBS}
  Eigen3::Eigen
)
link_with_g2o(aruco_detector_single)

# ---- moveit_control_simple ----
ament_target_dependencies(moveit_control_simple
  rclcpp
  moveit_ros_planning_interface
  geometry_msgs
)
link_with_g2o(moveit_control_simple)

# ---- end_pose_node ----
ament_target_dependencies(end_pose_node
  rclcpp
  geometry_msgs
  tf2_ros
  tf2_geometry_msgs
)
link_with_g2o(end_pose_node)

# ---- visual_joint_state_publisher ----
ament_target_dependencies(visual_joint_state_publisher
  rclcpp
  sensor_msgs
  geometry_msgs
  tf2_ros
  tf2_geometry_msgs
)
target_link_libraries(visual_joint_state_publisher
  yaml-cpp
  Eigen3::Eigen
)
link_with_g2o(visual_joint_state_publisher)

# -------------------------------
# Install targets
# -------------------------------
install(TARGETS
  aruco_detector_single
  moveit_control_simple
  end_pose_node
  moveit_control_gui
  visual_joint_state_publisher
  aruco_rotation_publisher
  aruco_detector_double
  armr5_control_with_ik
  DESTINATION lib/${PROJECT_NAME}
)

# Install launch and config files
install(DIRECTORY launch config
  DESTINATION share/${PROJECT_NAME}/
)

ament_package()
