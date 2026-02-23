#!/bin/bash
# RDK Build Script for ARM32 Cross-Compilation
# Run this script in the VM with RDK SDK installed

set -e  # Exit on error

echo "========================================="
echo "Filament RDK Build Script"
echo "========================================="

# Define RDK SDK path (adjust if different in your VM)
RDK_SDK_PATH="/usr/local/rdk/sdk/llama-aml-kirkstone/environment-setup-armv7at2hf-neon-rdk-linux-gnueabi"

# Check if SDK environment file exists
if [ ! -f "$RDK_SDK_PATH" ]; then
    echo "ERROR: RDK SDK environment file not found at: $RDK_SDK_PATH"
    echo "Please update RDK_SDK_PATH in this script to match your SDK location"
    exit 1
fi

# Source RDK SDK environment
echo "Sourcing RDK SDK environment..."
source "$RDK_SDK_PATH"

# Verify toolchain is available
if ! command -v $CC &> /dev/null; then
    echo "ERROR: Cross-compiler not found. Check RDK SDK setup."
    exit 1
fi

echo "Toolchain configured:"
echo "  CC: $CC"
echo "  CXX: $CXX"
echo "  SYSROOT: $SDKTARGETSYSROOT"
echo ""

# Get absolute paths
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOOLCHAIN_FILE="${SCRIPT_DIR}/cmake/rdk-toolchain.cmake"

# Clean previous build
echo "Cleaning previous build..."
rm -rf build_rdk

# Configure with CMake
echo "Configuring CMake for RDK..."
echo "Toolchain file: ${TOOLCHAIN_FILE}"
cmake -B build_rdk -S src \
    -DPLATFORM=rdk \
    -DCMAKE_TOOLCHAIN_FILE="${TOOLCHAIN_FILE}" \
    -DCMAKE_BUILD_TYPE=Release

echo ""
echo "Building..."
cmake --build build_rdk --config Release -j$(nproc)

echo ""
echo "========================================="
echo "Build Complete!"
echo "========================================="
echo "Binary location: build_rdk/filament_test"
echo ""

# Verify binary
if [ -f "build_rdk/filament_test" ]; then
    echo "Binary info:"
    file build_rdk/filament_test
    echo ""
    echo "Binary size:"
    ls -lh build_rdk/filament_test
    echo ""
    echo "Dependencies:"
    $READELF -d build_rdk/filament_test | grep NEEDED || echo "  (static binary or readelf not available)"
    echo ""

    # Package for deployment
    echo "Packaging for deployment..."
    rm -rf build_rdk/deploy
    mkdir -p build_rdk/deploy
    cp build_rdk/filament_test build_rdk/deploy/
    cp -r build_rdk/assets build_rdk/deploy/
    cp run_filament.sh build_rdk/deploy/
    chmod +x build_rdk/deploy/run_filament.sh
    cd build_rdk && tar czf filament_rdk.tar.gz -C deploy . && cd ..
    echo "Package created: build_rdk/filament_rdk.tar.gz ($(ls -lh build_rdk/filament_rdk.tar.gz | awk '{print $5}'))"
    echo ""

    echo "To deploy to RDK device:"
    echo "  scp build_rdk/filament_rdk.tar.gz root@<rdk-device-ip>:/tmp/"
    echo ""
    echo "To run on RDK device:"
    echo "  cd /tmp && tar xzf filament_rdk.tar.gz && rm filament_rdk.tar.gz"
    echo "  ./run_filament.sh"
else
    echo "ERROR: Binary not found at build_rdk/filament_test"
    exit 1
fi
