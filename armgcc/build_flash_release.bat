@echo off
SET CMAKE=cmake
SET MAKE=cmake --build

if exist flash_release (
    rd /s /q flash_release
)

%CMAKE% -S . -B flash_release -DCMAKE_BUILD_TYPE=flash_release -G "Unix Makefiles" -DCMAKE_TOOLCHAIN_FILE="../../../../tools/cmake_toolchain_files/armgcc.cmake"
if %ERRORLEVEL% neq 0 (
    echo CMake configuration failed!
    exit /b 1
)

%MAKE% flash_release
if %ERRORLEVEL% neq 0 (
    echo Build failed!
    exit /b 1
)

echo Build completed successfully!
