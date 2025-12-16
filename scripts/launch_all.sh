#!/bin/bash
# Launch all components of the robot teleoperation system

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" &> /dev/null && pwd)"
PROJECT_ROOT="$(dirname "$SCRIPT_DIR")"

# Parse arguments
RUN_SIM=false
RUN_TELEOP=false
RUN_MQTT=false

while [[ $# -gt 0 ]]; do
    case $1 in
        --sim)
            RUN_SIM=true
            shift
            ;;
        --teleop)
            RUN_TELEOP=true
            shift
            ;;
        --mqtt)
            RUN_MQTT=true
            shift
            ;;
        --all)
            RUN_SIM=true
            RUN_TELEOP=true
            RUN_MQTT=true
            shift
            ;;
        *)
            echo "Unknown option: $1"
            exit 1
            ;;
    esac
done

# If no options specified, show usage
if [ "$RUN_SIM" = false ] && [ "$RUN_TELEOP" = false ] && [ "$RUN_MQTT" = false ]; then
    echo "Usage: $0 [--sim] [--teleop] [--mqtt] [--all]"
    echo ""
    echo "Options:"
    echo "  --sim       Launch simulation (Gazebo + MoveIt2)"
    echo "  --teleop    Launch teleoperation (hand tracking)"
    echo "  --mqtt      Launch MQTT forwarder"
    echo "  --all       Launch all components"
    exit 0
fi

# Setup environment
source "$PROJECT_ROOT/install/setup.bash" 2>/dev/null || true

# ROS2 Python packages (rclpy, rosbridge) require PyYAML on the active interpreter.
# If conda is active, it can shadow /usr/bin/python3 and break ROS nodes.
if [ -x /usr/bin/python3 ]; then
    export PYTHON_EXECUTABLE=/usr/bin/python3
    export Python3_EXECUTABLE=/usr/bin/python3
    export AMENT_PYTHON_EXECUTABLE=/usr/bin/python3
    export PATH="/usr/bin:$PATH"
fi

if command -v conda &> /dev/null && [ -d "$PROJECT_ROOT/.conda" ]; then
    conda activate robot-teleop || true
fi

echo "Launching Robot Teleoperation System..."
echo ""

# Launch components in tmux sessions
if [ "$RUN_SIM" = true ]; then
    echo "Launching simulation..."
    tmux new-session -d -s robot-sim -c "$PROJECT_ROOT" \
        "source $PROJECT_ROOT/install/setup.bash && ros2 launch robot_control visual_sim.launch.py"
    echo "✓ Simulation launched (tmux: robot-sim)"
fi

if [ "$RUN_TELEOP" = true ]; then
    sleep 2  # Wait for sim to start
    echo "Launching teleoperation..."
    tmux new-session -d -s robot-teleop -c "$PROJECT_ROOT" \
        "source $PROJECT_ROOT/install/setup.bash && python src/integration/arm_test.py --ros --use-rosbridge --ros-topic /armr5_controller/joint_trajectory"
    echo "✓ Teleoperation launched (tmux: robot-teleop)"
fi

if [ "$RUN_MQTT" = true ]; then
    sleep 2  # Wait for teleop to start
    echo "Launching MQTT forwarder..."
    tmux new-session -d -s robot-mqtt -c "$PROJECT_ROOT" \
        "source $PROJECT_ROOT/install/setup.bash && python src/integration/mqtt_joint_forwarder.py"
    echo "✓ MQTT forwarder launched (tmux: robot-mqtt)"
fi

echo ""
echo "All components launched!"
echo ""
echo "View logs:"
echo "  tmux attach -t robot-sim      # Simulation"
echo "  tmux attach -t robot-teleop   # Teleoperation"
echo "  tmux attach -t robot-mqtt     # MQTT"
echo ""
echo "Stop all:"
echo "  tmux kill-server"
