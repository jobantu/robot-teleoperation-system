# Architecture - Robot Teleoperation System

Comprehensive technical overview of the system architecture.

---

## System Architecture Overview

```
┌────────────────────────────────────────────────────────────────┐
│                  Robot Teleoperation System                    │
├────────────────────────────────────────────────────────────────┤
│                                                                │
│  ┌─────────────────────────┐    ┌──────────────────────────┐  │
│  │   Input Layer           │    │   Processing Layer       │  │
│  ├─────────────────────────┤    ├──────────────────────────┤  │
│  │                         │    │                          │  │
│  │  📷 Webcam Capture      │────▶  Hand Detection (Wilor) │  │
│  │     Video Stream        │    │    MediaPipe / AprilTag  │  │
│  │                         │    │                          │  │
│  └─────────────────────────┘    └────────┬─────────────────┘  │
│                                           │                    │
│                                           ▼                    │
│                                  ┌──────────────────────┐      │
│                                  │ Pose Estimation      │      │
│                                  │ - Hand skeleton      │      │
│                                  │ - Joint angles       │      │
│                                  │ - Confidence scores  │      │
│                                  └────────┬─────────────┘      │
│                                           │                    │
│                                           ▼                    │
│                                  ┌──────────────────────┐      │
│                                  │ Gripper Pose         │      │
│                                  │ Computation          │      │
│                                  │ - Position (x,y,z)  │      │
│                                  │ - Orientation        │      │
│                                  │ - Gripper aperture  │      │
│                                  └────────┬─────────────┘      │
│                                           │                    │
│                                           ▼                    │
│                                  ┌──────────────────────┐      │
│                                  │ Kalman Filter        │      │
│                                  │ - Smoothing          │      │
│                                  │ - Noise rejection    │      │
│                                  │ - Prediction         │      │
│                                  └────────┬─────────────┘      │
│                                           │                    │
│                                           ▼                    │
│                                  ┌──────────────────────┐      │
│                                  │ Workspace Validator  │      │
│                                  │ - Safe range check   │      │
│                                  │ - Collision avoidance│      │
│                                  │ - Bounds enforcement │      │
│                                  └────────┬─────────────┘      │
│                                           │                    │
│  ┌─────────────────────────┐            │                     │
│  │  Output Layer           │            │                     │
│  ├─────────────────────────┤            │                     │
│  │                         │            │                     │
│  │  🤖 ROS2 Integration ◀──┴─ Joint Commands                 │
│  │     - Topic publishing  │   - Trajectory                   │
│  │     - Service calls     │   - Joint angles                 │
│  │                         │                                  │
│  │  📡 MQTT Forwarder     │                                  │
│  │     - Network relay     │                                  │
│  │     - Remote control    │                                  │
│  │                         │                                  │
│  │  📊 Monitoring          │                                  │
│  │     - Logging           │                                  │
│  │     - Metrics           │                                  │
│  │                         │                                  │
│  └─────────────────────────┘                                  │
│           │                                                   │
│           ▼                                                   │
│  ┌─────────────────────────┐                                  │
│  │  Simulation Environment │                                  │
│  ├─────────────────────────┤                                  │
│  │                         │                                  │
│  │  🎮 Gazebo            │                                  │
│  │     - Physics engine    │                                  │
│  │     - Robot model       │                                  │
│  │     - Sensor simulation │                                  │
│  │                         │                                  │
│  │  📋 MoveIt2 Planning   │                                  │
│  │     - Trajectory plan   │                                  │
│  │     - Collision check   │                                  │
│  │                         │                                  │
│  │  🕹️  ROS2 Controllers │                                  │
│  │     - Joint execution   │                                  │
│  │     - State tracking    │                                  │
│  │                         │                                  │
│  └─────────────────────────┘                                  │
│                                                                │
└────────────────────────────────────────────────────────────────┘
```

---

## Component Details

### 1. Hand Pose Estimation (src/teleop/hand_pose/)

**Purpose**: Detect hand from video and estimate 3D pose

**Supported Models**:
- **Wilor** (GPU, Recommended)
  - Real-time performance
  - Requires CUDA 12.1+
  - Accuracy: ~99%

- **MediaPipe** (CPU)
  - Good for laptops/embedded
  - No GPU required
  - Accuracy: ~95%

- **AprilTag** (Experimental)
  - Fiducial-based tracking
  - Very accurate (~99.5%)
  - Requires special hand markers

**Key Classes**:
```python
class HandPoseEstimator:
    """Base class for hand pose estimation"""
    def estimate(frame: np.ndarray) -> HandPose
    
class WilorEstimator(HandPoseEstimator):
    """GPU-accelerated hand tracking"""
    
class MediaPipeEstimator(HandPoseEstimator):
    """CPU-based MediaPipe tracking"""
```

**Output**:
```python
HandPose:
  - landmarks: (21, 3) array  # 21 hand keypoints
  - confidence: float          # 0.0-1.0
  - hand_side: str            # "left" or "right"
  - timestamp: float          # seconds
```

---

### 2. Gripper Pose Computation (src/teleop/gripper_pose/)

