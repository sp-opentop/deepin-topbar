#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
# Deepin packages are built against the system binutils. If a mixed
# environment shadows ld (for example with Homebrew binutils), prefer /usr/bin.
if [ -x /usr/bin/ld ] && [ "$(command -v ld 2>/dev/null || true)" != "/usr/bin/ld" ]; then
    export PATH="/usr/bin:$PATH"
fi

BUILD_DIR="${BUILD_DIR:-$ROOT/build-deb}"
VERSION="$(sed -n 's/^set(DEEPIN_TOPBAR_PACKAGE_VERSION "\([^"]*\)")$/\1/p' "$ROOT/CMakeLists.txt")"
ARCH="$(dpkg --print-architecture)"
STAGE="$(mktemp -d)"
chmod 0755 "$STAGE"
cleanup() {
    if [ -d "$STAGE" ]; then
        find "$STAGE" -depth -delete
    fi
}
trap cleanup EXIT

cmake -S "$ROOT" -B "$BUILD_DIR" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DBUILD_TESTING=OFF
cmake --build "$BUILD_DIR" --parallel "$(nproc)"
DESTDIR="$STAGE" cmake --install "$BUILD_DIR"

mkdir -p "$STAGE/DEBIAN"
SIZE="$(du -sk "$STAGE" | cut -f1)"
cat > "$STAGE/DEBIAN/control" <<CONTROL
Package: deepin-topbar
Version: $VERSION
Section: utils
Priority: optional
Architecture: $ARCH
Maintainer: deepin-topbar contributors
Installed-Size: $SIZE
Depends: dde-shell (>= 2.0), libdde-shell (>= 2.0), libdtk6core, libdtk6declarative, libqt6core6, libqt6dbus6, libqt6gui6, libqt6qml6, libqt6quick6, libqt6waylandclient6, libwayland-client0, libxcb1, libx11-6, libxrandr2, libxtst6, qml6-module-qtquick, qml6-module-qtquick-window
Description: macOS-style top bar panel plugin for DDE Shell (X11 + Wayland)
 Deepin top bar implemented as a native DDE Shell Panel plugin with a C++17
 backend and Qt Quick interface. It provides per-monitor layers, active window
 tracking, StatusNotifier tray integration, system status indicators, lunar
 calendar, settings and power actions. Automatically selects the X11 (EWMH) or
 Wayland (wlr-foreign-toplevel) window-tracking backend for the running
 session.
CONTROL

mkdir -p "$ROOT/dist"
OUTPUT="$ROOT/dist/deepin-topbar_${VERSION}_${ARCH}.deb"
dpkg-deb --build --root-owner-group "$STAGE" "$OUTPUT" >/dev/null
echo "已生成 $OUTPUT"
