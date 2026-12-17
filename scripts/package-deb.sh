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

write_restart_helper() {
    cat <<'SCRIPT'
restart_for_uid() {
    uid="$1"
    case "$uid" in
        ''|*[!0-9]*) return 0 ;;
    esac
    [ "$uid" -gt 0 ] 2>/dev/null || return 0
    [ -S "/run/user/$uid/bus" ] || return 0
    user="$(id -nu "$uid" 2>/dev/null)" || return 0
    [ -n "$user" ] || return 0

    home="$(getent passwd "$user" 2>/dev/null | cut -d: -f6)"
    [ -n "$home" ] || home="/home/$user"

    if command -v runuser >/dev/null 2>&1; then
        runuser -u "$user" -- env \
            HOME="$home" \
            XDG_RUNTIME_DIR="/run/user/$uid" \
            DBUS_SESSION_BUS_ADDRESS="unix:path=/run/user/$uid/bus" \
            systemctl --user --no-block try-restart dde-shell@DDE.service \
            >/dev/null 2>&1 || true
    elif command -v su >/dev/null 2>&1; then
        su -s /bin/sh "$user" -c \
            "XDG_RUNTIME_DIR=/run/user/$uid DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/$uid/bus systemctl --user --no-block try-restart dde-shell@DDE.service" \
            >/dev/null 2>&1 || true
    fi
    return 0
}

restart_dde_shell() {
    primary_uid=""
    if [ -n "${SUDO_UID:-}" ] && [ "${SUDO_UID}" != "0" ]; then
        primary_uid="$SUDO_UID"
    elif [ -n "${PKEXEC_UID:-}" ] && [ "${PKEXEC_UID}" != "0" ]; then
        primary_uid="$PKEXEC_UID"
    fi

    if [ -z "$primary_uid" ] && command -v logname >/dev/null 2>&1; then
        login_user="$(logname 2>/dev/null)" || login_user=""
        if [ -n "$login_user" ]; then
            primary_uid="$(id -u "$login_user" 2>/dev/null)" || primary_uid=""
            [ "$primary_uid" = "0" ] && primary_uid=""
        fi
    fi

    if [ -n "$primary_uid" ]; then
        restart_for_uid "$primary_uid"
        return 0
    fi

    # GUI package managers may not pass SUDO_UID/PKEXEC_UID; reload all
    # active local sessions that actually have a DDE Shell user service.
    if command -v loginctl >/dev/null 2>&1; then
        for uid in $(loginctl list-sessions --no-legend 2>/dev/null | awk '!seen[$2]++ {print $2}'); do
            restart_for_uid "$uid"
        done
    fi
    return 0
}
SCRIPT
}

{
    printf '%s\n' '#!/bin/sh'
    write_restart_helper
    cat <<'SCRIPT'

if [ "$1" = "configure" ]; then
    restart_dde_shell
fi
exit 0
SCRIPT
} > "$STAGE/DEBIAN/postinst"

{
    printf '%s\n' '#!/bin/sh'
    write_restart_helper
    cat <<'SCRIPT'

if [ "$1" = "remove" ]; then
    restart_dde_shell
fi
exit 0
SCRIPT
} > "$STAGE/DEBIAN/postrm"
chmod 0755 "$STAGE/DEBIAN/postinst" "$STAGE/DEBIAN/postrm"

SIZE="$(du -sk "$STAGE" | cut -f1)"
cat > "$STAGE/DEBIAN/control" <<CONTROL
Package: deepin-topbar
Version: $VERSION
Section: utils
Priority: optional
Architecture: $ARCH
Maintainer: deepin-topbar contributors
Installed-Size: $SIZE
Depends: dde-shell (>= 2.0), libdde-shell (>= 2.0), libdtk6core, libdtk6gui, libdtk6declarative, libqt6core6, libqt6dbus6, libqt6gui6, libqt6network6, libqt6qml6, libqt6quick6, libxcb1, libx11-6, libxrandr2, libxtst6, qml6-module-qtquick, qml6-module-qtquick-shapes, qml6-module-qtquick-window
Description: macOS-style X11 top bar panel plugin for DDE Shell
 Deepin top bar implemented as a native DDE Shell Panel plugin with a C++17
 backend and Qt Quick interface. It provides per-monitor X11 layers, active
 window tracking, StatusNotifier tray integration, system status indicators,
 lunar calendar, settings and power actions.
CONTROL

mkdir -p "$ROOT/dist"
OUTPUT="$ROOT/dist/deepin-topbar_${VERSION}_${ARCH}.deb"
dpkg-deb --build --root-owner-group "$STAGE" "$OUTPUT" >/dev/null
echo "已生成 $OUTPUT"
