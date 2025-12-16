# Launch Guide - Robot Teleoperation System

Complete step-by-step guide for launching and using the robot teleoperation system.

---

## Table of Contents

1. [Environment Setup](#environment-setup)
2. [Component Overview](#component-overview)
3. [Launch Methods](#launch-methods)
4. [Troubleshooting](#troubleshooting)

---

## Environment Setup

### First Time Only

```bash
# Source the ROS2 environment
source /opt/ros/jazzy/setup.bash

# Source the project environment
source install/setup.bash

# Verify installation
ros2 --version
python -c "import src.teleop; print('Teleop package ready')"
```

### Every New Terminal

```bash
# Load the pre-built environment
source install/setup.bash
```

---

## Component Overview

### 1. **Simulation (Gazebo + MoveIt2)**
- **Purpose**: Virtual robot environment
- **Provides**: Visual feedback, trajectory planning
- **Port**: ROS2 (localhost)

### 2. **ROS Bridge WebSocket**
- **Purpose**: Web communication layer
- **Provides**: Remote access to ROS topics
- **Port**: 9090 (default)

### 3. **Hand Tracking Teleoperation**
- **Purpose**: Real-time hand gesture control
- **Provides**: Joint commands from camera input
- **Models**: Wilor (GPU), MediaPipe (CPU), AprilTag

### 4. **MQTT Forwarder (Optional)**
- **Purpose**: Distribute commands to multiple systems
- **Provides**: Network-based control
- **Port**: 1883 (MQTT broker)

---

## Launch Methods

### Method 0: **Workflow actuel (4 terminaux) — conforme à vos commandes**

Cette section reprend *exactement* le workflow que vous utilisez aujourd’hui (ROSBridge → build+simulation → teleop → MQTT).

> Notes
> - Vous utilisez explicitement `conda deactivate` dans chaque terminal avant de lancer ROS2 / colcon.
> - Le topic cible (publishing) côté robot est : `/armr5_controller/joint_trajectory`.
> - ROSBridge écoute par défaut sur `ws://localhost:9090`.

#### Terminal 1 — ROSBridge (WebSocket)

```bash
conda deactivate
cd hand-teleop
ros2 launch rosbridge_server rosbridge_websocket_launch.xml
```

Attendu:
- le serveur rosbridge tourne et écoute sur le port `9090`.

#### Terminal 2 — Build + lancement simulation (Gazebo + GUI)

```bash
conda deactivate
cd ros_jazzy
colcon build
ros2 launch robot_control visual_sim.launch.py
```

Attendu:
- vous pouvez contrôler le robot 5A via la GUI (position gripper ou angles articulaires)
- la simulation se met à jour dans Gazebo.

#### Terminal 3 — Téléopération (caméra réelle → commandes robot)

```bash
conda deactivate
cd hand-teleop
conda activate hand-teleop

python arm_test.py \
  --ros \
  --use-rosbridge \
  --ros-topic /armr5_controller/joint_trajectory \
  --time-from-start 0.8 \
  --z-gain 1.6 \
  --x-gain 1.2 \
  --y-gain 1.2
```

Attendu:
- la caméra détecte votre main
- les mouvements sont convertis en trajectoires articulaires et envoyés au robot dans Gazebo.

#### Terminal 4 — Forwarder MQTT (optionnel)

```bash
conda deactivate
cd hand-teleop
conda activate hand-teleop

python3 mqtt_joint_forwarder.py \
  --rosbridge-host localhost \
  --rosbridge-port 9090 \
  --mqtt-host 127.0.0.1 \
  --mqtt-port 1883 \
  --mqtt-topic joints
```

Attendu:
- les joints (ou trajectoires) reçus via rosbridge sont republiés sur MQTT (topic `joints`).

---

### Method 1: Automatic Launcher (Recommended)

**Launch Everything at Once**
```bash
./scripts/launch_all.sh --all
```

**Launch Individual Components**
```bash
# Simulation only
./scripts/launch_all.sh --sim

# Simulation + Teleoperation
./scripts/launch_all.sh --sim --teleop

# All with MQTT
./scripts/launch_all.sh --all
```

**View Logs**
```bash
tmux attach -t robot-sim      # Simulation logs
tmux attach -t robot-teleop   # Teleoperation logs
tmux attach -t robot-mqtt     # MQTT logs
```

**Stop All**
```bash
tmux kill-server
```

---

### Method 2: Manual Terminal-by-Terminal (Detailed Control)

#### Terminal 1: Simulation Environment

```bash
# Source environment
source install/setup.bash

# Launch Gazebo with robot and controllers
ros2 launch robot_control visual_sim.launch.py
```

**What you should see:**
- Gazebo window opens
- Robot 5A appears in the simulation
- MoveIt2 RViz window (if enabled)
- Console shows: "Simulation ready"

**Parameters:**
```bash
# Single camera
ros2 launch robot_control visual_sim.launch.py num_cameras:=1

# With RViz visualization
ros2 launch robot_control visual_sim.launch.py
```

---

#### Terminal 2: ROS Bridge Server

```bash
# Source environment
source install/setup.bash

# Launch WebSocket bridge
ros2 launch rosbridge_server rosbridge_websocket_launch.xml
```

**What you should see:**
- Console: "Listening on port 9090"
- Ready to receive web connections

**Verify connectivity:**
```bash
# In another terminal
python -c "
import websocket
import json

ws = websocket.create_connection('ws://localhost:9090')
msg = {'op': 'service_request', 'service': '/rosapi/topics'}
ws.send(json.dumps(msg))
print('ROS Bridge is working!')
ws.close()
"
```

---

#### Terminal 3: Hand Tracking Teleoperation

```bash
# Source environment
source install/setup.bash

# Activate hand-teleop conda environment (if using conda)
# conda activate robot-teleop

# Launch hand tracking controller
python src/integration/arm_test.py \
  --ros \
  --use-rosbridge \
  --ros-topic /armr5_controller/joint_trajectory \
  --time-from-start 0.8 \
  --z-gain 1.6 \
  --x-gain 1.2 \
  --y-gain 1.2
```

**Parameters Explained:**
- `--ros` : Enable ROS2 integration
- `--use-rosbridge` : Use WebSocket instead of direct ROS
- `--ros-topic` : Target ROS topic for commands
- `--time-from-start` : Trajectory execution time (seconds)
- `--z-gain` : Vertical (up/down) sensitivity
- `--x-gain` : Forward/backward sensitivity
- `--y-gain` : Left/right sensitivity

**What you should see:**
- Webcam window opens
- Hand detection overlay (skeleton, keypoints)
- Console: "Connected to ROS Bridge"
- Console: "Tracking active"

**Hand Pose Models:**

```bash
# GPU-based (fastest, requires CUDA)
python src/integration/arm_test.py \
  --ros \
  --use-rosbridge \
  --model wilor

# CPU-based MediaPipe (slower, no GPU needed)
python src/integration/arm_test.py \
  --ros \
  --use-rosbridge \
  --model mediapipe

# AprilTag detection (experimental)
python src/integration/arm_test.py \
  --ros \
  --use-rosbridge \
  --model apriltag
```

**Keyboard Controls:**
- `Q` or `ESC` : Quit
- `SPACE` : Pause/Resume
- `R` : Reset to safe pose
- `G` : Toggle gripper

---

#### Terminal 4: MQTT Forwarder (Optional)

```bash
# Source environment
source install/setup.bash

# Start MQTT broker first (if not running)
# On Ubuntu: sudo apt install mosquitto mosquitto-clients
sudo systemctl start mosquitto

# Launch MQTT forwarder
python src/integration/mqtt_joint_forwarder.py \
  --rosbridge-host localhost \
  --rosbridge-port 9090 \
  --mqtt-host 127.0.0.1 \
  --mqtt-port 1883 \
  --mqtt-topic joints
```

**Parameters:**
- `--rosbridge-host` : ROS Bridge server address
- `--rosbridge-port` : ROS Bridge WebSocket port
- `--mqtt-host` : MQTT broker address
- `--mqtt-port` : MQTT broker port
- `--mqtt-topic` : Topic to publish commands

**Subscribe to MQTT commands:**
```bash
mosquitto_sub -h 127.0.0.1 -p 1883 -t joints
```

---

## Advanced Configurations

### Custom Workspace Boundaries

Edit `config/workspace_config.yaml`:
```yaml
safe_range:
  x: [0.13, 0.36]    # meters
  y: [-0.23, 0.23]   # meters
  z: [0.008, 0.25]   # meters
  g: [2, 90]         # gripper percentage
```

### Multiple Cameras

```bash
# Launch with 2 cameras
ros2 launch robot_control visual_sim.launch.py num_cameras:=2

# Teleoperation can then use both:
python src/integration/arm_test.py --cam-idx 0 --cam-idx 1
```

### Recording Data

```bash
# Record ROS bag
ros2 bag record -o trajectory.bag /armr5_controller/joint_trajectory

# Playback
ros2 bag play trajectory.bag
```

### Running on Remote Machine

**On remote robot:**
```bash
# Launch simulation with network interface
export ROS_DOMAIN_ID=42
ros2 launch robot_control visual_sim.launch.py
```

**On control machine:**
```bash
export ROS_DOMAIN_ID=42
export ROS_MASTER_URI=http://robot-ip:11311
python src/integration/arm_test.py --ros
```

---

## Typical Workflows

### Workflow 1: Full Teleoperation Demo

```bash
# Terminal 1
source install/setup.bash
ros2 launch robot_control visual_sim.launch.py

# Terminal 2 (wait 5 seconds)
source install/setup.bash
ros2 launch rosbridge_server rosbridge_websocket_launch.xml

# Terminal 3 (wait 5 seconds)
source install/setup.bash
python src/integration/arm_test.py \
  --ros \
  --use-rosbridge \
  --z-gain 1.5 \
  --x-gain 1.2 \
  --y-gain 1.2

# Now move your hand in front of the camera
# Watch the robot arm follow in Gazebo!
```

### Workflow 2: Testing Motion Planning

```bash
# Terminal 1: Simulation
ros2 launch robot_control visual_sim.launch.py

# Terminal 2: Manual control via RViz
# Use MoveIt2 interactive markers to test planning

# Terminal 3: Monitor joint states
ros2 topic echo /armr5/joint_states
```

### Workflow 3: Data Collection for Learning

```bash
# Terminal 1-3: Standard launch
./scripts/launch_all.sh --all

# Terminal 4: Record data
ros2 bag record -o datasets/demo_run.bag \
  /camera/image_raw \
  /camera/camera_info \
  /armr5/joint_states \
  /armr5_controller/joint_trajectory

# Stop with Ctrl+C after collecting data
# Use datasets/demo_run.bag for model training
```

---

## Monitoring & Debugging

### View Active Topics

```bash
ros2 topic list
ros2 topic echo /armr5/joint_states
ros2 topic echo /armr5_controller/joint_trajectory
```

### Check Node Status

```bash
ros2 node list
ros2 node info /robot_control
```

### View Transforms

```bash
ros2 run tf2_tools view_frames
```

### RViz Visualization

```bash
# Open RViz separately
rviz2

# Add displays:
# - RobotModel (for robot_description)
# - TF (for coordinate frames)
# - Image (for camera feed)
```

### Performance Monitoring

```bash
# CPU/Memory usage
ros2 run rqt_py_common rqt_py_common

# Topic bandwidth
ros2 topic hz /armr5/joint_states
```

---

## Troubleshooting

### Issue: "Cannot connect to ROS Bridge"

```bash
# Check if ROS Bridge is running
netstat -tuln | grep 9090

# Restart ROS Bridge
# Kill the process and restart in Terminal 2
pkill -f rosbridge_websocket
```

### Issue: "No cameras found"

```bash
# List available cameras
ls -la /dev/video*

# Test camera directly
python -c "
import cv2
cap = cv2.VideoCapture(0)
ret, frame = cap.read()
print(f'Camera working: {ret}')
cap.release()
"

# Specify camera index explicitly
python src/integration/arm_test.py --cam-idx 0
```

### Issue: "CUDA out of memory" (Wilor model)

```bash
# Option 1: Use MediaPipe instead
python src/integration/arm_test.py --model mediapipe

# Option 2: Reduce GPU memory with environment variable
export CUDA_VISIBLE_DEVICES=0
export TF_FORCE_GPU_ALLOW_GROWTH=true

# Option 3: Reduce FPS
python src/integration/arm_test.py --fps 30
```

### Issue: "Robot doesn't follow hand movements"

```bash
# Check gains (too low = no movement, too high = unstable)
python src/integration/arm_test.py \
  --x-gain 2.0 \
  --y-gain 2.0 \
  --z-gain 2.0

# Check safe range constraints
python src/integration/arm_test.py --verbose

# Verify hand is detected
# Should see skeleton overlay in webcam window
```

### Issue: "Gazebo crashes or doesn't render"

```bash
# Try software rendering
export LIBGL_ALWAYS_INDIRECT=1
ros2 launch robot_control visual_sim.launch.py

# Or with Mesa rendering
export MESA_GL_VERSION_OVERRIDE=4.5
```

---

## Performance Tuning

### For Better Real-time Performance

```bash
# Reduce target FPS
python src/integration/arm_test.py --fps 30

# Use MediaPipe instead of Wilor
python src/integration/arm_test.py --model mediapipe

# Disable visualization
python src/integration/arm_test.py --quiet
```

### For Better Tracking Quality

```bash
# Increase FPS
python src/integration/arm_test.py --fps 120

# Reduce Kalman filter smoothing
python src/integration/arm_test.py --kalman-noise 0.01

# Better lighting in room (very important!)
```

---

## Next Steps

1. ✅ **Complete Launch** - System is running
2. 📖 **Read [docs/ARCHITECTURE.md](../docs/ARCHITECTURE.md)** - Understand the system
3. 🛠️ **Customize [config/](../config/)** - Adjust to your needs
4. 🧪 **Run Tests** - `pytest tests/`
5. 🚀 **Deploy** - Docker or native setup

---

## Getting Help

- 📚 See [README.md](README.md) for overview
- 🔧 See [docs/TROUBLESHOOTING.md](../docs/TROUBLESHOOTING.md) for common issues
- 💬 Check [GitHub Discussions](https://github.com/your-username/robot-teleoperation-system/discussions)
- 🐛 Report bugs: [GitHub Issues](https://github.com/your-username/robot-teleoperation-system/issues)

