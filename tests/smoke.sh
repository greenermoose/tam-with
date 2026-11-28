#!/bin/sh
set -eu

BUILD_DIR="${1:-build}"
VERSION="${2:-0.1.0}"

echo "=== tam-with smoke tests ==="

# 1. Verify all 4 binaries exist and are executable
for bin in tam-with tam-with-qt tam-with-gtk tam-with-efl; do
    if [ ! -x "$BUILD_DIR/$bin" ]; then
        echo "FAIL: missing executable $BUILD_DIR/$bin" >&2
        exit 1
    fi
done
echo "PASS: all 4 binaries present"

# 2. Verify launcher CLI flags
help_out=$("$BUILD_DIR/tam-with" --help)
echo "$help_out" | grep -q -- "--rotate"
echo "$help_out" | grep -q -- "--all"
echo "PASS: --help output"

ver_out=$("$BUILD_DIR/tam-with" --version)
if [ "$ver_out" != "tam-with $VERSION" ]; then
    echo "FAIL: expected 'tam-with $VERSION', got '$ver_out'" >&2
    exit 1
fi
echo "PASS: --version output ($ver_out)"

if "$BUILD_DIR/tam-with" --unknown-flag >/dev/null 2>&1; then
    echo "FAIL: unknown flag should exit nonzero" >&2
    exit 1
fi
echo "PASS: invalid flag rejected"

echo "=== all smoke tests passed ==="
