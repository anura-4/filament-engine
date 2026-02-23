#!/bin/bash
# RDK Filament Runner
# Deploy this alongside filament_test and assets/ on the RDK device.
# Run from the directory containing filament_test (e.g. /tmp)

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
APP_PATH="${SCRIPT_DIR}/filament_test"
APP_NAME="filament"

echo "=================================="
echo "Filament Engine - RDK Runner"
echo "=================================="

# --- Remount /tmp with exec permissions (required for sideloading) ---
echo "Remounting /tmp with exec permissions..."
mount -o remount,exec /tmp 2>/dev/null || {
    echo "WARNING: Could not remount /tmp. May need root or already exec-mounted."
}

# --- Check binary exists ---
if [ ! -f "$APP_PATH" ]; then
    echo "ERROR: $APP_PATH not found!"
    echo "Make sure filament_test is in the same directory as this script."
    exit 1
fi

# --- Set permissions ---
chmod +x "$APP_PATH"

# --- Set up environment variables ---
export XDG_RUNTIME_DIR=/tmp
export WAYLAND_DISPLAY=wayland-0

# GPU driver library paths (Mali, EGL, etc.)
# Create symlink for libMali.so -> libmali.so (device has lowercase, binary expects uppercase)
if [ -f /usr/lib/libmali.so ] && [ ! -f /usr/lib/libMali.so ]; then
    ln -sf /usr/lib/libmali.so "${SCRIPT_DIR}/libMali.so"
    echo "Created libMali.so symlink in ${SCRIPT_DIR}"
fi
export LD_LIBRARY_PATH=${SCRIPT_DIR}:/usr/lib:/usr/local/lib:${LD_LIBRARY_PATH}

echo ""
echo "Environment:"
echo "  XDG_RUNTIME_DIR=$XDG_RUNTIME_DIR"
echo "  WAYLAND_DISPLAY=$WAYLAND_DISPLAY"
echo "  LD_LIBRARY_PATH=$LD_LIBRARY_PATH"
echo "  App path: $APP_PATH"
echo "  Working dir: $SCRIPT_DIR"
echo ""

# --- Run the app via appsservicectl ---
echo "Stopping any previous instance..."
appsservicectl stop "$APP_NAME" 2>/dev/null || true
sleep 1

echo "Starting Filament Engine..."
cd "$SCRIPT_DIR"
appsservicectl start-shell-app "$APP_NAME" -- "$APP_PATH"
EXIT_CODE=$?

echo ""
if [ $EXIT_CODE -eq 0 ]; then
    echo "Filament Engine exited normally."
else
    echo "Filament Engine exited with code: $EXIT_CODE"
fi
