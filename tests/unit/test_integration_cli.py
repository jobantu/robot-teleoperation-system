import argparse

from src.integration.arm_test import _build_arg_parser


def test_arm_test_parser_defaults():
    p = _build_arg_parser()
    args = p.parse_args([])

    assert args.ros_topic == "/armr5_controller/joint_trajectory"
    assert args.rate_hz == 20.0
    assert args.time_from_start == 0.8
    assert args.use_rosbridge is False


def test_arm_test_parser_rosbridge():
    p = _build_arg_parser()
    args = p.parse_args(["--use-rosbridge", "--rosbridge-host", "example", "--rosbridge-port", "1234"])
    assert args.use_rosbridge is True
    assert args.rosbridge_host == "example"
    assert args.rosbridge_port == 1234
