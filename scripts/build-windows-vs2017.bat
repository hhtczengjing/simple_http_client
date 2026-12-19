@echo off
REM Windows-specific build script for simplehttpclient
REM Optimized for Windows with Visual Studio integration
REM Usage: build-windows.bat [options]

setlocal enabledelayedexpansion

REM Colors for output (using echo with ASCII codes)
set "GREEN=[32m"
set "RED=[31m"
set "YELLOW=[33m"
set "NC=[0m"

REM Windows-specific defaults
set "BUILD_TYPE=Release"
set "BUILD_TESTS=ON"
set "BUILD_DOCS=OFF"
set "SHARED_LIBS=OFF"
set "STATIC_DEPS=ON"
set "INSTALL=OFF"
set "VS_VERSION=2017"
set "PLATFORM=x64"

REM Parse command line arguments
setlocal enabledelayedexpansion
set "argCount=0"
for %%x in (%*) do (
    set /a argCount+=1
)

set "argIndex=0"
:parse_args
if %argIndex% geq %argCount% goto args_done
for /f "tokens=%argIndex% delims= " %%a in ("%*") do (
    set "arg=%%a"
    if /i "!arg!"=="-d" (
        set "BUILD_TYPE=Debug"
    ) else if /i "!arg!"=="--debug" (
        set "BUILD_TYPE=Debug"
    ) else if /i "!arg!"=="-r" (
        set "BUILD_TYPE=Release"
    ) else if /i "!arg!"=="--release" (
        set "BUILD_TYPE=Release"
    ) else if /i "!arg!"=="--no-tests" (
        set "BUILD_TESTS=OFF"
    ) else if /i "!arg!"=="--with-tests" (
        set "BUILD_TESTS=ON"
    ) else if /i "!arg!"=="--with-docs" (
        set "BUILD_DOCS=ON"
    ) else if /i "!arg!"=="--shared" (
        set "SHARED_LIBS=ON"
    ) else if /i "!arg!"=="--static" (
        set "SHARED_LIBS=OFF"
    ) else if /i "!arg!"=="--static-deps" (
        set "STATIC_DEPS=ON"
    ) else if /i "!arg!"=="--dynamic-deps" (
        set "STATIC_DEPS=OFF"
    ) else if /i "!arg!"=="--x64" (
        set "PLATFORM=x64"
    ) else if /i "!arg!"=="--x86" (
        set "PLATFORM=Win32"
    ) else if /i "!arg!"=="--install" (
        set "INSTALL=ON"
    ) else if /i "!arg!"=="-h" (
        goto show_help
    ) else if /i "!arg!"=="--help" (
        goto show_help
    ) else (
        echo Unknown option: !arg!
        echo Use %0 --help for usage information
        exit /b 1
    )
)
set /a argIndex+=1
goto parse_args

:args_done
echo.
echo %GREEN%=== simplehttpclient Windows Build Script ===%NC%
echo.
echo Configuration:
echo   Build Type:     %BUILD_TYPE%
echo   Build Tests:    %BUILD_TESTS%
echo   Build Docs:     %BUILD_DOCS%
if "%SHARED_LIBS%"=="ON" (
    echo   Library Type:   Shared
) else (
    echo   Library Type:   Static
)
if "%STATIC_DEPS%"=="ON" (
    echo   Static Deps:    Yes
) else (
    echo   Static Deps:    No
)
echo   Visual Studio:  %VS_VERSION%
echo   Platform:       %PLATFORM%
echo.

REM Check if CMakeLists.txt exists
if not exist "CMakeLists.txt" (
    echo %RED%Error: CMakeLists.txt not found. Run from simplehttpclient directory.%NC%
    exit /b 1
)

REM Create build directory
if not exist "build" (
    echo %YELLOW%Creating build directory...%NC%
    mkdir build
    if errorlevel 1 (
        echo %RED%Error: Failed to create build directory%NC%
        exit /b 1
    )
)

cd build

REM Determine Visual Studio version and generator
if "%VS_VERSION%"=="2022" (
    set "GENERATOR=Visual Studio 17 2022"
) else if "%VS_VERSION%"=="2019" (
    set "GENERATOR=Visual Studio 16 2019"
) else if "%VS_VERSION%"=="2017" (
    set "GENERATOR=Visual Studio 15 2017"
) else (
    set "GENERATOR=Visual Studio 17 2022"
)

REM Configure with CMake
echo %YELLOW%Running CMake configure (VS %VS_VERSION%)...%NC%
cmake .. ^
    -G "%GENERATOR%" ^
    -A %PLATFORM% ^
    -DCMAKE_BUILD_TYPE=%BUILD_TYPE% ^
    -DSIMPLEHTTPCLIENT_BUILD_TESTS=%BUILD_TESTS% ^
    -DSIMPLEHTTPCLIENT_BUILD_DOCS=%BUILD_DOCS% ^
    -DSIMPLEHTTPCLIENT_SHARED_LIBS=%SHARED_LIBS% ^
    -DSIMPLEHTTPCLIENT_STATIC_DEPS=%STATIC_DEPS%

if errorlevel 1 (
    echo %RED%Error: CMake configuration failed%NC%
    exit /b 1
)

echo.

REM Build
echo %YELLOW%Building...%NC%
cmake --build . --config %BUILD_TYPE%

if errorlevel 1 (
    echo %RED%Error: Build failed%NC%
    exit /b 1
)

echo.
echo %GREEN%Build completed successfully!%NC%

REM Test
if "%BUILD_TESTS%"=="ON" (
    echo.
    echo %YELLOW%Running tests...%NC%
    ctest --output-on-failure -C %BUILD_TYPE% -LE external || (
        echo %YELLOW%Some tests failed%NC%
    )
)

REM Install
if "%INSTALL%"=="ON" (
    echo.
    echo %YELLOW%Installing...%NC%
    cmake --install . --config %BUILD_TYPE%
    echo %GREEN%Installation completed!%NC%
)

echo.
echo %GREEN%Build finished.%NC%
echo.
echo Next steps:
if "%INSTALL%"!="ON" (
    echo   - Run tests:   cd build ^&^& ctest -C %BUILD_TYPE% -LE external
    echo   - Install:     cmake --install build --config %BUILD_TYPE%
)
echo   - Visual Studio: build\simplehttpclient.sln
echo   - Help:         build-windows.bat --help
echo.

goto end

:show_help
echo Windows-specific build script for simplehttpclient (Visual Studio 2017)
echo.
echo Usage: %0 [options]
echo.
echo Options:
echo   -d, --debug              Build in Debug mode
echo   -r, --release            Build in Release mode (default)
echo   --no-tests               Skip building tests
echo   --with-tests             Build tests (default)
echo   --with-docs              Build documentation
echo   --shared                 Build shared library
echo   --static                 Build static library (default)
echo   --static-deps            Link dependencies statically (default)
echo   --dynamic-deps           Link dependencies dynamically
echo   --x64                    Build for x64 platform (default)
echo   --x86                    Build for x86 (Win32) platform
echo   --install                Install after building
echo   -h, --help               Show this help message
echo.
echo Examples:
echo   %0                      - Release build with VS2017 x64
echo   %0 -d --x86             - Debug build with VS2017 x86
echo   %0 --install             - Build and install
echo.
exit /b 0

:end
endlocal
