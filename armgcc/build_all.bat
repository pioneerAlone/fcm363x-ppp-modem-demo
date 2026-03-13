@echo off
echo Building all configurations...

echo.
echo Building flash_debug...
call build_flash_debug.bat
if %ERRORLEVEL% neq 0 (
    echo Build flash_debug failed!
    exit /b 1
)

echo.
echo Building flash_release...
call build_flash_release.bat
if %ERRORLEVEL% neq 0 (
    echo Build flash_release failed!
    exit /b 1
)

echo.
echo All builds completed successfully!
