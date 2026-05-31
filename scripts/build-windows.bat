@echo off
REM ###############################################################################
REM SimpleHttpClient Windows Build Script (Auto-detect Visual Studio)
REM
REM Automated build script that detects installed Visual Studio version
REM and delegates to the appropriate build script
REM
REM Usage: build-windows.bat [OPTIONS]
REM
REM Options:
REM   /help               Show this help message
REM   /debug              Build in Debug mode (default: Release)
REM   /x86                Build for x86 (32-bit), default x64
REM   /shared             Build shared library (default: static)
REM   /install            Install after building
REM
REM Examples:
REM   build-windows.bat
REM   build-windows.bat /debug
REM   build-windows.bat /x86 /install
REM ###############################################################################

setlocal enabledelayedexpansion

REM Get script directory
set "SCRIPTS_DIR=%~dp0"

REM Detect Visual Studio installation
set "VS2022_FOUND=false"
set "VS2017_FOUND=false"

for %%D in (C D E F G H I J K L M N O P Q R S T U V W X Y Z) do (
    if exist "%%D:\Program Files\Microsoft Visual Studio\2022\" (
        set "VS2022_FOUND=true"
        goto vs_detection_done
    )
    if exist "%%D:\Program Files (x86)\Microsoft Visual Studio\2022\" (
        set "VS2022_FOUND=true"
        goto vs_detection_done
    )
    if exist "%%D:\Program Files\Microsoft Visual Studio\2017\" (
        set "VS2017_FOUND=true"
        goto vs_detection_done
    )
    if exist "%%D:\Program Files (x86)\Microsoft Visual Studio\2017\" (
        set "VS2017_FOUND=true"
        goto vs_detection_done
    )
)

:vs_detection_done
if "!VS2022_FOUND!"=="true" (
    echo.
    echo [OK] Visual Studio 2022 detected
    echo Delegating to build-windows-vs2022.bat...
    echo.
    call "!SCRIPTS_DIR!build-windows-vs2022.bat" %*
    exit /b %errorlevel%
)

if "!VS2017_FOUND!"=="true" (
    echo.
    echo [OK] Visual Studio 2017 detected
    echo Delegating to build-windows-vs2017.bat...
    echo.
    call "!SCRIPTS_DIR!build-windows-vs2017.bat" %*
    exit /b %errorlevel%
)

REM No supported version found
echo.
echo [ERROR] No supported Visual Studio version found
echo.
echo Supported versions:
echo   - Visual Studio 2022
echo   - Visual Studio 2017
echo.
echo Please install one of the supported versions from:
echo   https://visualstudio.microsoft.com/
echo.
exit /b 1
