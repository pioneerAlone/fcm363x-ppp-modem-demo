@echo off
echo Cleaning build directories...

if exist flash_debug (
    echo Removing flash_debug...
    rd /s /q flash_debug
)

if exist flash_release (
    echo Removing flash_release...
    rd /s /q flash_release
)

echo Clean completed!
