#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
# Deepin packages are built against the system binutils. If a mixed
# environment shadows ld (for example with Homebrew binutils), prefer /usr/bin.
if [ -x /usr/bin/ld ] && [ "$(command -v ld 2>/dev/null || true)" != "/usr/bin/ld" ]; then
    export PATH="/usr/bin:$PATH"
fi

BUILD_DIR="${BUILD_DIR:-$ROOT/build}"

cmake -S "$ROOT" -B "$BUILD_DIR" \
    -DCMAKE_BUILD_TYPE="${CMAKE_BUILD_TYPE:-Release}" \
    -DCMAKE_INSTALL_PREFIX=/usr \
    "$@"

cmake --build "$BUILD_DIR" --parallel "$(nproc)"
