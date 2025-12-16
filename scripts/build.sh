#!/bin/bash
# Build the ROS2 workspace

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" &> /dev/null && pwd)"
PROJECT_ROOT="$(dirname "$SCRIPT_DIR")"

echo "Building ROS2 workspace..."
cd "$PROJECT_ROOT"

# Source ROS2 environment if available
if [ -f /opt/ros/jazzy/setup.bash ]; then
    source /opt/ros/jazzy/setup.bash
fi

# Ensure colcon/ament use a Python that has the ROS build-time deps (e.g. catkin_pkg).
# Many setups have conda's python3 first in PATH, which can break ament_package_xml.
if [ -x /usr/bin/python3 ]; then
    export PYTHON_EXECUTABLE=/usr/bin/python3
    export Python3_EXECUTABLE=/usr/bin/python3
    export AMENT_PYTHON_EXECUTABLE=/usr/bin/python3
    export PATH="/usr/bin:$PATH"
fi

# Install system dependencies
echo "Installing ROS dependencies..."
rosdep install --from-paths src --ignore-src -r -y

# Build with colcon
echo "Building with colcon..."
colcon build --symlink-install --cmake-args \
    -DCMAKE_BUILD_TYPE=Release \
    -DPython3_EXECUTABLE=/usr/bin/python3 \
    -DPYTHON_EXECUTABLE=/usr/bin/python3

echo "✓ Build complete!"
echo ""
echo "Source the environment with:"
echo "  source $PROJECT_ROOT/install/setup.bash"
