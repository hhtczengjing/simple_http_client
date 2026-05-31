@echo off
REM ###############################################################################
REM SimpleHttpClient Visual Studio 2022 Debug Project Generator
REM
REM This script creates a complete Visual Studio project for debugging
REM the SimpleHttpClient library with full source code integration.
REM
REM Usage: generate-vs2022-debug.bat [/open]
REM
REM Options:
REM   /open               Automatically open the generated project in VS
REM
REM ###############################################################################

setlocal enabledelayedexpansion

REM Get script directory
set "SCRIPTS_DIR=%~dp0"
set "PROJECT_ROOT=%SCRIPTS_DIR%.."
set "VS_BUILD_DIR=%PROJECT_ROOT%\build_vs2022_debug"

echo.
echo [INFO] SimpleHttpClient Visual Studio 2022 Debug Project Generator
echo.

echo [INFO] Creating VS 2022 build directory...
if exist "%VS_BUILD_DIR%" (
    rmdir /s /q "%VS_BUILD_DIR%" >/dev/null 2>&1
)
mkdir "%VS_BUILD_DIR%"
cd /d "%VS_BUILD_DIR%"

echo [INFO] Generating Visual Studio 2022 project...
cmake .. ^
    -G "Visual Studio 17 2022" ^
    -A x64 ^
    -DCMAKE_BUILD_TYPE=Debug ^
    -DSIMPLEHTTPCLIENT_BUILD_TESTS=ON

if errorlevel 1 (
    echo [ERROR] CMake configuration failed
    exit /b 1
)

echo.
echo [SUCCESS] Visual Studio 2022 Project Generated!
echo.

set "VS_PROJECT=%VS_BUILD_DIR%\simplehttpclient.sln"

echo [INFO] Project location:
echo        %VS_PROJECT%
echo.

echo [INFO] To open in Visual Studio:
echo        "%VS_PROJECT%"
echo.

echo [INFO] Debugging workflow:
echo        1. Open the project in Visual Studio
echo        2. Select 'simplehttpclient' from Solution Explorer
echo        3. In Solution Explorer, open any source file from src/
echo        4. Click on a line number to set a breakpoint
echo        5. Press Ctrl+Shift+B to build
echo        6. Press F5 to run and hit the breakpoint
echo        7. Use the Debug window to inspect variables
echo.

echo [INFO] Visual Studio shortcuts:
echo        F5              - Start debugging
echo        Shift+F5        - Stop debugging
echo        F9              - Toggle breakpoint
echo        F10             - Step Over
echo        F11             - Step Into
echo        Shift+F11       - Step Out
echo        Ctrl+Alt+W      - Show Watch window
echo.

REM Auto-open if requested
if "%1"=="/open" (
    echo [INFO] Opening Visual Studio project...
    start "" "%VS_PROJECT%"
)

echo [SUCCESS] Done!
exit /b 0
