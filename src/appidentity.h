// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#pragma once

#include <QString>

// Resolves a Wayland app_id (or WM_CLASS) to a human readable application
// name and a data-URL icon, using freedesktop .desktop files. Pure logic on
// top of the standard application directories so it stays unit-testable.
namespace AppIdentity
{

struct Identity
{
    QString name;        // localized application name (fallback: input id)
    QString iconDataUrl; // "data:image/png;base64,...", empty when unknown
};

// appId: value reported by the Wayland compositor / X11 WM_CLASS.
// Loose matching mirrors the X11 backend: exact desktop id, lowercase,
// StartupWMClass lookup, then plain theme-icon fallback.
Identity resolve(const QString &appId);

// Renders a theme icon (or absolute image path) to a PNG data URL.
// Exposed for tests.
QString iconToDataUrl(const QString &iconName);

// Searches application directories for a desktop file whose id matches
// appId (optionally ignoring a missing ".desktop" suffix and casing) or
// whose StartupWMClass equals appId. Returns an absolute path or "".
QString findDesktopFile(const QString &appId);

}
