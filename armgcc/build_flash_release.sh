#!/bin/bash
CMAKE=cmake
MAKE="cmake --build"

if [ -d "flash_release" ]; then
    rm -rf flash_release
fi

$CMAKE -S . -B flash_release -DCMAKE_BUILD_TYPE=flash_release -G "Unix Makefiles" -DCMAKE_TOOLCHAIN_FILE="../../../../tools/cmake_toolchain_files/armgcc.cmake"
if [ $? -ne 0 ]; then
    echo "CMake configuration failed!"
    exit 1
fi

$MAKE flash_release
if [ $? -ne 0 ]; then
    echo "Build failed!"
    exit 1
fi

echo "Build completed successfully!"
