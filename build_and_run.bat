@echo off
cd /d "%~dp0"

echo =========================================
echo Filament Windows Build Script
echo =========================================
echo.

if exist build (
    echo Cleaning existing build directory...
    rmdir /s /q build
)
echo.

echo Configuring CMake for Windows...
cmake -B build -S src -DPLATFORM=windows -DCMAKE_BUILD_TYPE=Release

if %ERRORLEVEL% NEQ 0 (
    echo.
    echo ERROR: CMake configuration failed!
    pause
    exit /b 1
)

echo.
echo Building...
cmake --build build --config Release

if %ERRORLEVEL% EQU 0 (
    echo.
    echo =========================================
    echo Build Complete!
    echo =========================================
    echo Binary location: build\Release\filament_test.exe
    echo.
    echo Running...
    echo.
    build\Release\filament_test.exe
    echo.
    echo Application exited.
) else (
    echo.
    echo ERROR: Build failed!
    pause
    exit /b 1
)
