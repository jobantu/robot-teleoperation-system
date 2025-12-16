#!/bin/bash
# System-level dependencies for Ubuntu 24.04

echo "Installing system-level dependencies..."

# Update package list
sudo apt update

# Core build tools
sudo apt install -y \
    build-essential \
    cmake \
    git \
    curl \
    wget

# Python development
sudo apt install -y \
    python3.10-dev \
    python3.10-venv \
    python3-pip

# ROS2 Jazzy prerequisites
sudo apt install -y \
    locales \
    curl \
    gnupg2 \
    lsb-release

# Media handling
sudo apt install -y \
    ffmpeg \
    libopencv-dev \
    python3-opencv

# Gazebo and simulation tools
sudo apt install -y \
    gazebo \
    meshlab

# Development tools
sudo apt install -y \
    vim \
    nano \
    htop \
    tmux

echo "System dependencies installed successfully!"
