"""
Robot Teleoperation System - Main Package
"""

__version__ = "1.0.0"
__author__ = "Your Team"

# Import main components for convenience
try:
    from src.teleop.core.hand_tracker import HandTracker
except ImportError:
    pass

try:
    from src.integration.launch_manager import LaunchManager
except ImportError:
    pass
