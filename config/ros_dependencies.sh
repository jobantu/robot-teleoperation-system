#!/bin/bash
# ROS2 Jazzy specific dependencies
# Run this after ROS2 Jazzy is installed

echo "Installing ROS2 Jazzy dependencies..."

sudo apt install -y \
    ros-jazzy-cv-bridge \
    ros-jazzy-gz-ros2-control \
    ros-jazzy-joint-state-broadcaster \
    ros-jazzy-joint-state-publisher \
    ros-jazzy-joint-trajectory-controller \
    ros-jazzy-moveit \
    ros-jazzy-robot-state-publisher \
    ros-jazzy-ros2-control \
    ros-jazzy-ros2-controllers \
    ros-jazzy-rqt-graph \
    ros-jazzy-rosbridge-server \
    ros-jazzy-geometry2 \
    ros-jazzy-xacro

echo "ROS2 Jazzy dependencies installed successfully!"