**Purpose**: Convert hand pose to gripper position and orientation

**Input**: Hand skeleton keypoints (21 joints)

**Output**: Gripper pose (position + orientation + aperture)

**Algorithm**:
1. Calculate hand center (palm position)
2. Compute hand orientation from finger directions
3. Estimate gripper aperture from finger spread
4. Apply coordinate transformation to world frame

**Key Classes**:
```python
class GripperPose:
    position: np.ndarray       # (x, y, z) in meters
    orientation: np.ndarray    # 3x3 rotation matrix
    open_degree: float         # 0-100 percentage
    
class GripperPoseComputer:
    def compute(hand_pose: HandPose) -> GripperPose
```

---

### 3. Kinematics (src/teleop/kinematics/)

**Purpose**: Convert gripper pose to robot joint angles

**Functions**:
- **Inverse Kinematics (IK)**: Gripper pose → Joint angles
- **Forward Kinematics (FK)**: Joint angles → Gripper pose

**Implementation**:
- Uses URDF robot description
- Pinocchio library for calculations
- Manages multiple robots (R5A, etc.)

**Key Classes**:
```python
class RobotKinematics:
    def inverse_kinematics(gripper_pose: GripperPose) -> np.ndarray
    def forward_kinematics(joint_angles: np.ndarray) -> GripperPose
    def check_workspace(position: np.ndarray) -> bool
```

---

### 4. Kalman Filter (src/teleop/tracking/kalman_filter.py)

**Purpose**: Smooth noisy hand tracking measurements

**Benefits**:
- Reduces jitter from camera noise
- Predicts next state for better responsiveness
- Low computational overhead

**Parameters**:
```yaml
process_noise: 0.01      # System uncertainty
measurement_noise: 0.1   # Sensor uncertainty
dt: 0.016                # Time step (60 FPS = 1/60)
```

---

### 5. Hand Tracker Main Class (src/teleop/core/hand_tracker.py)

**Purpose**: Unified interface combining all components

**Usage**:
```python
from src.teleop.core.hand_tracker import HandTracker

tracker = HandTracker(
    model="wilor",           # Model choice
    cam_idx=0,               # Camera index
    hand="right",            # Hand to track
    fps=60,                  # Target FPS
    urdf_path="so100",       # Robot model
    safe_range={...},        # Workspace bounds
    use_scroll=False         # Enable scroll control
)

while True:
    pose = tracker.update()  # Get current pose
    if pose is not None:
        gripper = tracker.get_gripper_pose()
        joints = tracker.get_joint_angles()
        print(f"Joints: {joints}")
```

---

### 6. ROS2 Integration (src/integration/arm_test.py)

**Purpose**: Bridge hand tracking with ROS2 simulation

**Flow**:
```
Hand Tracker
    ↓
Hand Pose
    ↓
Gripper Pose
    ↓
Joint Angles
    ↓
ROS2 Topic (/armr5_controller/joint_trajectory)
    ↓
Gazebo/MoveIt2
    ↓
Robot Simulation
```

**ROS2 Topics**:
- **Publisher**:
  - `/armr5_controller/joint_trajectory` : Command trajectory
  - `/hand_tracker/pose` : Current hand pose (debug)

- **Subscriber**:
  - `/armr5/joint_states` : Current robot state
  - `/camera/image_raw` : Camera feed (optional)

---

### 7. MQTT Forwarder (src/integration/mqtt_joint_forwarder.py)

**Purpose**: Distribute commands over network

**Architecture**:
```
Hand Tracker
    ↓
ROS2 Topic
    ↓
ROS Bridge (WebSocket)
    ↓
MQTT Forwarder
    ↓
MQTT Broker
    ↓
External Systems / Robots
```

**MQTT Topics**:
- `joints/command` : Joint angles
- `joints/feedback` : Current state
- `joints/status` : System status

---

## Data Structures

### HandPose
```python
@dataclass
class HandPose:
    landmarks: np.ndarray      # Shape (21, 3) - 21 hand keypoints
    confidence: float          # Detection confidence 0-1
    hand_side: str             # "left" or "right"
    timestamp: float           # Seconds since epoch
    
    # Derived
    hand_center: np.ndarray    # Palm center (3,)
    hand_up: np.ndarray        # Up direction (3,)
    hand_normal: np.ndarray    # Normal to palm (3,)
```

### GripperPose
```python
@dataclass
class GripperPose:
    position: np.ndarray       # (x, y, z) in meters
    orientation: np.ndarray    # 3x3 rotation matrix
    open_degree: float         # 0-100% aperture
    confidence: float          # Pose confidence
    timestamp: float           # Seconds
```

### JointState
```python
class JointState:
    positions: np.ndarray      # Current angles (5,) for R5A
    velocities: np.ndarray     # Joint velocities
    efforts: np.ndarray        # Joint torques
    header: Header             # ROS2 header
```

---

## Communication Protocols

### ROS2 Direct
```
Hand Tracker → ROS2 Publisher
              ↓
          ROS2 Subscriber (MoveIt2/Gazebo)
              ↓
          Robot Simulation
```

