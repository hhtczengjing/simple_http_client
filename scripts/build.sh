#!/bin/bash
################################################################################
# SimpleHttpClient Cross-Platform Build Script (Auto-detect Platform)
#
# Automated build script that detects the current platform (macOS/Linux)
# and delegates to the appropriate platform-specific build script
#
# Usage: ./build.sh [OPTIONS]
#
# Options:
#   -d, --debug              Build in Debug mode
#   -r, --release            Build in Release mode (default)
#   --no-tests               Skip building tests
#   --with-tests             Build tests (default)
#   --with-docs              Build documentation
#   --shared                 Build shared library
#   --static                 Build static library (default)
#   --static-deps            Link dependencies statically (default)
#   --dynamic-deps           Link dependencies dynamically
#   --install                Install after building
#   -j, --jobs NUM           Number of parallel jobs
#   -h, --help               Show this help message
#
# Examples:
#   ./build.sh                           # Release build on current platform
#   ./build.sh -d                        # Debug build
#   ./build.sh -d --install              # Debug build with installation
#   ./build.sh -j 8 --with-tests         # Release build with 8 parallel jobs
################################################################################

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$SCRIPT_DIR/.."

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

echo ""
echo -e "${GREEN}╔════════════════════════════════════════════════════════╗${NC}"
echo -e "${GREEN}║  SimpleHttpClient Cross-Platform Build Script         ║${NC}"
echo -e "${GREEN}╚════════════════════════════════════════════════════════╝${NC}"
echo ""

# Detect platform
if [[ "$OSTYPE" == "darwin"* ]]; then
    PLATFORM="macOS"
    BUILD_SCRIPT="$SCRIPT_DIR/build-macos.sh"
elif [[ "$OSTYPE" == "linux-gnu"* ]]; then
    PLATFORM="Linux"
    BUILD_SCRIPT="$SCRIPT_DIR/build-linux.sh"
else
    echo -e "${RED}[ERROR] Unsupported platform: $OSTYPE${NC}"
    echo ""
    echo "Supported platforms:"
    echo "  • macOS (run ./scripts/build-macos.sh)"
    echo "  • Linux (run ./scripts/build-linux.sh)"
    echo "  • Windows (run scripts\\build-windows.bat)"
    echo ""
    exit 1
fi

echo -e "${BLUE}Detected Platform: $PLATFORM${NC}"
echo "Delegating to: $(basename $BUILD_SCRIPT)"
echo ""

# Delegate to platform-specific script
exec "$BUILD_SCRIPT" "$@"
