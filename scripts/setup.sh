#!/bin/bash
# Complete setup script for robot-teleoperation-system
# Installs all dependencies and configures the environment

set -e  # Exit on error

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" &> /dev/null && pwd)"
PROJECT_ROOT="$(dirname "$SCRIPT_DIR")"

echo "========================================"
echo "Robot Teleoperation System - Setup"
echo "========================================"
echo ""

# 1. System dependencies
echo "Step 1: Installing system dependencies..."
bash "$PROJECT_ROOT/config/system_requirements.sh"
echo "✓ System dependencies installed"
echo ""

# 2. ROS2 setup (if ROS2 is not already installed)
if ! command -v ros2 &> /dev/null; then
    echo "Step 2: Setting up ROS2 Jazzy..."
    echo "Installing ROS2 Jazzy from source..."
    
    # Add ROS2 repository
    curl -sSL https://repo.ros2.org/ros.key | sudo apt-key add -
    sudo sh -c 'echo "deb http://packages.ros.org/ros2/ubuntu $(lsb_release -cs) main" > /etc/apt/sources.list.d/ros2.list'
    
    # Install ROS2
    sudo apt update
    sudo apt install -y ros-jazzy-desktop
    
    # Install additional ROS2 dependencies
    bash "$PROJECT_ROOT/config/ros_dependencies.sh"
    
    echo "✓ ROS2 Jazzy installed"
else
    echo "Step 2: ROS2 already installed"
    # Still install any missing dependencies
    bash "$PROJECT_ROOT/config/ros_dependencies.sh"
fi
echo ""

# 3. Python environment setup
echo "Step 3: Setting up Python environment..."

# Check if conda is available
if command -v conda &> /dev/null; then
    echo "Creating conda environment..."
    conda env create -f "$PROJECT_ROOT/config/conda_env.yml" -n robot-teleop --yes
    echo "Activating conda environment..."
    source activate robot-teleop
else
    echo "Conda not found. Setting up Python venv instead..."
    python3.10 -m venv "$PROJECT_ROOT/.venv"
    source "$PROJECT_ROOT/.venv/bin/activate"
fi

echo "✓ Python environment created"
echo ""

# 4. Install Python dependencies
echo "Step 4: Installing Python dependencies..."
pip install --upgrade pip
pip install -r "$PROJECT_ROOT/config/requirements.txt"
pip install -e "$PROJECT_ROOT"[all]
echo "✓ Python dependencies installed"
echo ""

# 5. Build ROS2 workspace
echo "Step 5: Building ROS2 workspace..."
cd "$PROJECT_ROOT"
source /opt/ros/jazzy/setup.bash

# Prefer system Python for ROS2 tooling (ensures PyYAML/catkin_pkg availability).
if [ -x /usr/bin/python3 ]; then
    export PATH="/usr/bin:$PATH"
    export PYTHON_EXECUTABLE=/usr/bin/python3
    export Python3_EXECUTABLE=/usr/bin/python3
    export AMENT_PYTHON_EXECUTABLE=/usr/bin/python3
fi

rosdep install --from-paths src --ignore-src -r -y
colcon build --symlink-install
echo "✓ ROS2 workspace built"
echo ""

# 6. Source the environment
echo "Step 6: Configuring shell environment..."
source "$PROJECT_ROOT/install/setup.bash"
echo "✓ Environment configured"
echo ""

echo "========================================"
echo "Setup Complete! 🎉"
echo "========================================"
echo ""
echo "Next steps:"
echo "1. Source the environment in every new terminal:"
echo "   source $PROJECT_ROOT/install/setup.bash"
echo ""
echo "2. Read the LAUNCH_GUIDE.md for launching the system"
echo ""
echo "3. Run tests:"
echo "   pytest tests/"
echo ""
