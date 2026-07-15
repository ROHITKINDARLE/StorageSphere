#!/usr/bin/env bash
# =============================================================================
# StorageSphere — Convenience Build Script
# Usage: ./scripts/build.sh [Release|Debug] [--tests]
# =============================================================================

set -euo pipefail

BUILD_TYPE="${1:-Debug}"
BUILD_TESTS="OFF"
if [[ "${2:-}" == "--tests" ]]; then
    BUILD_TESTS="ON"
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(dirname "$SCRIPT_DIR")"
BUILD_DIR="$PROJECT_ROOT/build"

echo "=================================================="
echo " StorageSphere Build"
echo "  Build type : $BUILD_TYPE"
echo "  Tests      : $BUILD_TESTS"
echo "  Build dir  : $BUILD_DIR"
echo "=================================================="

cmake -S "$PROJECT_ROOT" -B "$BUILD_DIR" \
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
    -DSS_BUILD_TESTS="$BUILD_TESTS"

cmake --build "$BUILD_DIR" --config "$BUILD_TYPE" --parallel "$(nproc 2>/dev/null || echo 4)"

echo ""
echo "Build complete. Run:"
echo "  $BUILD_DIR/StorageSphere help"
