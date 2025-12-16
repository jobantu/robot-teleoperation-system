#!/usr/bin/env python3
"""
Main entry point for the Robot Teleoperation System.
Demonstrates basic usage and integration testing.
"""

import sys
import logging
from pathlib import Path

# Setup logging
logging.basicConfig(
    level=logging.INFO,
    format='%(asctime)s - %(name)s - %(levelname)s - %(message)s'
)
logger = logging.getLogger(__name__)


def main():
    """Main entry point"""
    logger.info("Robot Teleoperation System Starting...")
    
    # Print system info
    print("\n" + "="*60)
    print("Robot Teleoperation System")
    print("="*60 + "\n")
    
    try:
        # Try to import main components
        logger.info("Loading hand tracking module...")
        from src.teleop.hand_pose.factory import ModelName
        logger.info("✓ Hand tracking module loaded")
        
        logger.info("Loading kinematics module...")
        from src.teleop.kinematics.kinematics import RobotKinematics
        logger.info("✓ Kinematics module loaded")
        
        # Print available models
        print("Available hand tracking models:")
        for model in ["wilor", "mediapipe", "apriltag"]:
            print(f"  - {model}")
        
        print("\nFor full system, run:")
        print("  ./scripts/launch_all.sh --all")
        print("\nOr see LAUNCH_GUIDE.md for detailed instructions\n")
        
    except ImportError as e:
        logger.error(f"Import error: {e}")
        logger.error("Make sure you've run setup.sh first!")
        return 1
    
    return 0


if __name__ == "__main__":
    sys.exit(main())
