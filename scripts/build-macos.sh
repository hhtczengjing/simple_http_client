#!/bin/bash
# macOS-specific build script for simplehttpclient
# Optimized for macOS with Xcode integration and Apple-specific features
# Usage: ./build-macos.sh [options]

set -e

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# macOS-specific defaults
BUILD_TYPE="Release"
BUILD_TESTS=ON
BUILD_DOCS=OFF
SHARED_LIBS=OFF
STATIC_DEPS=ON
INSTALL=OFF
NUM_JOBS=$(sysctl -n hw.ncpu 2>/dev/null || echo 4)
XCODE_PROJECT=OFF
DEPLOYMENT_TARGET=""

# Parse command line arguments
while [[ $# -gt 0 ]]; do
    case $1 in
        -d|--debug)
            BUILD_TYPE="Debug"
            shift
            ;;
        -r|--release)
            BUILD_TYPE="Release"
            shift
            ;;
        --no-tests)
            BUILD_TESTS=OFF
            shift
            ;;
        --with-tests)
            BUILD_TESTS=ON
            shift
            ;;
        --with-docs)
            BUILD_DOCS=ON
            shift
            ;;
        --shared)
            SHARED_LIBS=ON
            shift
            ;;
        --static)
            SHARED_LIBS=OFF
            shift
            ;;
        --static-deps)
            STATIC_DEPS=ON
            shift
            ;;
        --dynamic-deps)
            STATIC_DEPS=OFF
            shift
            ;;
        --xcode)
            XCODE_PROJECT=ON
            shift
            ;;
        --install)
            INSTALL=ON
            shift
            ;;
        --deployment-target)
            DEPLOYMENT_TARGET="$2"
            shift 2
            ;;
        -j|--jobs)
            NUM_JOBS="$2"
            shift 2
            ;;
        -h|--help)
            echo "macOS-specific build script for simplehttpclient"
            echo ""
            echo "Usage: $0 [options]"
            echo ""
            echo "Options:"
            echo "  -d, --debug              Build in Debug mode"
            echo "  -r, --release            Build in Release mode (default)"
            echo "  --no-tests               Skip building tests"
            echo "  --with-tests             Build tests (default)"
            echo "  --with-docs              Build documentation"
            echo "  --shared                 Build shared library"
            echo "  --static                 Build static library (default)"
            echo "  --static-deps            Link dependencies statically (default)"
            echo "  --dynamic-deps           Link dependencies dynamically"
            echo "  --xcode                  Generate Xcode project (default: Unix Makefiles)"
            echo "  --install                Install after building"
            echo "  --deployment-target VER  Set macOS deployment target (e.g., 10.13, 11.0)"
            echo "  -j, --jobs NUM           Number of parallel jobs (default: nproc)"
            echo "  -h, --help               Show this help message"
            echo ""
            echo "Examples:"
            echo "  $0                              # Release build with Unix Makefiles"
            echo "  $0 -d --xcode                   # Debug build with Xcode project"
            echo "  $0 --deployment-target 11.0     # Build for macOS 11.0+"
            echo ""
            exit 0
            ;;
        *)
            echo "Unknown option: $1"
            echo "Use $0 --help for usage information"
            exit 1
            ;;
    esac
done

echo -e "${GREEN}=== simplehttpclient macOS Build Script ===${NC}"
echo ""
echo "Configuration:"
echo "  Build Type:     $BUILD_TYPE"
echo "  Build Tests:    $BUILD_TESTS"
echo "  Build Docs:     $BUILD_DOCS"
echo "  Library Type:   $([ "$SHARED_LIBS" = "ON" ] && echo "Shared" || echo "Static")"
echo "  Static Deps:    $([ "$STATIC_DEPS" = "ON" ] && echo "Yes" || echo "No")"
echo "  Xcode Project:  $([ "$XCODE_PROJECT" = "ON" ] && echo "Yes (Xcode)" || echo "No (Unix Makefiles)")"
if [ -n "$DEPLOYMENT_TARGET" ]; then
    echo "  Deployment:     macOS $DEPLOYMENT_TARGET"
fi
echo "  Parallel Jobs:  $NUM_JOBS"
echo ""

# Check if CMakeLists.txt exists
if [ ! -f "CMakeLists.txt" ]; then
    echo -e "${RED}Error: CMakeLists.txt not found. Run from simplehttpclient directory.${NC}"
    exit 1
fi

# Create build directory
if [ ! -d "build" ]; then
    echo -e "${YELLOW}Creating build directory...${NC}"
    mkdir -p build
fi

cd build

# Determine generator
if [ "$XCODE_PROJECT" = "ON" ]; then
    GENERATOR="Xcode"
else
    GENERATOR="Unix Makefiles"
fi

# Configure with CMake
echo -e "${YELLOW}Running CMake configure (Generator: $GENERATOR)...${NC}"

CMAKE_ARGS=(
    ".."
    "-G" "$GENERATOR"
    "-DCMAKE_BUILD_TYPE=$BUILD_TYPE"
    "-DSIMPLEHTTPCLIENT_BUILD_TESTS=$BUILD_TESTS"
    "-DSIMPLEHTTPCLIENT_BUILD_DOCS=$BUILD_DOCS"
    "-DSIMPLEHTTPCLIENT_SHARED_LIBS=$SHARED_LIBS"
    "-DSIMPLEHTTPCLIENT_STATIC_DEPS=$STATIC_DEPS"
)

# Add deployment target if specified
if [ -n "$DEPLOYMENT_TARGET" ]; then
    CMAKE_ARGS+=("-DCMAKE_OSX_DEPLOYMENT_TARGET=$DEPLOYMENT_TARGET")
fi

cmake "${CMAKE_ARGS[@]}"

echo ""

# Build
echo -e "${YELLOW}Building...${NC}"
if [ "$GENERATOR" = "Xcode" ]; then
    # For Xcode, use xcodebuild
    xcodebuild -scheme simplehttpclient -configuration "$BUILD_TYPE" -parallelizeTargets
else
    # For Unix Makefiles
    cmake --build . --config "$BUILD_TYPE" -j "$NUM_JOBS"
fi

echo ""
echo -e "${GREEN}Build completed successfully!${NC}"

# Test
if [ "$BUILD_TESTS" = "ON" ]; then
    echo ""
    echo -e "${YELLOW}Running tests...${NC}"
    ctest --output-on-failure -j "$NUM_JOBS" -LE external || echo -e "${YELLOW}Some tests failed${NC}"
fi

# Install
if [ "$INSTALL" = "ON" ]; then
    echo ""
    echo -e "${YELLOW}Installing...${NC}"
    if [ "$GENERATOR" = "Xcode" ]; then
        xcodebuild -scheme ALL_BUILD -configuration "$BUILD_TYPE" install
    else
        sudo cmake --install . --config "$BUILD_TYPE"
    fi
    echo -e "${GREEN}Installation completed!${NC}"
fi

echo ""
echo -e "${GREEN}Build finished.${NC}"
echo ""
echo "Next steps:"
if [ "$INSTALL" != "ON" ]; then
    echo "  - Run tests:   cd build && ctest -LE external"
    echo "  - Install:     sudo cmake --install build"
fi
if [ "$GENERATOR" = "Xcode" ]; then
    echo "  - Xcode IDE:   open build/simplehttpclient.xcodeproj"
fi
echo "  - Help:        ./scripts/build-macos.sh --help"
echo ""
