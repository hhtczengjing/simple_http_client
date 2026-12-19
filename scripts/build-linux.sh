#!/bin/bash
# Linux-specific build script for simplehttpclient
# Optimized for Linux with package manager integration and Linux-specific features
# Usage: ./build-linux.sh [options]

set -e

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Linux-specific defaults
BUILD_TYPE="Release"
BUILD_TESTS=ON
BUILD_DOCS=OFF
SHARED_LIBS=OFF
STATIC_DEPS=ON
INSTALL=OFF
NUM_JOBS=$(nproc 2>/dev/null || echo 4)
INSTALL_DEPS=OFF
COMPILER="default"

# Detect Linux distribution
detect_distro() {
    if [ -f /etc/os-release ]; then
        . /etc/os-release
        echo "$ID"
    elif [ -f /etc/lsb-release ]; then
        . /etc/lsb-release
        echo "$DISTRIB_ID" | tr '[:upper:]' '[:lower:]'
    else
        echo "unknown"
    fi
}

DISTRO=$(detect_distro)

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
        --gcc)
            COMPILER="gcc"
            shift
            ;;
        --clang)
            COMPILER="clang"
            shift
            ;;
        --install-deps)
            INSTALL_DEPS=ON
            shift
            ;;
        --install)
            INSTALL=ON
            shift
            ;;
        -j|--jobs)
            NUM_JOBS="$2"
            shift 2
            ;;
        -h|--help)
            echo "Linux-specific build script for simplehttpclient"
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
            echo "  --gcc                    Use GCC compiler"
            echo "  --clang                  Use Clang compiler"
            echo "  --install-deps           Install build dependencies (requires sudo)"
            echo "  --install                Install after building (requires sudo)"
            echo "  -j, --jobs NUM           Number of parallel jobs (default: nproc)"
            echo "  -h, --help               Show this help message"
            echo ""
            echo "Examples:"
            echo "  $0                              # Release build with default compiler"
            echo "  $0 -d --gcc                     # Debug build with GCC"
            echo "  $0 --install-deps --install    # Install deps, build, and install"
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

echo -e "${GREEN}=== simplehttpclient Linux Build Script ===${NC}"
echo ""
echo "System Information:"
echo "  Distro:         $DISTRO"
echo "  CPU Cores:      $NUM_JOBS"
echo ""
echo "Configuration:"
echo "  Build Type:     $BUILD_TYPE"
echo "  Build Tests:    $BUILD_TESTS"
echo "  Build Docs:     $BUILD_DOCS"
echo "  Library Type:   $([ "$SHARED_LIBS" = "ON" ] && echo "Shared" || echo "Static")"
echo "  Static Deps:    $([ "$STATIC_DEPS" = "ON" ] && echo "Yes" || echo "No")"
echo "  Compiler:       $([ "$COMPILER" = "default" ] && echo "System default" || echo "$COMPILER")"
echo "  Parallel Jobs:  $NUM_JOBS"
echo ""

# Check if CMakeLists.txt exists
if [ ! -f "CMakeLists.txt" ]; then
    echo -e "${RED}Error: CMakeLists.txt not found. Run from simplehttpclient directory.${NC}"
    exit 1
fi

# Install dependencies if requested
if [ "$INSTALL_DEPS" = "ON" ]; then
    echo -e "${YELLOW}Installing build dependencies...${NC}"

    case "$DISTRO" in
        ubuntu|debian)
            echo "Using apt package manager (Ubuntu/Debian)"
            sudo apt-get update
            sudo apt-get install -y build-essential cmake pkg-config libcurl4-openssl-dev libuv1-dev
            ;;
        fedora|rhel|centos)
            echo "Using dnf/yum package manager (Fedora/RHEL/CentOS)"
            sudo dnf install -y gcc-c++ cmake pkg-config libcurl-devel libuv-devel
            ;;
        arch)
            echo "Using pacman package manager (Arch Linux)"
            sudo pacman -S --noconfirm base-devel cmake pkg-config curl libuv
            ;;
        alpine)
            echo "Using apk package manager (Alpine Linux)"
            sudo apk add --no-cache alpine-sdk cmake pkgconfig curl-dev libuv-dev
            ;;
        *)
            echo -e "${YELLOW}Warning: Unknown distribution '$DISTRO'. Skipping automatic dependency installation.${NC}"
            echo "Please install the following packages manually:"
            echo "  - build-essential or gcc/g++"
            echo "  - cmake (3.16+)"
            echo "  - pkg-config"
            echo "  - libcurl development headers"
            echo "  - libuv development headers"
            ;;
    esac

    echo -e "${GREEN}Dependencies installed!${NC}"
    echo ""
fi

# Create build directory
if [ ! -d "build" ]; then
    echo -e "${YELLOW}Creating build directory...${NC}"
    mkdir -p build
fi

cd build

# Set compiler if specified
if [ "$COMPILER" = "gcc" ]; then
    export CC=gcc
    export CXX=g++
    echo -e "${BLUE}Using GCC compiler${NC}"
elif [ "$COMPILER" = "clang" ]; then
    export CC=clang
    export CXX=clang++
    echo -e "${BLUE}Using Clang compiler${NC}"
fi

# Configure with CMake
echo -e "${YELLOW}Running CMake configure...${NC}"
cmake .. \
    -DCMAKE_BUILD_TYPE=$BUILD_TYPE \
    -DSIMPLEHTTPCLIENT_BUILD_TESTS=$BUILD_TESTS \
    -DSIMPLEHTTPCLIENT_BUILD_DOCS=$BUILD_DOCS \
    -DSIMPLEHTTPCLIENT_SHARED_LIBS=$SHARED_LIBS \
    -DSIMPLEHTTPCLIENT_STATIC_DEPS=$STATIC_DEPS

echo ""

# Build
echo -e "${YELLOW}Building...${NC}"
cmake --build . --config $BUILD_TYPE -j $NUM_JOBS

echo ""
echo -e "${GREEN}Build completed successfully!${NC}"

# Test
if [ "$BUILD_TESTS" = "ON" ]; then
    echo ""
    echo -e "${YELLOW}Running tests...${NC}"
    ctest --output-on-failure -j $NUM_JOBS -LE external || echo -e "${YELLOW}Some tests failed${NC}"
fi

# Install
if [ "$INSTALL" = "ON" ]; then
    echo ""
    echo -e "${YELLOW}Installing...${NC}"
    sudo cmake --install . --config $BUILD_TYPE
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
echo "  - Help:        ./scripts/build-linux.sh --help"
echo ""
