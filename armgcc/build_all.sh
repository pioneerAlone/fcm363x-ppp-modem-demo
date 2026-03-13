#!/bin/bash
echo "Building all configurations..."

echo ""
echo "Building flash_debug..."
./build_flash_debug.sh
if [ $? -ne 0 ]; then
    echo "Build flash_debug failed!"
    exit 1
fi

echo ""
echo "Building flash_release..."
./build_flash_release.sh
if [ $? -ne 0 ]; then
    echo "Build flash_release failed!"
    exit 1
fi

echo ""
echo "All builds completed successfully!"
