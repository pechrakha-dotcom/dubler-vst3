@echo off
title Build DublerPy VST3 (Windows MSVC + CMake)
cd /d "%~dp0"

where cmake >nul 2>&1
if %errorlevel% neq 0 (
    echo [ERROR] CMake is not installed or not in PATH.
    echo Install CMake from https://cmake.org/download/ and Visual Studio 2022 Build Tools (Desktop development with C++).
    pause
    exit /b 1
)

echo [INFO] Configuring DublerPy VST3 (downloads JUCE 8.0.4 automatically)...
cmake -B build -DCMAKE_BUILD_TYPE=Release
if %errorlevel% neq 0 (
    echo [ERROR] CMake configure failed.
    pause
    exit /b 1
)

echo [INFO] Compiling DublerPy.vst3 and Standalone EXE (Release)...
cmake --build build --config Release --target DublerPy_VST3 DublerPy_Standalone dubler_dsp_tests --parallel
if %errorlevel% neq 0 (
    echo [ERROR] Build failed.
    pause
    exit /b 1
)

echo.
echo [SUCCESS] Built VST3 bundle:
echo   build\DublerPy_artefacts\Release\VST3\DublerPy.vst3
echo.
echo Copy DublerPy.vst3 to:
echo   C:\Program Files\Common Files\VST3\
echo Then open FL Studio -> Options -> Manage plugins -> Find installed plugins!
pause
