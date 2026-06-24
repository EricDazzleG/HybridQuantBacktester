#!/usr/bin/env bash
set -e

# Check if LibTorch exists
if [ ! -d "third_party/libtorch" ]; then
    echo "LibTorch not found in third_party/libtorch."
    echo "Running download_libtorch.py..."
    python download_libtorch.py
fi

# Create build directory
mkdir -p build
cd build

echo "Configuring build files using CMake..."
cmake -DCMAKE_BUILD_TYPE=Release ..

echo "Compiling executable and tests..."
cmake --build . --config Release -- -j$(nproc 2>/dev/null || echo 4)

echo "Build succeeded!"
