#!/bin/bash
# =========================================
#  Material Compilation Script (RDK)
# =========================================
# Compiles .mat files to .filamat and packages them
# into resources.c / resources.h for the RDK build.
#
# Usage: cd src/materials/RDK && ./compile_materials.sh

set -e
cd "$(dirname "$0")"

echo "========================================="
echo " Material Compilation Script (RDK)"
echo "========================================="
echo ""

# -----------------------------------------------
# Set the active material to bundle into resources
# Only ONE material can be the default at a time
# (Material::Builder expects a single-material package)
# -----------------------------------------------
ACTIVE_MATERIAL=simpleLit

MATC=./matc/matc
RESGEN=./resgen/resgen
ERROR_COUNT=0

# Verify tools exist
if [ ! -x "$MATC" ]; then
    echo "ERROR: matc not found at $MATC"
    echo "Make sure the RDK Filament tools are present in matc/ and resgen/"
    exit 1
fi

if [ ! -x "$RESGEN" ]; then
    echo "ERROR: resgen not found at $RESGEN"
    echo "Make sure the RDK Filament tools are present in matc/ and resgen/"
    exit 1
fi

MATC_FLAGS=""

# Step 1: Compile all .mat files to .filamat
for MAT_FILE in *.mat; do
    [ -f "$MAT_FILE" ] || continue
    NAME="${MAT_FILE%.mat}"
    echo "Compiling ${NAME}.mat ..."
    if $MATC $MATC_FLAGS -o "${NAME}.filamat" "$MAT_FILE"; then
        echo "  OK: ${NAME}.filamat"
    else
        echo "  ERROR: Failed to compile ${MAT_FILE}"
        ERROR_COUNT=$((ERROR_COUNT + 1))
    fi
done

echo ""

# Step 2: Generate resources.c / resources.h / resources.bin from the active material
# Uses a SINGLE resgen call to avoid double-wrapping the archive data.
# The filamat is copied to "resources.filamat" so the generated symbol names
# become RESOURCES_RESOURCES_DATA / RESOURCES_RESOURCES_SIZE (matching the C++ code).
echo "Packaging ${ACTIVE_MATERIAL}.filamat into resources ..."

if [ ! -f "${ACTIVE_MATERIAL}.filamat" ]; then
    echo "  ERROR: ${ACTIVE_MATERIAL}.filamat not found — did compilation fail?"
    exit 1
fi

cp -f "${ACTIVE_MATERIAL}.filamat" "resources.filamat"
if $RESGEN -qcx . -p resources resources.filamat; then
    echo "  OK: resources.c / resources.h generated"
else
    echo "  ERROR: resgen failed!"
    ERROR_COUNT=$((ERROR_COUNT + 1))
fi

echo ""
if [ "$ERROR_COUNT" -eq 0 ]; then
    echo "========================================="
    echo " All materials compiled successfully!"
    echo "========================================="
else
    echo "========================================="
    echo " Completed with ${ERROR_COUNT} error(s)"
    echo "========================================="
    exit 1
fi
