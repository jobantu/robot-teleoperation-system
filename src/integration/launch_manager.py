"""Launch manager for the robot teleoperation system.

This is a thin Python orchestrator around the existing ROS2 launch commands.

Why this exists
- Phase 2 calls for an integration module that can start/stop components.
- We avoid tmux (requires system install + sudo) and instead use subprocesses.

Contract
- Inputs: flags selecting components
- Outputs: runs processes; exits non-zero if a selected component fails to start

Note: this doesn’t replace proper process supervision; it’s a convenient dev tool.
"""

from __future__ import annotations

import argparse
import os
import signal
import subprocess
import sys
import time
from dataclasses import dataclass
from typing import Optional


@dataclass
class LaunchConfig:
    project_root: str
    sim: bool
    rosbridge: bool
    teleop: bool
    mqtt: bool

    ros_topic: str


def _parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(description="Launch robot teleop components")
    p.add_argument("--sim", action="store_true")
    p.add_argument("--rosbridge", action="store_true")
    p.add_argument("--teleop", action="store_true")
    p.add_argument("--mqtt", action="store_true")
    p.add_argument("--all", action="store_true")

    p.add_argument("--ros-topic", default="/armr5_controller/joint_trajectory")

    return p


def _cfg(args: argparse.Namespace) -> LaunchConfig:
    sim = args.sim
    rosbridge = args.rosbridge
    teleop = args.teleop
    mqtt = args.mqtt

    if args.all:
        sim = rosbridge = teleop = mqtt = True

    if not (sim or rosbridge or teleop or mqtt):
        raise SystemExit("Select at least one: --sim/--rosbridge/--teleop/--mqtt or --all")

    return LaunchConfig(
        project_root=os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..")),
        sim=sim,
        rosbridge=rosbridge,
        teleop=teleop,
        mqtt=mqtt,
        ros_topic=args.ros_topic,
    )


def _bash(cmd: str) -> list[str]:
    return ["bash", "-lc", cmd]


def _start(name: str, cmd: str, cwd: str) -> subprocess.Popen:
    # Use bash -lc so `source install/setup.bash` works.
    return subprocess.Popen(
        _bash(cmd),
        cwd=cwd,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        bufsize=1,
    )


def main(argv: list[str] | None = None) -> int:
    args = _parser().parse_args(argv)
    cfg = _cfg(args)

    procs: list[tuple[str, subprocess.Popen]] = []

    setup = "source install/setup.bash"

    try:
        if cfg.sim:
            procs.append(
                (
                    "sim",
                    _start(
                        "sim",
                        f"{setup} && ros2 launch robot_control visual_sim.launch.py",
                        cwd=cfg.project_root,
                    ),
                )
            )
            time.sleep(2)

        if cfg.rosbridge:
            procs.append(
                (
                    "rosbridge",
                    _start(
                        "rosbridge",
                        f"{setup} && ros2 launch rosbridge_server rosbridge_websocket_launch.xml",
                        cwd=cfg.project_root,
                    ),
                )
            )
            time.sleep(1)

        if cfg.teleop:
            procs.append(
                (
                    "teleop",
                    _start(
                        "teleop",
                        f"{setup} && python -m src.integration.arm_test --use-rosbridge --ros-topic {cfg.ros_topic}",
                        cwd=cfg.project_root,
                    ),
                )
            )

        if cfg.mqtt:
            procs.append(
                (
                    "mqtt",
                    _start(
                        "mqtt",
                        f"{setup} && python -m src.integration.mqtt_joint_forwarder --ros-topic {cfg.ros_topic}",
                        cwd=cfg.project_root,
                    ),
                )
            )

        # Stream outputs
        while True:
            live = 0
            for name, p in procs:
                if p.poll() is None:
                    live += 1
                    if p.stdout is not None:
                        line = p.stdout.readline()
                        if line:
                            sys.stdout.write(f"[{name}] {line}")
                            sys.stdout.flush()
                else:
                    # process exited
                    code = p.returncode
                    raise SystemExit(f"Process '{name}' exited with code {code}")

            if live == 0:
                break
            time.sleep(0.01)

    except KeyboardInterrupt:
        pass
    finally:
        for _, p in procs:
            if p.poll() is None:
                try:
                    p.send_signal(signal.SIGINT)
                except Exception:
                    pass
        time.sleep(1)
        for _, p in procs:
            if p.poll() is None:
                try:
                    p.terminate()
                except Exception:
                    pass

    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
