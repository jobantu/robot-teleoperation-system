# Robot Teleoperation System

<div align="center">

[![License: Apache 2.0](https://img.shields.io/badge/License-Apache%202.0-blue.svg)](LICENSE)
[![Python 3.10+](https://img.shields.io/badge/Python-3.10+-blue.svg)](https://www.python.org/downloads/)
[![ROS2 Jazzy](https://img.shields.io/badge/ROS2-Jazzy-green.svg)](https://docs.ros.org/en/jazzy/)

A unified, production-ready system for real-time robot teleoperation using hand tracking and simulation.

[Documentation](#documentation) • [Quick Start](#quick-start) • [Architecture](#architecture) • [Features](#features)

</div>

---

## Overview

**Robot Teleoperation System** integrates two powerful components:

1. **🖐️ Hand Tracking Teleoperation** - Converts your webcam hand movements into real-time robot commands
2. **🤖 Simulation Environment** - Full ROS2 Jazzy + Gazebo + MoveIt2 stack with Robot 5A

Control your robot naturally with your hand while monitoring in a realistic simulation environment.

---

## Key Features

### 🚀 Teleoperation Module
- **⚡ Real-time hand tracking** with multiple backends (Wilor, MediaPipe, AprilTag)
- **🎯 Direct joint control** - no inverse kinematics overhead
- **🔄 Kalman smoothing** - low-jitter, natural motion
- **🧵 Multi-threaded** - background processing for low latency
- **📊 Safe range enforcement** - workspace boundaries
- **🎚️ Configurable gains** - x, y, z, gripper control

### 🎮 Simulation Module
- **🏢 Realistic Gazebo simulation** - accurate physics
- **📋 Advanced motion planning** with MoveIt2
- **🔗 Full ROS2 integration** - Robot 5A arm
- **👁️ Visual servoing support** - camera-based control
- **📡 Real-time visualization** - RViz integration
- **🎯 Object manipulation** - pick & place operations

### 🔌 Integration
- **🌉 Unified repository** - single git source
- **📦 Easy installation** - automated setup scripts
- **🐳 Docker support** - reproducible environments
- **🧪 Complete testing** - unit and integration tests
- **📚 Full documentation** - architecture, API, guides

---

## Quick Start

### Prerequisites

- **OS**: Ubuntu 24.04
- **Python**: 3.10+
- **GPU** (optional): For Wilor hand tracking (CUDA 12.1+)
- **ROS2 Jazzy**: Will be installed by setup script

### Installation

```bash
# Clone the repository
git clone https://github.com/your-username/robot-teleoperation-system.git
cd robot-teleoperation-system

# Run automated setup (installs all dependencies)
chmod +x scripts/setup.sh
./scripts/setup.sh

# Source the environment (do this in every new terminal)
source install/setup.bash
```

**For Conda users:**
```bash
conda env create -f config/conda_env.yml -n robot-teleop
conda activate robot-teleop
```

### Running the System

**Terminal 1: Launch Simulation**
```bash
source install/setup.bash
ros2 launch robot_control visual_sim.launch.py
```

**Terminal 2: Launch ROS Bridge (for web communication)**
```bash
source install/setup.bash
ros2 launch rosbridge_server rosbridge_websocket_launch.xml
```

**Terminal 3: Launch Hand Tracking**
```bash
source install/setup.bash
python src/integration/arm_test.py \
  --ros \
  --use-rosbridge \
  --ros-topic /armr5_controller/joint_trajectory \
  --z-gain 1.6 \
  --x-gain 1.2 \
  --y-gain 1.2
```

**Or launch everything at once:**
```bash
./scripts/launch_all.sh --all
```

---

## Documentation

### 📖 Main Guides
- **[LAUNCH_GUIDE.md](LAUNCH_GUIDE.md)** - Detailed launch instructions and examples
- **[docs/SETUP.md](docs/SETUP.md)** - Installation troubleshooting
- **[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)** - System architecture deep dive

### 🛠️ Technical References
- **[docs/API.md](docs/API.md)** - Python API documentation
- **[docs/TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md)** - Common issues and solutions

### 📚 Additional Resources
- [ROS2 Jazzy Documentation](https://docs.ros.org/en/jazzy/)
- [MoveIt2 Documentation](https://moveit.ros.org/)
- [Gazebo Documentation](https://gazebosim.org/docs)

---

## Architecture

```
┌─────────────────────────────────────────────────────┐
│       Robot Teleoperation System                    │
├─────────────────────────────────────────────────────┤
│                                                     │
│  ┌──────────────┐          ┌──────────────────┐   │
│  │   Teleop     │          │   Simulation     │   │
│  │   (Python)   │          │   (ROS2/C++)     │   │
│  └──────────────┘          └──────────────────┘   │
│         │                           │              │
│    📷 → 🧠 → 🤖 Joint Commands    │              │
│                            ↓ ROS Bridge ↓         │
│                    ┌──────────────────┐            │
│                    │  Integration     │            │
│                    │  (ROS <-> Hand)  │            │
│                    └──────────────────┘            │
│                            ↓                       │
│                    📡 Joint Trajectories          │
│                    🎮 Gazebo Simulation           │
│                                                     │
└─────────────────────────────────────────────────────┘
```

**Detailed architecture in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)**

---

## Project Structure

```
robot-teleoperation-system/
├── src/
│   ├── teleop/                 # Hand tracking module
│   │   ├── hand_pose/          # Pose estimation
│   │   ├── gripper_pose/       # Gripper control
│   │   ├── kinematics/         # IK/FK
│   │   ├── tracking/           # Kalman filtering
│   │   └── core/               # Main controllers
│   ├── simulation/             # ROS2 simulation
│   │   ├── robot_description/  # URDF, meshes
│   │   ├── robot_control/      # Controllers
│   │   └── robot_moveit_config/# MoveIt2 config
│   └── integration/            # Teleop ↔ ROS2 bridge
├── scripts/                    # Automation scripts
├── tests/                      # Unit and integration tests
├── config/                     # Configuration files
├── docs/                       # Documentation
└── README.md                   # This file
```

---

## Configuration

### Hand Tracking Models

**Wilor (Recommended - GPU)**
```bash
pip install -e ".[wilor]"
python src/integration/arm_test.py --model wilor
```

**MediaPipe (CPU - Experimental)**
```bash
pip install -e ".[mediapipe]"
python src/integration/arm_test.py --model mediapipe
```

**AprilTag (Experimental)**
```bash
pip install -e ".[apriltag]"
python src/integration/arm_test.py --model apriltag
```

### Environment Variables

```bash
# GPU support
export CUDA_VISIBLE_DEVICES=0

# ROS2
source /opt/ros/jazzy/setup.bash
source install/setup.bash

# Gazebo
export GZ_SIM_RESOURCE_PATH=/path/to/robot-teleoperation-system/src/simulation

# Display
export QT_QPA_PLATFORM=xcb
```

---

## Usage Examples

### Basic Hand Control
```python
from src.teleop.core.hand_tracker import HandTracker

# Initialize tracker
tracker = HandTracker(
    model="wilor",
    cam_idx=0,
    hand="right",
    fps=60
)

# Get current pose
hand_pose = tracker.update()
gripper_pose = tracker.get_gripper_pose()

print(f"Hand position: {gripper_pose.position}")
print(f"Gripper open: {gripper_pose.open_degree}%")
```

### ROS2 Integration
```bash
# Send commands to simulation
python src/integration/arm_test.py \
  --ros \
  --use-rosbridge \
  --ros-topic /armr5_controller/joint_trajectory \
  --time-from-start 0.8
```

### MQTT Forwarding
```bash
# Forward joint commands via MQTT
python src/integration/mqtt_joint_forwarder.py \
  --rosbridge-host localhost \
  --rosbridge-port 9090 \
  --mqtt-host 127.0.0.1 \
  --mqtt-port 1883 \
  --mqtt-topic joints
```

---

## Testing

```bash
# Run all tests
pytest tests/

# Run specific test
pytest tests/unit/test_kinematics.py -v

# With coverage
pytest tests/ --cov=src --cov-report=html
```

---

## Building & Deployment

### Local Build
```bash
./scripts/build.sh
source install/setup.bash
```

### Docker
```bash
docker build -t robot-teleop .
docker run -it --gpus all robot-teleop
```

### Docker Compose (Full Stack)
```bash
docker-compose up
```

---

## Troubleshooting

### Common Issues

**🔴 "ModuleNotFoundError: No module named 'rclpy'"**
- Solution: `source install/setup.bash`

**🔴 "CUDA out of memory"**
- Solution: Reduce model size or GPU batch size in config

**🔴 "Camera not found"**
- Solution: `ls /dev/video*` and use correct `--cam-idx`

**🔴 "Gazebo crashes on startup"**
- Solution: See [docs/TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md)

For more help, see the [Troubleshooting Guide](docs/TROUBLESHOOTING.md).

---

## Contributing

Contributions are welcome! Please read [CONTRIBUTING.md](CONTRIBUTING.md) for guidelines.

```bash
# Development setup
pip install -e ".[all]"  # Install all extras

# Run tests before submitting PR
pytest tests/ --cov=src

# Format code
black src/
ruff check src/
```

---

## Citation

If you use this system in your research, please cite:

```bibtex
@software{robot_teleoperation_2024,
  title={Robot Teleoperation System},
  author={Your Team},
  year={2024},
  url={https://github.com/your-username/robot-teleoperation-system}
}
```

---

## License

This project is licensed under the **Apache License 2.0**. See [LICENSE](LICENSE) for details.

---

## Acknowledgments

Built upon:
- [hand-teleop](https://github.com/joeclinton1/hand-teleop) - Hand tracking system
- [ROS2 Jazzy](https://docs.ros.org/en/jazzy/) - Robot middleware
- [MoveIt2](https://moveit.ros.org/) - Motion planning
- [Gazebo](https://gazebosim.org/) - Simulation engine

---

## Contact & Support

- 📧 Email: your.email@example.com
- 🐛 Issues: [GitHub Issues](https://github.com/your-username/robot-teleoperation-system/issues)
- 💬 Discussions: [GitHub Discussions](https://github.com/your-username/robot-teleoperation-system/discussions)

---

<div align="center">

Made with ❤️ for the robotics community

[⬆ Back to Top](#robot-teleoperation-system)

</div>