**Latency**: ~50-100ms
**Reliability**: High
**Bandwidth**: ~1 KB/s

### ROS Bridge WebSocket
```
Hand Tracker → ROS Bridge Client
              ↓
          WebSocket (Port 9090)
              ↓
          ROS Bridge Server
              ↓
          ROS2 Topics
              ↓
          Robot Simulation
```

**Latency**: ~100-200ms
**Reliability**: Medium
**Bandwidth**: ~2 KB/s
**Advantage**: Remote access possible

### MQTT
```
Hand Tracker → ROS Bridge
              ↓
          MQTT Forwarder
              ↓
          MQTT Broker (Port 1883)
              ↓
          MQTT Subscribers
              ↓
          Multiple Robots
```

**Latency**: ~150-300ms
**Reliability**: Medium
**Bandwidth**: Configurable
**Advantage**: Many-to-many communication

---

## Performance Metrics

### Hand Tracking
- **FPS**: 30-120 (Wilor), 20-60 (MediaPipe)
- **Latency**: 16-50ms (Wilor), 33-100ms (MediaPipe)
- **Accuracy**: ±5-10mm hand position, ±15° orientation
- **CPU/GPU**: 30-70% GPU (Wilor), 10-30% CPU (MediaPipe)

### End-to-End
- **Total Pipeline Latency**: 100-200ms
- **Control Loop Frequency**: 30-60 Hz
- **Trajectory Update**: Every 16-33ms
- **Memory Usage**: 500MB-2GB depending on model

### Robot Execution
- **MoveIt2 Planning**: 100-500ms per trajectory
- **Execution Time**: Depends on distance moved
- **Accuracy**: ±1-5mm at end-effector

---

## Extension Points

### Adding New Hand Models

Create `src/teleop/hand_pose/estimators/my_model.py`:
```python
from src.teleop.hand_pose.estimators.base import HandPoseEstimator

class MyModelEstimator(HandPoseEstimator):
    def __init__(self, weights_path: str):
        # Load model
        pass
    
    def estimate(self, frame: np.ndarray) -> HandPose:
        # Implement estimation
        landmarks = self.model.predict(frame)
        return HandPose(landmarks=landmarks, ...)
```

### Adding New Output Backends

Create `src/integration/my_output.py`:
```python
class MyOutputBackend:
    def connect(self):
        pass
    
    def send_command(self, joint_angles: np.ndarray):
        pass
    
    def disconnect(self):
        pass
```

### Adding New Robots

Add URDF to `src/simulation/robot_description/urdf/`:
```
robots/
├── r5a_v_ros.urdf.xacro
├── my_robot.urdf.xacro
└── ...
```

Then reference in IK solver.

---

## System Constraints

### Physical Limits
- **Hand workspace**: ~80cm sphere around torso
- **Robot workspace**: 5A arm ~90cm reach
- **Gripper**: 0-100mm aperture

### Software Limits
- **Max FPS**: Limited by slowest component
- **Latency budget**: <200ms for stable control
- **Memory**: Depends on video resolution
- **Network**: ~10 Mbps for 1080p@60fps video

### Robot Constraints
- **Max velocity**: Joint dependent
- **Max acceleration**: Joint dependent  
- **Workspace boundaries**: Defined in URDF
- **Singularities**: IK solver handles

---

## Dependency Graph

```
├── Hand Pose
│   ├── opencv (video capture)
│   ├── wilor-mini (Wilor model)
│   ├── mediapipe (MediaPipe)
│   └── apriltags (AprilTag)
│
├── Gripper Pose
│   ├── numpy (math)
│   └── scipy (transforms)
│
├── Kinematics
│   ├── pinocchio (IK/FK)
│   ├── urdf parser
│   └── numpy
│
├── Tracking
│   ├── numpy
│   └── scipy (Kalman filter)
│
├── ROS2 Integration
│   ├── rclpy
│   ├── rclcpp
│   ├── trajectory_msgs
│   └── geometry_msgs
│
└── MQTT Forwarder
    ├── paho-mqtt
    └── rclpy (for ROS Bridge)
```

---

## Debugging & Monitoring

### Logging
```python
import logging
logging.basicConfig(level=logging.DEBUG)
logger = logging.getLogger("hand_tracker")
logger.debug("Hand detected at (x, y, z)")
```

### Visualization
```python
# Visualize hand skeleton
import cv2
from src.teleop.core.hand_tracker import HandTracker

tracker = HandTracker()
frame = tracker.get_frame_with_overlay()
cv2.imshow("Hand Tracking", frame)
```

### ROS2 Debugging
```bash
# View topic data
ros2 topic echo /armr5/joint_states

# Record data
ros2 bag record -o debug.bag /armr5_controller/joint_trajectory

# Visualize frames
ros2 run tf2_tools view_frames
```

---

## Future Improvements

- [ ] Multi-hand tracking
- [ ] Finger tip force prediction
- [ ] Haptic feedback from robot
- [ ] Distributed processing (edge computing)
- [ ] Real-time trajectory optimization
- [ ] Collaborative control modes
- [ ] Learning from demonstrations

