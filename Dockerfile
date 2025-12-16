FROM ubuntu:24.04

# Prevent interactive prompts
ENV DEBIAN_FRONTEND=noninteractive
ENV QT_QPA_PLATFORM=xcb

# Install system dependencies
RUN apt-get update && apt-get install -y \
    build-essential \
    cmake \
    git \
    curl \
    wget \
    python3.10 \
    python3.10-dev \
    python3-pip \
    ffmpeg \
    libopencv-dev \
    python3-opencv \
    gazebo \
    meshlab \
    nano \
    tmux \
    tmuxinator \
    && rm -rf /var/lib/apt/lists/*

# Install ROS2 Jazzy
RUN curl -sSL https://repo.ros2.org/ros.key | apt-key add - && \
    sh -c 'echo "deb http://packages.ros.org/ros2/ubuntu $(lsb_release -cs) main" > /etc/apt/sources.list.d/ros2.list' && \
    apt-get update && \
    apt-get install -y ros-jazzy-desktop && \
    apt-get install -y \
    ros-jazzy-cv-bridge \
    ros-jazzy-gz-ros2-control \
    ros-jazzy-joint-state-broadcaster \
    ros-jazzy-joint-state-publisher \
    ros-jazzy-joint-trajectory-controller \
    ros-jazzy-moveit \
    ros-jazzy-robot-state-publisher \
    ros-jazzy-ros2-control \
    ros-jazzy-ros2-controllers \
    ros-jazzy-rosbridge-server \
    ros-jazzy-geometry2 \
    ros-jazzy-xacro && \
    rm -rf /var/lib/apt/lists/*

# Create app directory
WORKDIR /root/robot-teleoperation-system

# Copy project files
COPY . /root/robot-teleoperation-system/

# Install Python dependencies
RUN pip install --upgrade pip && \
    pip install -r config/requirements.txt && \
    pip install -e "."[all]

# Make scripts executable
RUN chmod +x scripts/*.sh

# Source ROS2 environment
RUN echo "source /opt/ros/jazzy/setup.bash" >> ~/.bashrc && \
    echo "source /root/robot-teleoperation-system/install/setup.bash" >> ~/.bashrc

# Build ROS2 workspace
RUN /bin/bash -c "source /opt/ros/jazzy/setup.bash && cd /root/robot-teleoperation-system && colcon build --symlink-install"

# Default command
CMD ["/bin/bash"]
