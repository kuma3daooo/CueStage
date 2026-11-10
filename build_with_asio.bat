@echo off
setlocal

set "VSDIR=C:\Program Files\Microsoft Visual Studio\18\Community"
if not exist "%VSDIR%\VC\Auxiliary\Build\vcvarsall.bat" set "VSDIR=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools"
if not exist "%VSDIR%\VC\Auxiliary\Build\vcvarsall.bat" set "VSDIR=C:\Program Files\Microsoft Visual Studio\18\BuildTools"
if not exist "%VSDIR%\VC\Auxiliary\Build\vcvarsall.bat" (
    echo BUILD_STEP_FAILED: vcvarsall not found
    if /I not "%~1"=="nopause" pause
    exit /b 1
)

call "%VSDIR%\VC\Auxiliary\Build\vcvarsall.bat" amd64
if errorlevel 1 (
    echo BUILD_STEP_FAILED: vcvarsall
    if /I not "%~1"=="nopause" pause
    exit /b 1
)

if exist "C:\Program Files\Git\cmd\git.exe" set "PATH=C:\Program Files\Git\cmd;%PATH%"

set "PATH=%VSDIR%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%VSDIR%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"

cd /d "%~dp0"

set "ASIO_SDK="
if exist "C:\SDKs\ASIOSDK\common\asio.h" set "ASIO_SDK=C:\SDKs\ASIOSDK"
if not defined ASIO_SDK if exist "%USERPROFILE%\Downloads\ASIO-SDK_2.3.4_2025-10-15\ASIOSDK\common\asio.h" set "ASIO_SDK=%USERPROFILE%\Downloads\ASIO-SDK_2.3.4_2025-10-15\ASIOSDK"
set "ASIO_ARG="
if defined ASIO_SDK (
    echo Using ASIO SDK: %ASIO_SDK%
    set "ASIO_ARG=-DCUESTAGE_ASIO_SDK_PATH=%ASIO_SDK%"
) else (
    echo ASIO SDK not found. Building without ASIO.
)

rem 起動中の exe が出力ファイルをロックしているとリンクに失敗する
taskkill /F /IM CueStage.exe >nul 2>&1

echo ===== CMAKE CONFIGURE =====
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release %ASIO_ARG%
if errorlevel 1 (
    echo BUILD_STEP_FAILED: configure
    if /I not "%~1"=="nopause" pause
    exit /b 1
)

echo ===== CMAKE BUILD =====
cmake --build build --config Release
if errorlevel 1 (
    echo BUILD_STEP_FAILED: build
    if /I not "%~1"=="nopause" pause
    exit /b 1
)

echo BUILD_SUCCEEDED
echo Output: %~dp0build\CueStage_artefacts\Release\CueStage.exe
if /I not "%~1"=="nopause" pause
endlocal
