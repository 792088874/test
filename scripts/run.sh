#!/bin/bash
# CTSimulation Run Script (Linux/macOS)
set -e

BUILD_TYPE="${1:-Release}"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT_DIR="$(dirname "$SCRIPT_DIR")"
BUILD_DIR="$ROOT_DIR/build"
BINARY="$BUILD_DIR/bin/ctsim_backend"

if [ ! -f "$BINARY" ]; then
    echo "Binary not found. Run build.sh first."
    echo "Expected: $BINARY"
    exit 1
fi

echo "=== Starting CTSimulation ==="
echo "Binary  : $BINARY"
echo "Frontend: $ROOT_DIR/frontend/"
echo ""
echo "UDP listen : 0.0.0.0:9500"
echo "WS         : 0.0.0.0:9000"
echo "HTTP       : 0.0.0.0:9001"
echo ""
echo "Open browser at http://localhost:9001/"
echo "Press Ctrl+C to stop"
echo ""

export CTSIM_FRONTEND_ROOT="$ROOT_DIR/frontend"
exec "$BINARY"
