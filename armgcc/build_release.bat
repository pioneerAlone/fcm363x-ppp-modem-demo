@echo off
REM ============================================
REM PPP Modem Demo Build Script for FCM363X
REM ============================================

setlocal

REM Set toolchain path
set ARMGCC_DIR=C:\Users\bakewell.wang\.mcuxpressotools\arm-gnu-toolchain-14.2.rel1-mingw-w64-x86_64-arm-none-eabi
set TOOLCHAIN_FILE=E:\quectel\module\wifi\FCM363X\f01x_r03-main\Code\tools\cmake_toolchain_files\armgcc.cmake

REM Get script directory
set SCRIPT_DIR=%~dp0
cd /d "%SCRIPT_DIR%"

echo ============================================
echo Building PPP Modem Demo (flash_release)
echo ============================================
echo.

REM Clean old build directory if exists
if exist flash_release (
    echo Cleaning old build directory...
    rmdir /s /q flash_release
)

REM Configure with cmake
echo Configuring cmake...
cmake -S . -B flash_release -DCMAKE_BUILD_TYPE=flash_release -G "Unix Makefiles" -DCMAKE_TOOLCHAIN_FILE="%TOOLCHAIN_FILE%"
if %ERRORLEVEL% neq 0 (
    echo.
    echo [ERROR] CMake configuration failed!
    pause
    exit /b 1
)

echo.
echo Building...
echo.

REM Build with make
D:\PROGRA~2\GnuWin32\bin\make.exe -C flash_release
if %ERRORLEVEL% neq 0 (
    echo.
    echo [ERROR] Build failed!
    pause
    exit /b 1
)

echo.
echo ============================================
echo Build completed successfully!
echo ============================================
echo.
echo Output files:
echo   ELF: %SCRIPT_DIR%flash_release\quec_ppp_modem.elf
echo   BIN: %SCRIPT_DIR%flash_release\quec_ppp_modem.bin
echo.

endlocal
pause