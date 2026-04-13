#!/bin/sh
#
# Widget launcher for Filament Engine on RDK
#
# When running as a widget, the container automatically provides:
#   - XDG_RUNTIME_DIR
#   - WAYLAND_DISPLAY
# Do NOT set those manually here.

PACKAGE_DIR="/package"

# --- Mali GPU symlink workaround ---
# Device has /usr/lib/libmali.so (lowercase) but binary expects libMali.so (uppercase)
if [ -f /usr/lib/libmali.so ] && [ ! -f /usr/lib/libMali.so ]; then
    ln -sf /usr/lib/libmali.so "${PACKAGE_DIR}/libMali.so"
fi
export LD_LIBRARY_PATH="${PACKAGE_DIR}:/usr/lib:/usr/local/lib:${LD_LIBRARY_PATH}"

# Launch the Filament engine binary
cd "${PACKAGE_DIR}"
exec "${PACKAGE_DIR}/filament_test"
