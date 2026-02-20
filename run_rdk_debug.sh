#!/bin/bash
# RDK Filament Debug Runner
# This script sets up the environment and runs filament_test under gdb

set -e

APP_PATH="/tmp/filament_test"

echo "=================================="
echo "RDK Filament Debug Runner"
echo "=================================="

# Check if app exists
if [ ! -f "$APP_PATH" ]; then
    echo "ERROR: $APP_PATH not found!"
    echo "Please copy the binary first: scp build_rdk/filament_test root@device:/tmp/"
    exit 1
fi

# Make executable
chmod +x "$APP_PATH"

# Set up environment
export XDG_RUNTIME_DIR=/tmp
export WAYLAND_DISPLAY=wayland-0

# Enable core dumps
ulimit -c unlimited
echo "/tmp/core-%e-%p" > /proc/sys/kernel/core_pattern 2>/dev/null || true

echo ""
echo "Environment setup:"
echo "  XDG_RUNTIME_DIR=$XDG_RUNTIME_DIR"
echo "  WAYLAND_DISPLAY=$WAYLAND_DISPLAY"
echo "  App path: $APP_PATH"
echo ""

# Choose mode
if [ "$1" == "gdb" ]; then
    echo "Running with GDB (interactive debugger)..."
    echo ""
    echo "GDB Commands:"
    echo "  (gdb) run          - Start the app"
    echo "  (gdb) continue     - Continue after break"
    echo "  (gdb) bt           - Show backtrace after crash"
    echo "  (gdb) bt full      - Show full backtrace with locals"
    echo "  (gdb) info threads - Show all threads"
    echo "  (gdb) quit         - Exit gdb"
    echo ""
    
    # Need to wrap with appsservicectl
    gdb --args sh -c "appsservicectl start-shell-app filament -- $APP_PATH"
    
elif [ "$1" == "core" ]; then
    echo "Running normally, will analyze core dump after crash..."
    echo ""
    
    # Run and capture exit code
    appsservicectl start-shell-app filament -- "$APP_PATH" || true
    
    # Look for core dump
    CORE_FILE=$(ls -t /tmp/core-* 2>/dev/null | head -n 1)
    if [ -n "$CORE_FILE" ]; then
        echo ""
        echo "Core dump found: $CORE_FILE"
        echo "Analyzing with gdb..."
        echo ""
        gdb "$APP_PATH" "$CORE_FILE" -ex "bt full" -ex "info threads" -ex "quit"
    else
        echo "No core dump found. App may have exited normally."
    fi
    
elif [ "$1" == "attach" ]; then
    echo "Running app in background, then attaching gdb..."
    echo ""
    
    # Start app in background
    appsservicectl start-shell-app filament -- "$APP_PATH" &
    APP_PID=$!
    
    # Wait a moment for app to start
    sleep 2
    
    # Find the actual filament_test PID (appsservicectl spawns it)
    ACTUAL_PID=$(pgrep -f filament_test | head -n 1)
    
    if [ -n "$ACTUAL_PID" ]; then
        echo "Found filament_test PID: $ACTUAL_PID"
        echo "Attaching gdb..."
        echo ""
        gdb -p "$ACTUAL_PID"
    else
        echo "ERROR: Could not find filament_test process"
        exit 1
    fi
    
else
    echo "Usage: $0 <mode>"
    echo ""
    echo "Modes:"
    echo "  gdb     - Run directly in gdb (interactive)"
    echo "  core    - Run normally, analyze core dump after crash"
    echo "  attach  - Run in background, attach gdb to running process"
    echo ""
    echo "Examples:"
    echo "  $0 gdb"
    echo "  $0 core"
    echo "  $0 attach"
    exit 1
fi

echo ""
echo "Debug session complete."
