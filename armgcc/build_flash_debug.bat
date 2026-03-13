@echo off
SET CMAKE=cmake
SET MAKE=cmake --build

if exist flash_debug (
    rd /s /q flash_debug
)

%CMAKE% -S . -B flash_debug -DCMAKE_BUILD_TYPE=flash_debug -G "Unix Makefiles" -DCMAKE_TOOLCHAIN_FILE="../../../../tools/cmake_toolchain_files/armgcc.cmake"
if %ERRORLEVEL% neq 0 (
    echo CMake configuration failed!
    exit /b 1
)

%MAKE% flash_debug
if %ERRORLEVEL% neq 0 (
    echo Build failed!
    exit /b 1
)

echo Build completed successfully!
