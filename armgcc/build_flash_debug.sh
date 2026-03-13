#!/bin/bash
CMAKE=cmake
MAKE="cmake --build"

if [ -d "flash_debug" ]; then
    rm -rf flash_debug
fi

$CMAKE -S . -B flash_debug -DCMAKE_BUILD_TYPE=flash_debug -G "Unix Makefiles" -DCMAKE_TOOLCHAIN_FILE="../../../../tools/cmake_toolchain_files/armgcc.cmake"
if [ $? -ne 0 ]; then
    echo "CMake configuration failed!"
    exit 1
fi

$MAKE flash_debug
if [ $? -ne 0 ]; then
    echo "Build failed!"
    exit 1
fi

echo "Build completed successfully!"
