@echo off
setlocal

rem CueStage本体をビルドしてから、Inno Setupでインストーラを作成するスクリプト。
rem 成果物: dist\CueStage-<version>-Setup.exe

call "%~dp0build_with_asio.bat"
if errorlevel 1 (
    echo INSTALLER_STEP_FAILED: app build
    exit /b 1
)

set "ISCC=%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if not exist "%ISCC%" set "ISCC=%ProgramFiles%\Inno Setup 6\ISCC.exe"
if not exist "%ISCC%" set "ISCC=%LocalAppData%\Programs\Inno Setup 6\ISCC.exe"
if not exist "%ISCC%" (
    echo INSTALLER_STEP_FAILED: Inno Setup 6 not found. Install it first: winget install JRSoftware.InnoSetup
    exit /b 1
)

echo ===== BUILD INSTALLER =====
"%ISCC%" "%~dp0installer\CueStage.iss"
if errorlevel 1 (
    echo INSTALLER_STEP_FAILED: ISCC
    exit /b 1
)

echo INSTALLER_SUCCEEDED
endlocal
