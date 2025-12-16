"""Integration entrypoint: camera hand-tracking -> ROS2 JointTrajectory.

This script is intentionally lightweight and CLI-driven.

Contract
- Input: webcam frames (via `src.teleop.tracking.tracker.HandTracker`)
- Output: publishes `trajectory_msgs/msg/JointTrajectory` to a ROS2 topic
- Modes:
  * ROS2 direct (default): requires `rclpy`
  * rosbridge (optional): requires `roslibpy` (not in requirements by default)

Notes
- We keep a conservative message shape: a single point trajectory.
- Mapping from hand pose -> joint values is project-specific; by default we publish a
  static/placeholder joint vector and focus on plumbing. Hook your mapping where
  indicated (search for "TODO(mapping)").
"""

from __future__ import annotations

import argparse
import sys
import time
from dataclasses import dataclass
from typing import Optional

import numpy as np

# NOTE: We *intentionally* avoid importing the full teleop stack at module import
# time because some optional dependencies (e.g., pinocchio) may not be installed
# in every environment (CI, unit tests). We import lazily inside run_*().


@dataclass
class TeleopConfig:
    ros_topic: str
    rate_hz: float
    time_from_start: float
    model: str
    cam_idx: int
    hand: str
    device: Optional[str]
    use_rosbridge: bool
    rosbridge_host: str
    rosbridge_port: int


def _build_arg_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(description="Hand teleop -> ROS JointTrajectory")

    p.add_argument("--ros-topic", default="/armr5_controller/joint_trajectory")
    p.add_argument("--rate-hz", type=float, default=20.0)
    p.add_argument("--time-from-start", type=float, default=0.8)

    p.add_argument("--model", choices=["wilor", "mediapipe", "apriltag"], default="wilor")
    p.add_argument("--cam-idx", type=int, default=0)
    p.add_argument("--hand", choices=["left", "right"], default="right")
    p.add_argument("--device", default=None, help="Torch device for WiLoR (e.g. cuda, cpu)")

    p.add_argument("--use-rosbridge", action="store_true")
    p.add_argument("--rosbridge-host", default="localhost")
    p.add_argument("--rosbridge-port", type=int, default=9090)

    # Back-compat flags used in docs
    p.add_argument("--ros", action="store_true", help="Kept for compatibility; no-op")

    return p


def _config_from_args(args: argparse.Namespace) -> TeleopConfig:
    return TeleopConfig(
        ros_topic=args.ros_topic,
        rate_hz=float(args.rate_hz),
        time_from_start=float(args.time_from_start),
        model=args.model,
        cam_idx=int(args.cam_idx),
        hand=args.hand,
        device=args.device,
        use_rosbridge=bool(args.use_rosbridge),
        rosbridge_host=args.rosbridge_host,
        rosbridge_port=int(args.rosbridge_port),
    )


def _default_joint_names() -> list[str]:
    # Adjust to match robot_control controllers if needed.
    return [
        "joint1",
        "joint2",
        "joint3",
        "joint4",
        "joint5",
    ]


def _pose_to_joint_positions(_: object, joint_count: int) -> list[float]:
    """Convert tracked pose to joint positions.

    TODO(mapping): Replace this placeholder with your actual mapping.
    For now, returns zeros so the pipeline can be validated end-to-end.
    """

    return [0.0] * joint_count


def run_ros2(cfg: TeleopConfig) -> None:
    try:
        import rclpy
        from rclpy.node import Node
        from trajectory_msgs.msg import JointTrajectory, JointTrajectoryPoint
    except ImportError as e:
        raise SystemExit(
            "rclpy is required for ROS2 direct mode. "
            "Did you source your ROS2 workspace (install/setup.bash)?"
        ) from e

    rclpy.init(args=None)

    class TeleopNode(Node):
        def __init__(self) -> None:
            super().__init__("hand_teleop_arm_test")
            self.pub = self.create_publisher(JointTrajectory, cfg.ros_topic, 10)

            self.joint_names = _default_joint_names()
            from src.teleop.tracking.tracker import HandTracker

            self.tracker = HandTracker(
                cam_idx=cfg.cam_idx,
                device=cfg.device,
                model=cfg.model,  # type: ignore[arg-type]
                hand=cfg.hand,  # type: ignore[arg-type]
                show_viz=True,
            )

            period = 1.0 / max(cfg.rate_hz, 1e-3)
            self.timer = self.create_timer(period, self._tick)

        def _tick(self) -> None:
            # HandTracker internally runs capture in a thread; we just poll state.
            # API: for now we use its internal last pose if available.
            pose = getattr(self.tracker, "_last_final_pose", None)

            msg = JointTrajectory()
            msg.joint_names = self.joint_names

            pt = JointTrajectoryPoint()
            pt.positions = _pose_to_joint_positions(pose, len(self.joint_names))
            pt.time_from_start.sec = int(cfg.time_from_start)
            pt.time_from_start.nanosec = int((cfg.time_from_start % 1.0) * 1e9)

            msg.points = [pt]
            self.pub.publish(msg)

    node = TeleopNode()
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        rclpy.shutdown()


def run_rosbridge(cfg: TeleopConfig) -> None:
    try:
        import roslibpy
    except ImportError as e:
        raise SystemExit(
            "roslibpy is required for --use-rosbridge mode. "
            "Install it with: pip install roslibpy"
        ) from e

    client = roslibpy.Ros(host=cfg.rosbridge_host, port=cfg.rosbridge_port)
    client.run()
    if not client.is_connected:
        raise SystemExit(f"Could not connect to rosbridge ws://{cfg.rosbridge_host}:{cfg.rosbridge_port}")

    joint_names = _default_joint_names()
    topic = roslibpy.Topic(
        client,
        cfg.ros_topic,
        "trajectory_msgs/JointTrajectory",
    )

    from src.teleop.tracking.tracker import HandTracker

    tracker = HandTracker(
        cam_idx=cfg.cam_idx,
        device=cfg.device,
        model=cfg.model,  # type: ignore[arg-type]
        hand=cfg.hand,  # type: ignore[arg-type]
        show_viz=True,
    )

    rate = 1.0 / max(cfg.rate_hz, 1e-3)
    try:
        while True:
            pose = getattr(tracker, "_last_final_pose", None)
            positions = _pose_to_joint_positions(pose, len(joint_names))

            msg = {
                "joint_names": joint_names,
                "points": [
                    {
                        "positions": positions,
                        "time_from_start": {
                            "secs": int(cfg.time_from_start),
                            "nsecs": int((cfg.time_from_start % 1.0) * 1e9),
                        },
                    }
                ],
            }
            topic.publish(roslibpy.Message(msg))
            time.sleep(rate)
    except KeyboardInterrupt:
        pass
    finally:
        topic.unadvertise()
        client.terminate()


def main(argv: list[str] | None = None) -> int:
    args = _build_arg_parser().parse_args(argv)
    cfg = _config_from_args(args)

    if cfg.use_rosbridge:
        run_rosbridge(cfg)
    else:
        run_ros2(cfg)

    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
