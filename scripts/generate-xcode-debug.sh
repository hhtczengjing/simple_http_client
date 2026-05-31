#!/bin/bash
################################################################################
# SimpleHttpClient Xcode Debug Project Generator
#
# This script creates a complete Xcode IDE project for debugging
# the SimpleHttpClient library with full source code integration.
#
################################################################################

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$SCRIPT_DIR/.."
XCODE_BUILD_DIR="$PROJECT_ROOT/build_xcode_debug"

echo ""
echo "╔════════════════════════════════════════════════════════════╗"
echo "║  SimpleHttpClient Xcode Debug Project Generator           ║"
echo "║  Generates Xcode project with library linking             ║"
echo "╚════════════════════════════════════════════════════════════╝"
echo ""

echo "✓ Will compile SimpleHttpClient source code directly in Xcode"
echo ""

# Create clean build directory
echo "Creating Xcode build directory..."
rm -rf "$XCODE_BUILD_DIR"
mkdir -p "$XCODE_BUILD_DIR"
cd "$XCODE_BUILD_DIR"

# Generate Xcode project
echo "Generating Xcode project..."
cmake -G Xcode \
    -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_CXX_FLAGS="-fno-omit-frame-pointer" \
    -DSIMPLEHTTPCLIENT_BUILD_TESTS=ON \
    "$PROJECT_ROOT"

echo ""
echo "╔════════════════════════════════════════════════════════════╗"
echo "║             ✅ Xcode Project Generated!                   ║"
echo "╚════════════════════════════════════════════════════════════╝"
echo ""

XCODE_PROJECT="$XCODE_BUILD_DIR/simplehttpclient.xcodeproj"

echo "📁 Project location:"
echo "   $XCODE_PROJECT"
echo ""

echo "🚀 To open in Xcode:"
echo "   open \"$XCODE_PROJECT\""
echo ""

echo "📋 Debugging workflow:"
echo "   1. Open the project in Xcode: open \"$XCODE_PROJECT\""
echo "   2. Select 'simplehttpclient' scheme from top dropdown"
echo "   3. In Xcode, open any source file from src/"
echo "   4. Click on a line number to set a breakpoint"
echo "   5. Press ⌘B to build (compiles SimpleHttpClient source code)"
echo "   6. Press ⌘R to run and hit the breakpoint"
echo "   7. Use the debugging panel at the bottom to inspect variables"
echo ""

echo "💡 Source Code Changes:"
echo "   • Modify any file in src/ or include/"
echo "   • Press ⌘B to automatically recompile"
echo "   • The Xcode project compiles all source files directly"
echo ""

echo "💡 Debugging shortcuts:"
echo "   ⌘Y       - Pause/Continue execution"
echo "   F6       - Step Over (next line)"
echo "   F7       - Step Into (enter function)"
echo "   F8       - Step Out (exit function)"
echo "   ⌘⇧Y      - Show/Hide Console"
echo "   ⌘⇧6      - Show Debugger (Variables view)"
echo ""

echo "🔍 Useful LLDB commands in console:"
echo "   (lldb) p variable_name      # Print variable"
echo "   (lldb) po object            # Print object description"
echo "   (lldb) frame info           # Show current frame"
echo "   (lldb) bt                   # Show backtrace"
echo ""

# Auto-open if requested
if [ "$1" = "--open" ]; then
    echo "Opening Xcode project..."
    open "$XCODE_PROJECT"
fi
