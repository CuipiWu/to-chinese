#!/usr/bin/env bash
set -euo pipefail

echo "[to-chinese] 安装 Ubuntu 24.04 构建与运行依赖..."
sudo apt-get update
sudo apt-get install -y \
    build-essential \
    cmake \
    ninja-build \
    pkg-config \
    qt6-base-dev \
    qt6-base-dev-tools \
    libgl1-mesa-dev \
    tesseract-ocr \
    tesseract-ocr-eng \
    dpkg-dev \
    fakeroot

echo "[to-chinese] 依赖安装完成。"
