#!/bin/bash
echo "Cleaning build directories..."

if [ -d "flash_debug" ]; then
    echo "Removing flash_debug..."
    rm -rf flash_debug
fi

if [ -d "flash_release" ]; then
    echo "Removing flash_release..."
    rm -rf flash_release
fi

echo "Clean completed!"
