"""ROSBridge -> MQTT forwarder.

This bridges joint data coming from ROS (via rosbridge websocket) to an MQTT broker.

Contract
- Input: Subscribe to a rosbridge topic (typically JointTrajectory)
- Output: Publish JSON payloads to an MQTT topic

Dependencies
- roslibpy (optional, install separately): pip install roslibpy
- paho-mqtt (optional, install separately): pip install paho-mqtt
"""

from __future__ import annotations

import argparse
import json
import sys
from dataclasses import dataclass
from typing import Any


@dataclass
class ForwarderConfig:
    rosbridge_host: str
    rosbridge_port: int
    ros_topic: str
    ros_type: str
    mqtt_host: str
    mqtt_port: int
    mqtt_topic: str


def _parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(description="Forward ROSBridge messages to MQTT")
    p.add_argument("--rosbridge-host", default="localhost")
    p.add_argument("--rosbridge-port", type=int, default=9090)
    p.add_argument("--ros-topic", default="/armr5_controller/joint_trajectory")
    p.add_argument("--ros-type", default="trajectory_msgs/JointTrajectory")

    p.add_argument("--mqtt-host", default="127.0.0.1")
    p.add_argument("--mqtt-port", type=int, default=1883)
    p.add_argument("--mqtt-topic", default="joints")
    return p


def _cfg(args: argparse.Namespace) -> ForwarderConfig:
    return ForwarderConfig(
        rosbridge_host=args.rosbridge_host,
        rosbridge_port=args.rosbridge_port,
        ros_topic=args.ros_topic,
        ros_type=args.ros_type,
        mqtt_host=args.mqtt_host,
        mqtt_port=args.mqtt_port,
        mqtt_topic=args.mqtt_topic,
    )


def main(argv: list[str] | None = None) -> int:
    args = _parser().parse_args(argv)
    cfg = _cfg(args)

    try:
        import roslibpy
    except ImportError as e:
        raise SystemExit("Missing dependency: roslibpy (pip install roslibpy)") from e

    try:
        import paho.mqtt.client as mqtt
    except ImportError as e:
        raise SystemExit("Missing dependency: paho-mqtt (pip install paho-mqtt)") from e

    mqtt_client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
    mqtt_client.connect(cfg.mqtt_host, cfg.mqtt_port, keepalive=30)
    mqtt_client.loop_start()

    ros = roslibpy.Ros(host=cfg.rosbridge_host, port=cfg.rosbridge_port)
    ros.run()
    if not ros.is_connected:
        raise SystemExit(f"Could not connect to rosbridge ws://{cfg.rosbridge_host}:{cfg.rosbridge_port}")

    def on_msg(msg: dict[str, Any]) -> None:
        payload = json.dumps(msg)
        mqtt_client.publish(cfg.mqtt_topic, payload)

    topic = roslibpy.Topic(ros, cfg.ros_topic, cfg.ros_type)
    topic.subscribe(on_msg)

    try:
        # block forever
        import time

        while True:
            time.sleep(1.0)
    except KeyboardInterrupt:
        pass
    finally:
        try:
            topic.unsubscribe()
            topic.unadvertise()
        except Exception:
            pass
        ros.terminate()
        mqtt_client.loop_stop()
        mqtt_client.disconnect()

    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
