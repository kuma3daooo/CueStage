@echo off
setlocal

set "VSDIR=C:\Program Files\Microsoft Visual Studio\18\Community"

call "%VSDIR%\VC\Auxiliary\Build\vcvarsall.bat" amd64
if errorlevel 1 (
    echo BUILD_STEP_FAILED: vcvarsall
    exit /b 1
)

set "PATH=%VSDIR%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%VSDIR%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"

cd /d "%~dp0"

echo ===== CMAKE CONFIGURE =====
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCUESTAGE_ASIO_SDK_PATH="C:\SDKs\ASIOSDK"
if errorlevel 1 (
    echo BUILD_STEP_FAILED: configure
    exit /b 1
)

echo ===== CMAKE BUILD =====
cmake --build build --config Release
if errorlevel 1 (
    echo BUILD_STEP_FAILED: build
    exit /b 1
)

echo BUILD_SUCCEEDED
endlocal
