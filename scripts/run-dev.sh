#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$ROOT/build}"

if [ ! -d "$BUILD_DIR/packages/org.deepin.ds.topbar" ] \
   || [ ! -f "$BUILD_DIR/plugins/org.deepin.ds.topbar.so" ]; then
    echo "请先运行 scripts/build.sh 构建插件。" >&2
    exit 1
fi

export DDE_SHELL_PACKAGE_PATH="$BUILD_DIR/packages${DDE_SHELL_PACKAGE_PATH:+:$DDE_SHELL_PACKAGE_PATH}"
export DDE_SHELL_PLUGIN_PATH="$BUILD_DIR/plugins${DDE_SHELL_PLUGIN_PATH:+:$DDE_SHELL_PLUGIN_PATH}"

exec "${DDE_SHELL_BIN:-dde-shell}" -p org.deepin.ds.topbar "$@"
