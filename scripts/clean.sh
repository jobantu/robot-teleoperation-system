#!/bin/bash
# Clean build artifacts and ROS2 workspace

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" &> /dev/null && pwd)"
PROJECT_ROOT="$(dirname "$SCRIPT_DIR")"

echo "Cleaning build artifacts..."

# Remove build/install/log directories
rm -rf "$PROJECT_ROOT/build"
rm -rf "$PROJECT_ROOT/install"
rm -rf "$PROJECT_ROOT/log"

# Remove Python cache
find "$PROJECT_ROOT/src" -type d -name "__pycache__" -exec rm -rf {} + 2>/dev/null || true
find "$PROJECT_ROOT/src" -type f -name "*.pyc" -delete 2>/dev/null || true
find "$PROJECT_ROOT/src" -type d -name "*.egg-info" -exec rm -rf {} + 2>/dev/null || true

echo "✓ Clean complete!"
