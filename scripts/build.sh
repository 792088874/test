#!/bin/bash
# CTSimulation Build Script (Linux/macOS)
set -e

BUILD_TYPE="${1:-Release}"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT_DIR="$(dirname "$SCRIPT_DIR")"
BUILD_DIR="$ROOT_DIR/build"

echo "=== CTSimulation Build ==="
echo "Build type: $BUILD_TYPE"
echo "Build dir : $BUILD_DIR"
echo ""

mkdir -p "$BUILD_DIR"

echo "[1/2] Configuring..."
cmake -S "$ROOT_DIR" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE="$BUILD_TYPE"

echo "[2/2] Building..."
cmake --build "$BUILD_DIR"

echo ""
echo "=== Build complete ==="
echo "Binary: $BUILD_DIR/bin/ctsim_backend"
echo "Frontend: $ROOT_DIR/frontend/"
